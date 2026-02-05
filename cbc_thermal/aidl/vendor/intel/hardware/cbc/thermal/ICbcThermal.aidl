package vendor.intel.hardware.cbc.thermal;

import vendor.intel.hardware.cbc.thermal.ICbcThermalCallback;
import vendor.intel.hardware.cbc.thermal.SensorType;

/**
 * CBC Thermal Service Interface
 * Provides access to CBC thermal sensors and cooling devices
 */
interface ICbcThermal {
    /**
     * Get temperature from a specific sensor
     * @param sensorType The sensor to read
     * @return Temperature in millicelsius
     */
    int getTemperature(in SensorType sensorType);

    /**
     * Get current fan duty cycle
     * @return Fan duty cycle (0-100)
     */
    int getFanDuty();

    /**
     * Set fan duty cycle
     * @param duty Fan duty cycle (0-100)
     */
    void setFanDuty(in int duty);

    /**
     * Register callback for temperature updates
     * @param callback Callback interface to receive updates
     */
    void registerCallback(in ICbcThermalCallback callback);

    /**
     * Unregister callback
     * @param callback Callback to unregister
     */
    void unregisterCallback(in ICbcThermalCallback callback);
}
