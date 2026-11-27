/*
 * sht3x.c
 *
 * Source file for SHT3x sensor interface.
 * 
 * Created on: November 25, 2026
 * Author: Ruben Reyes Moreno
 */


/*Libraries and header files*/
#include "sht3x.h"

/*base paths and file names for SHT3x sensor sysfs interface*/
#define BASE_PATH "/sys/class/hwmon/hwmon0"

/*control file names for SHT3x sensor sysfs interface*/
#define HEATER_FN "heater_enable"
#define TEMPERATURE_MAX_FN "temp1_max"
#define TEMPERATURE_MIN_FN "temp1_min"
#define HUMIDITY_MAX_FN "humidity1_max"
#define HUMIDITY_MIN_FN "humidity1_min"
#define REPEATABILITY_FN "repeatability"
#define UPDATE_INTERVAL_FN "update_interval"

/*Temp and humidity reading file names for SHT3x sensor sysfs interface*/
#define HUM_ALARM_FN "humidity1_alarm"
#define HUMIDITY_FN "humidity1_input"
#define TEMPERATURE_ALARM_FN "temp1_alarm"
#define TEMPERATURE_FN "temp1_input"
#define NAME_FN "name"

/**
 * @brief Initializes the SHT3x sensor.
 * @return 0 on success, negative value on error
 */
int sht3x_init(void){
    // Initialize the sensor hardware and communication interface
    // Return 0 on success, negative value on error
    return 0;
}    

/**
 * @brief Deinitializes the SHT3x sensor.
 * @return 0 on success, negative value on error
 */
int sht3x_deinit(void){
    // Deinitialize the sensor hardware and communication interface
    // Return 0 on success, negative value on error
    return 0;
}       

/* ---Sensor Data Reading Functions --- */
int sht3x_read_data(struct sht3x_data *data); /** Reads all sensor data */

/* ---Sensor Control Functions --- */
int sht3x_heater_control(bool enable);  /** Enables or disables the SHT3x sensor heater */
int sht3x_set_repeatability(enum sht3x_repeatability repeatability); /** Sets the 
                                                                    repeatability for SHT3x sensor measurements */
int sht3x_set_measurement(enum sht3x_measurement measurement); /** Sets the measurement mode for SHT3x sensor */
int sht3x_set_min_temperature(float temperature); /** Sets the minimum temperature threshold for SHT3x sensor */
int sht3x_set_max_temperature(float temperature); /** Sets the maximum temperature threshold for SHT3x sensor */
int sht3x_set_min_humidity(float humidity);       /** Sets the minimum humidity threshold for SHT3x sensor */
int sht3x_set_max_humidity(float humidity);       /** Sets the maximum humidity threshold for SHT3x sensor */

