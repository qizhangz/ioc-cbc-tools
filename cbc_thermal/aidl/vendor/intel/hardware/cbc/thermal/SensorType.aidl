package vendor.intel.hardware.cbc.thermal;

/**
 * CBC Thermal Sensor Types
 */
@Backing(type="int")
enum SensorType {
    AMPLIFIER = 0,
    ENVIRONMENT = 1,
    AMBIENT = 2,
}
