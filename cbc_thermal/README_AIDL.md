# CBC Thermal AIDL Service - Binder Architecture

This implements CBC thermal management using Android's Binder IPC instead of FUSE.

## Architecture

```
CBC Thermal AIDL Service (vendor.intel.hardware.cbc.thermal)
    ↓ Reads /dev/cbc-diagnosis, /dev/cbc-signals
    ↓ Exposes Binder interface
    ↓
Clients connect via Binder:
  - Thermal Daemon (C++ client)
  - Thermal HAL (already has framework)
  - Any other system service
```

## Advantages over FUSE

- **Callbacks**: No polling - service pushes temperature updates
- **SELinux**: Standard binder_call permissions
- **Priority**: Binder priority inheritance for thermal daemon
- **Atomic**: Proper locking and thread safety
- **Native Android**: Standard HAL pattern

## AIDL Interface

### ICbcThermal.aidl
- `getTemperature(SensorType)` - Read sensor value
- `getFanDuty()` - Get current fan speed
- `setFanDuty(int)` - Set fan speed (0-100)
- `registerCallback()` - Subscribe to updates
- `unregisterCallback()` - Unsubscribe

### ICbcThermalCallback.aidl
- `onTemperatureChanged()` - Temperature update notification
- `onFanDutyChanged()` - Fan speed update notification

## Client Usage (Thermal Daemon)

Instead of reading files, thermal daemon should:

```cpp
#include <vendor/intel/hardware/cbc/thermal/ICbcThermal.h>

using aidl::vendor::intel::hardware::cbc::thermal::ICbcThermal;
using aidl::vendor::intel::hardware::cbc::thermal::SensorType;

// Connect to service
std::shared_ptr<ICbcThermal> service = 
    ICbcThermal::fromBinder(
        ndk::SpAIBinder(AServiceManager_getService(
            "vendor.intel.hardware.cbc.thermal/default")));

// Read temperature
int32_t temp;
service->getTemperature(SensorType::AMPLIFIER, &temp);

// Set fan speed
service->setFanDuty(50);  // 50% duty cycle

// Register for callbacks (optional, for reactive control)
class MyCallback : public BnCbcThermalCallback {
    ndk::ScopedAStatus onTemperatureChanged(
            SensorType type, int32_t temp) override {
        // Handle temperature change
        return ndk::ScopedAStatus::ok();
    }
};

auto callback = ndk::SharedRefBase::make<MyCallback>();
service->registerCallback(callback);
```

## Thermal HAL Integration

Thermal HAL can use the same service instead of reading /dev/cbc-* directly:

```cpp
// In Thermal.cpp constructor
mCbcService = ICbcThermal::fromBinder(...);

// In fillTemperatures()
int32_t temp;
mCbcService->getTemperature(SensorType::AMPLIFIER, &temp);
```

## SELinux Policy

Add to your sepolicy:

```
# Allow thermal daemon to use CBC thermal service
binder_call(thermald, vendor_cbc_thermal_service)

# Allow thermal HAL to use CBC thermal service  
binder_call(hal_thermal_default, vendor_cbc_thermal_service)
```

## Build

The AIDL interface is built as:
- `vendor.intel.hardware.cbc.thermal-V1-ndk` (C++ NDK)
- `vendor.intel.hardware.cbc.thermal-V1-cpp` (C++ HIDL-style, if needed)

Link against the appropriate library in your client.
