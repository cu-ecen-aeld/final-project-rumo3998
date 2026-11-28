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
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>


/*base paths and file names for SHT3x sensor sysfs interface*/
#define BASE_PATH "/sys/class/hwmon/hwmon0/"

/*Defines*/
#define ERR (-1)
#define MAX_PATH_LEN 256

/** File descriptors for SHT3x sensor sysfs interface */
enum file_index {
    SHT3X_FD_HEATER_ENABLE = 0,
    SHT3X_FD_HUMIDITY1_ALARM,
    SHT3X_FD_HUMIDITY1_INPUT,
    SHT3X_FD_HUMIDITY1_MAX,
    SHT3X_FD_HUMIDITY1_MIN,
    SHT3X_FD_NAME,
    SHT3X_FD_REPEATABILITY,
    SHT3X_FD_TEMP1_ALARM,
    SHT3X_FD_TEMP1_INPUT,
    SHT3X_FD_TEMP1_MAX,
    SHT3X_FD_TEMP1_MIN,
    SHT3X_FD_UPDATE_INTERVAL,
    SHT3X_FD_COUNT /* Total number of file descriptors (12) */
};

/** File names corresponding to the SHT3x sensor sysfs interface file descriptors */
static const char * const sht3x_file_names[SHT3X_FD_COUNT] = {
    [SHT3X_FD_HEATER_ENABLE]   = "heater_enable",
    [SHT3X_FD_HUMIDITY1_ALARM] = "humidity1_alarm",
    [SHT3X_FD_HUMIDITY1_INPUT] = "humidity1_input",
    [SHT3X_FD_HUMIDITY1_MAX]   = "humidity1_max",
    [SHT3X_FD_HUMIDITY1_MIN]   = "humidity1_min",
    [SHT3X_FD_NAME]            = "name",
    [SHT3X_FD_REPEATABILITY]   = "repeatability",
    [SHT3X_FD_TEMP1_ALARM]     = "temp1_alarm",
    [SHT3X_FD_TEMP1_INPUT]     = "temp1_input",
    [SHT3X_FD_TEMP1_MAX]       = "temp1_max",
    [SHT3X_FD_TEMP1_MIN]       = "temp1_min",
    [SHT3X_FD_UPDATE_INTERVAL] = "update_interval"
};

/*Global structure to store SHT3x sensor data*/
static struct sht3x_data data = {0};
static bool sht3x_initialized = false;

/**
 * @brief Initializes the SHT3x sensor. This function reads the sensor name from the sysfs 
 *        interface and prints it.
 * @param void
 * @return 0 on success, negative value on error
 */
int sht3x_init(void){
    int name_fd;
    ssize_t nr;
    char name_path[MAX_PATH_LEN];

    if(sht3x_initialized){
        printf("SHT3x sensor already initialized\n");
        return 0;
    }

    /*zero the global data structure*/
    memset(&data, 0, sizeof(data));
    
    /* Try to open the sensor name file to read the sensor name */
    snprintf(name_path, sizeof(name_path), "%s%s", BASE_PATH, sht3x_file_names[SHT3X_FD_NAME]);
    if ((name_fd = open(name_path, O_RDONLY)) < 0)
    {
        perror("Error opening SHT3x sensor sysfs interface");
        return ERR;
    }

    /* Read the sensor name from the file */
    nr = read(name_fd, data.name, NAME_MAX_LEN-1);
    if (nr < 0)
    {
        perror("Error reading SHT3x sensor name");
        close(name_fd);
        return ERR;
    }

    /* Find the index of the newline character in the sensor name */
    /* Remove the trailing newline character if present */
    /* Read up to NAME_MAX_LEN-1 characters to leave space for null terminator */
    size_t newline_index = strcspn(data.name, "\n");
    data.name[newline_index] = '\0';

    printf("%s sensor initialized successfully\n", data.name);

    /* Close the sensor name file */
    if(close(name_fd) < 0)
    {
        perror("Error closing SHT3x sensor name file");
        return ERR;
    }   

    sht3x_initialized = true;
    return 0; /** Returns 0 on successful initialization */
}    

/**
 * @brief Deinitializes the SHT3x sensor. Frees the allocated memory for sensor data.
 * @param void
 * @return 0 on success, negative value on error
 */
int sht3x_deinit(void){
    /**If sht3x sensor is initialized, clear the data and mark it as uninitialized */
    if (sht3x_initialized){
        memset(&data, 0, sizeof(data));
        sht3x_initialized = false;
        printf("SHT3x sensor deinitialized successfully\n");
    }
    else{
        fprintf(stderr, "SHT3x sensor was not initialized\n");
        return ERR; /** Returns ERR if the sensor was not initialized */
    }
    return 0;
} 


/**
 * @brief Reads all sensor data from the SHT3x sensor.
 * @param data Pointer to the structure where sensor data will be stored.
 * @return 0 on success, negative value on error
 */
int sht3x_read_data(struct sht3x_data *data){

    /*Input validation: Check if the data pointer is valid */
    if (!data) {
        perror("Invalid data pointer");
        return ERR;
    }

    /** Array to store file descriptors for sensor interfaces */
    int fd[SHT3X_FD_COUNT];

    /** Initialize all file descriptors to -1 */
    for (int i = 0; i < SHT3X_FD_COUNT; i++) {
        fd[i] = -1;
    }

    /** Open all sensor interface files and store their file descriptors */
    for (int i = 0; i < SHT3X_FD_COUNT; i++) {
        char path[MAX_PATH_LEN];
        snprintf(path, sizeof(path), "%s%s", BASE_PATH, sht3x_file_names[i]);
        fd[i] = open(path, O_RDONLY);

        if (fd[i] < 0) {
            perror("Error opening SHT3x sensor sysfs interface");
            return ERR;
        }
    }

    /** Read each sensor interface file and populate the corresponding field in the data structure */
    int rc;
    rc = read(fd[SHT3X_FD_HEATER_ENABLE], &data->heater_enable, sizeof(data->heater_enable));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_HUMIDITY1_ALARM], &data->humidity1_alarm, sizeof(data->humidity1_alarm));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_HUMIDITY1_INPUT], &data->humidity1_input, sizeof(data->humidity1_input));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_HUMIDITY1_MAX], &data->humidity1_max, sizeof(data->humidity1_max));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_HUMIDITY1_MIN], &data->humidity1_min, sizeof(data->humidity1_min));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_NAME], &data->name, sizeof(data->name));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_REPEATABILITY], &data->repeatability, sizeof(data->repeatability));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_TEMP1_ALARM], &data->temp1_alarm, sizeof(data->temp1_alarm));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_TEMP1_INPUT], &data->temp1_input, sizeof(data->temp1_input));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_TEMP1_MAX], &data->temp1_max, sizeof(data->temp1_max));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_TEMP1_MIN], &data->temp1_min, sizeof(data->temp1_min));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }
    rc = read(fd[SHT3X_FD_UPDATE_INTERVAL], &data->update_interval, sizeof(data->update_interval));
    if (rc < 0) {
        perror("Error reading SHT3x sensor data");
        return ERR;
    }

    /** Close all sensor interface files and store their file descriptors */
    for (int i = 0; i < SHT3X_FD_COUNT; i++) {

        /*If not -1 then the file descriptor is valid and should be closed*/
        if (fd[i] >= 0) {
            if(close(fd[i]) < 0) {
                perror("Error closing SHT3x sensor sysfs interface");
                return ERR;
            }
        }
    }

    return 0; /** Success */

} /** Reads all sensor data */

/* -------------------------Sensor Control Functions---------------------------*/

/**
 * @brief Controls the heater of the SHT3x sensor, enabling or disabling it based on the input parameter.
 * @param enable Boolean value indicating whether to enable (true) or disable (false) the heater.
 * @return 0 on success, ERR on failure.
 */ 
int sht3x_heater_control(bool enable){

    int fd;
    int rc;

    /** Input validation: Check if the data pointer is valid */
    if (!data) {
        perror("Invalid data pointer, must initialize data structure");
        return ERR;
    }

    /** Open the sensor heater control interface file for writing */
    char path[MAX_PATH_LEN];
    snprintf(path, sizeof(path), "%s%s", BASE_PATH, sht3x_file_names[SHT3X_FD_HEATER_ENABLE]);
    fd = open(path, O_WRONLY);

    /** Check if the sensor interface file was opened successfully */
    if (fd < 0) {
        perror("Error opening SHT3x sensor sysfs interface");
        return ERR;
    }

    /** Write the desired heater state to the sensor interface file */
    rc = write(fd, &enable, sizeof(enable));
    if (rc < 0) {
        perror("Error writing SHT3x sensor data");
        return ERR;
    }
    

    /** Close heater control sensor interface file descriptor */
    if(close(fd) < 0) {
        perror("Error closing SHT3x sensor sysfs interface");
        return ERR;
    }    

    /*refresh the sensor data after changing the heater state */
    sht3x_read_all();

    return 0; /** Success */
}

/**
 * @brief Sets the repeatability for SHT3x sensor measurements.
 * @param repeatability The desired repeatability setting.
 * @return 0 on success, ERR on failure.
 */
int sht3x_set_repeatability(enum sht3x_repeatability repeatability){
    int fd;
    int rc;

    /** Input validation: Check if the data pointer is valid */
    if (!data) {
        perror("Invalid data pointer, must initialize data structure");
        return ERR;
    }

    /** Open the sensor heater control interface file for writing */
    char path[MAX_PATH_LEN];
    snprintf(path, sizeof(path), "%s%s", BASE_PATH, sht3x_file_names[SHT3X_FD_REPEATABILITY]);
    fd = open(path, O_WRONLY);

    /** Check if the sensor interface file was opened successfully */
    if (fd < 0) {
        perror("Error opening SHT3x sensor sysfs interface");
        return ERR;
    }

    /** Write the desired repeatability state to the sensor interface file */
    rc = write(fd, &repeatability, sizeof(repeatability));
    if (rc < 0) {
        perror("Error writing SHT3x sensor data");
        return ERR;
    }
    
    /** Close repeatability control sensor interface file descriptor */
    if(close(fd) < 0) {
        perror("Error closing SHT3x sensor sysfs interface");
        return ERR;
    }    

    /*refresh the sensor data after changing the repeatability state */
    sht3x_read_all();

    return 0; /** Success */
} 

/**
 * @brief Sets the measurement mode for SHT3x sensor.
 * @param measurement The desired measurement mode.
 * @return 0 on success, ERR on failure.
 */
int sht3x_set_measurement(enum sht3x_measurement measurement){
        int fd;
    int rc;

    /** Input validation: Check if the data pointer is valid */
    if (!data) {
        perror("Invalid data pointer, must initialize data structure");
        return ERR;
    }

    /** Open the sensor measurement control interface file for writing */
    char path[MAX_PATH_LEN];
    snprintf(path, sizeof(path), "%s%s", BASE_PATH, sht3x_file_names[SHT3X_FD_UPDATE_INTERVAL]);
    fd = open(path, O_WRONLY);

    /** Check if the sensor interface file was opened successfully */
    if (fd < 0) {
        perror("Error opening SHT3x sensor sysfs interface");
        return ERR;
    }

    /** Write the desired measurement mode to the sensor interface file */
    rc = write(fd, &measurement, sizeof(measurement));
    if (rc < 0) {
        perror("Error writing SHT3x sensor data");
        return ERR;
    }
    
    /** Close repeatability control sensor interface file descriptor */
    if(close(fd) < 0) {
        perror("Error closing SHT3x sensor sysfs interface");
        return ERR;
    }    

    /*refresh the sensor data after changing the repeatability state */
    sht3x_read_all();

    return 0; /** Success */
}

/**
 * @brief Sets the minimum temperature threshold for SHT3x sensor.
 * @param temperature The desired minimum temperature.
 * @return 0 on success, ERR on failure.
 */
int sht3x_set_min_temperature(float temperature){
    int fd;
    int rc;
    int temperature_int = (int)(temperature * 1000);

    /** Input validation: Check if the data pointer is valid */
    if (!data) {
        perror("Invalid data pointer, must initialize data structure");
        return ERR;
    }

    /** Open the sensor minimum temperature control interface file for writing */
    char path[MAX_PATH_LEN];
    snprintf(path, sizeof(path), "%s%s", BASE_PATH, sht3x_file_names[SHT3X_FD_TEMP1_MIN]);
    fd = open(path, O_WRONLY);

    /** Check if the sensor interface file was opened successfully */
    if (fd < 0) {
        perror("Error opening SHT3x sensor sysfs interface");
        return ERR;
    }

    /** Write the desired minimum temperature to the sensor interface file */
    rc = write(fd, &temperature_int, sizeof(temperature_int));
    if (rc < 0) {
        perror("Error writing SHT3x sensor data");
        return ERR;
    }
    
    /** Close repeatability control sensor interface file descriptor */
    if(close(fd) < 0) {
        perror("Error closing SHT3x sensor sysfs interface");
        return ERR;
    }    

    /*refresh the sensor data after changing the repeatability state */
    sht3x_read_all();

    return 0; /** Success */
}
int sht3x_set_max_temperature(float temperature); /** Sets the maximum temperature threshold for SHT3x sensor */
int sht3x_set_min_humidity(float humidity);       /** Sets the minimum humidity threshold for SHT3x sensor */
int sht3x_set_max_humidity(float humidity);       /** Sets the maximum humidity threshold for SHT3x sensor */

