/*
 * CBC Thermal Service Implementation
 */

#define LOG_TAG "CbcThermalService"

#include "CbcThermalService.h"
#include <android-base/logging.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/select.h>

namespace aidl::vendor::intel::hardware::cbc::thermal {

CbcThermalService::CbcThermalService()
    : cbc_diagnosis_fd_(-1),
      cbc_signals_fd_(-1),
      amplifier_temp_(0),
      env_temp_(0),
      ambient_temp_(0),
      fan_duty_(0),
      running_(true) {
    
    LOG(INFO) << "CBC Thermal Service starting...";

    // Wait for CBC devices
    while (access("/dev/cbc-diagnosis", F_OK) != 0 || 
           access("/dev/cbc-signals", F_OK) != 0) {
        sleep(1);
    }

    // Open CBC devices
    cbc_diagnosis_fd_ = open("/dev/cbc-diagnosis", O_RDWR | O_NOCTTY);
    if (cbc_diagnosis_fd_ < 0) {
        LOG(ERROR) << "Failed to open /dev/cbc-diagnosis: " << strerror(errno);
        return;
    }

    cbc_signals_fd_ = open("/dev/cbc-signals", O_RDWR | O_NOCTTY);
    if (cbc_signals_fd_ < 0) {
        LOG(ERROR) << "Failed to open /dev/cbc-signals: " << strerror(errno);
        close(cbc_diagnosis_fd_);
        return;
    }

    // Initialize CBC communication
    write(cbc_signals_fd_, "\xff", 1);
    write(cbc_diagnosis_fd_, "\x08\x64", 2);

    // Start background thread to read CBC devices
    read_thread_ = std::thread(&CbcThermalService::readCbcDevices, this);

    LOG(INFO) << "CBC Thermal Service initialized";
}

CbcThermalService::~CbcThermalService() {
    running_ = false;
    if (read_thread_.joinable()) {
        read_thread_.join();
    }
    if (cbc_diagnosis_fd_ >= 0) close(cbc_diagnosis_fd_);
    if (cbc_signals_fd_ >= 0) close(cbc_signals_fd_);
}

ndk::ScopedAStatus CbcThermalService::getTemperature(
        SensorType sensorType, int32_t* _aidl_return) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    
    switch (sensorType) {
        case SensorType::AMPLIFIER:
            *_aidl_return = amplifier_temp_;
            break;
        case SensorType::ENVIRONMENT:
            *_aidl_return = env_temp_;
            break;
        case SensorType::AMBIENT:
            *_aidl_return = ambient_temp_;
            break;
        default:
            return ndk::ScopedAStatus::fromServiceSpecificError(-EINVAL);
    }
    
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CbcThermalService::getFanDuty(int32_t* _aidl_return) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    *_aidl_return = fan_duty_;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CbcThermalService::setFanDuty(int32_t duty) {
    if (duty < 0 || duty > 100) {
        return ndk::ScopedAStatus::fromServiceSpecificError(-EINVAL);
    }

    if (cbc_diagnosis_fd_ < 0) {
        return ndk::ScopedAStatus::fromServiceSpecificError(-ENODEV);
    }

    unsigned char cmd[] = {0x08, static_cast<unsigned char>(duty)};
    if (write(cbc_diagnosis_fd_, cmd, sizeof(cmd)) != sizeof(cmd)) {
        LOG(ERROR) << "Failed to set fan duty: " << strerror(errno);
        return ndk::ScopedAStatus::fromServiceSpecificError(-EIO);
    }

    LOG(INFO) << "Set CBC fan duty to " << duty;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CbcThermalService::registerCallback(
        const std::shared_ptr<ICbcThermalCallback>& callback) {
    if (callback == nullptr) {
        return ndk::ScopedAStatus::fromServiceSpecificError(-EINVAL);
    }

    std::lock_guard<std::mutex> lock(callback_mutex_);
    callbacks_.push_back(callback);
    LOG(INFO) << "Callback registered, total: " << callbacks_.size();
    
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CbcThermalService::unregisterCallback(
        const std::shared_ptr<ICbcThermalCallback>& callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    
    auto it = std::find_if(callbacks_.begin(), callbacks_.end(),
        [&](const std::shared_ptr<ICbcThermalCallback>& cb) {
            return cb->asBinder() == callback->asBinder();
        });
    
    if (it != callbacks_.end()) {
        callbacks_.erase(it);
        LOG(INFO) << "Callback unregistered, remaining: " << callbacks_.size();
    }
    
    return ndk::ScopedAStatus::ok();
}

void CbcThermalService::readCbcDevices() {
    unsigned char buf[1024];
    int len;
    fd_set rfd;
    int max_fd = (cbc_diagnosis_fd_ > cbc_signals_fd_) ? 
                  cbc_diagnosis_fd_ : cbc_signals_fd_;

    LOG(INFO) << "CBC read thread started";

    while (running_) {
        FD_ZERO(&rfd);
        FD_SET(cbc_signals_fd_, &rfd);
        FD_SET(cbc_diagnosis_fd_, &rfd);

        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;

        int ret = select(max_fd + 1, &rfd, NULL, NULL, &tv);
        if (ret < 0) {
            LOG(ERROR) << "select error: " << strerror(errno);
            break;
        }

        if (ret == 0) continue; // timeout

        // Read CBC signals (temperature sensors)
        if (FD_ISSET(cbc_signals_fd_, &rfd)) {
            len = read(cbc_signals_fd_, buf, sizeof(buf));
            if (len >= 4 && buf[0] == 0x2) {
                int num = buf[1];
                unsigned char *sig = &buf[2];

                for (int i = 0; i < num && (sig + 6 - buf) <= len; i++, sig += 6) {
                    unsigned short sig_id = sig[0] + (sig[1] << 8);
                    unsigned int sig_val = sig[2] + (sig[3] << 8);
                    int32_t temp_mc = sig_val * 10 - 100000;

                    bool changed = false;
                    SensorType sensor_type;

                    {
                        std::lock_guard<std::mutex> lock(data_mutex_);
                        if (sig_id == 502 && amplifier_temp_ != temp_mc) {
                            amplifier_temp_ = temp_mc;
                            sensor_type = SensorType::AMPLIFIER;
                            changed = true;
                        } else if (sig_id == 503 && env_temp_ != temp_mc) {
                            env_temp_ = temp_mc;
                            sensor_type = SensorType::ENVIRONMENT;
                            changed = true;
                        } else if (sig_id == 870 && ambient_temp_ != temp_mc) {
                            ambient_temp_ = temp_mc;
                            sensor_type = SensorType::AMBIENT;
                            changed = true;
                        }
                    }

                    if (changed) {
                        notifyCallbacks(sensor_type, temp_mc);
                    }
                }
            }
        }

        // Read CBC diagnosis (fan status)
        if (FD_ISSET(cbc_diagnosis_fd_, &rfd)) {
            len = read(cbc_diagnosis_fd_, buf, sizeof(buf));
            if (len == 4 && buf[0] == 0x9) {
                int32_t new_duty = buf[1];
                bool changed = false;

                {
                    std::lock_guard<std::mutex> lock(data_mutex_);
                    if (fan_duty_ != new_duty) {
                        fan_duty_ = new_duty;
                        changed = true;
                    }
                }

                if (changed) {
                    notifyFanChange(new_duty);
                }
            }
        }
    }

    LOG(INFO) << "CBC read thread stopped";
}

void CbcThermalService::notifyCallbacks(SensorType sensorType, int32_t temperature) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    
    for (auto& callback : callbacks_) {
        auto ret = callback->onTemperatureChanged(sensorType, temperature);
        if (!ret.isOk()) {
            LOG(WARNING) << "Callback notification failed";
        }
    }
}

void CbcThermalService::notifyFanChange(int32_t duty) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    
    for (auto& callback : callbacks_) {
        auto ret = callback->onFanDutyChanged(duty);
        if (!ret.isOk()) {
            LOG(WARNING) << "Callback notification failed";
        }
    }
}

}  // namespace aidl::vendor::intel::hardware::cbc::thermal
