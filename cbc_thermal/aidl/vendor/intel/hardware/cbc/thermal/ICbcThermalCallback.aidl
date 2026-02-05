package vendor.intel.hardware.cbc.thermal;

import vendor.intel.hardware.cbc.thermal.SensorType;

/**
 * Callback interface for temperature updates
 */
interface ICbcThermalCallback {
    /**
     * Called when temperature changes
     * @param sensorType The sensor that changed
     * @param temperature Temperature in millicelsius
     */
    void onTemperatureChanged(in SensorType sensorType, in int temperature);

    /**
     * Called when fan duty changes
     * @param duty Fan duty cycle (0-100)
     */
    void onFanDutyChanged(in int duty);
}
