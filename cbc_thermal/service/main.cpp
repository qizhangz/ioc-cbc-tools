/*
 * CBC Thermal Service Main Entry Point
 */

#define LOG_TAG "cbc_thermal_service"

#include "CbcThermalService.h"
#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::intel::hardware::cbc::thermal::CbcThermalService;

int main() {
    LOG(INFO) << "CBC Thermal Service starting...";

    // Start thread pool for Binder
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    ABinderProcess_startThreadPool();

    // Create service instance
    std::shared_ptr<CbcThermalService> service = 
        ndk::SharedRefBase::make<CbcThermalService>();

    // Register service
    const std::string instance = std::string() + CbcThermalService::descriptor + "/default";
    binder_status_t status = AServiceManager_addService(
        service->asBinder().get(), instance.c_str());

    if (status != STATUS_OK) {
        LOG(ERROR) << "Failed to register service: " << status;
        return 1;
    }

    LOG(INFO) << "CBC Thermal Service registered as " << instance;

    // Join thread pool
    ABinderProcess_joinThreadPool();

    return 0;
}
