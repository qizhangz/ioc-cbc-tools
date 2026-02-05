/*
 * CBC Thermal Service Implementation
 * Implements AIDL interface for CBC thermal management
 */

#pragma once

#include <aidl/vendor/intel/hardware/cbc/thermal/BnCbcThermal.h>
#include <thread>
#include <mutex>
#include <vector>

namespace aidl::vendor::intel::hardware::cbc::thermal {

class CbcThermalService : public BnCbcThermal {
public:
    CbcThermalService();
    ~CbcThermalService();

    // AIDL interface implementation
    ndk::ScopedAStatus getTemperature(SensorType sensorType, int32_t* _aidl_return) override;
    ndk::ScopedAStatus getFanDuty(int32_t* _aidl_return) override;
    ndk::ScopedAStatus setFanDuty(int32_t duty) override;
    ndk::ScopedAStatus registerCallback(
        const std::shared_ptr<ICbcThermalCallback>& callback) override;
    ndk::ScopedAStatus unregisterCallback(
        const std::shared_ptr<ICbcThermalCallback>& callback) override;

private:
    void readCbcDevices();
    void notifyCallbacks(SensorType sensorType, int32_t temperature);
    void notifyFanChange(int32_t duty);

    // CBC device file descriptors
    int cbc_diagnosis_fd_;
    int cbc_signals_fd_;

    // Sensor values (in millicelsius)
    int32_t amplifier_temp_;
    int32_t env_temp_;
    int32_t ambient_temp_;
    int32_t fan_duty_;

    // Background thread for reading CBC devices
    std::thread read_thread_;
    bool running_;

    // Callback management
    std::mutex callback_mutex_;
    std::vector<std::shared_ptr<ICbcThermalCallback>> callbacks_;

    // Data mutex
    std::mutex data_mutex_;
};

}  // namespace aidl::vendor::intel::hardware::cbc::thermal
