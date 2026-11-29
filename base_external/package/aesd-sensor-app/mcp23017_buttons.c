/*
 * mcp23017_buttons.c
 *
 * Simple source file for handling MCP23017 buttons input devices.
 *
 * Created on: November 28, 2026
 * Author: Ruben Reyes Moreno
 */

#include "mcp23017_buttons.h"
#include <dirent.h> /*for directory operations*/
#include <unistd.h> /*for close()*/
#include <sys/types.h> /*for types like ssize_t*/
#include <sys/stat.h> /*for file status*/
#include <errno.h> /*for error numbers*/
#include <fcntl.h> /*for file control options*/
#include <stdio.h> /*for printf and perror*/
#include <stdint.h> /*for uint32_t*/
#include <string.h> /*for memset*/
#include <linux/input.h> /*for input event structures*/
#include <sys/ioctl.h> /*for ioctl operations*/

/*base paths and file names for mcp23017 buttons input devices*/
#define BASE_PATH "/dev/input"
#define MAX_PATH_LEN 256

/*Defines*/
#define ERR (-1)
/* Number of bits in a long integer, architecture dependent */
#define BITS_PER_LONG (sizeof(long) * 8)
#define NUM_MENU_KEYS 4


/**
 * Tests if a specific bit is set in an array of unsigned long integers.
 * Returns 1 if the bit is set, 0 otherwise.
 * @param bit the bit position to test.
 * @param *arr read only pointer to a 96-byte array representing the capability
 * bitmask populated by the ioctl call to query device capabilities.
 * @note The max_key represented is 767, dividing the bit position by BITS_PER_LONG 
 * to locate the correct array element. 767/32bit = 23 with remainder 31. So 24 words
 * on a 32-bit architecture equals 96 bytes (24words x 4 bytes per word)
 */
static int test_bit(int bit, const unsigned long *array)
{
    /*input validation*/
    /*note KEY_MAX is the maximum valid key code, defined in linux/input.h*/
    if(!array || bit < 0 || bit > KEY_MAX){
        fprintf(stderr, "Invalid array pointer or bit index\n");
        return 0;
    }

    /*Parse the word from the array where the bit is located*/
    uint32_t word = array[bit / BITS_PER_LONG];

    /*Calculate the bit index within the word*/
    uint32_t word_index = bit % BITS_PER_LONG;

    /*Return 1 if the bit is set, 0 otherwise*/
    return (word >> word_index) & 1;
}

/**
 * Checks if the given file descriptor corresponds to a valid menu device.
 * Returns 1 if valid, 0 otherwise.
 * @param fd the file descriptor of the input device.
 */
static int valid_menu_device(int fd){

    /*Input validation*/
    if(fd < 0){
        fprintf(stderr, "Invalid file descriptor\n");
        return 0;
    }

    /** Array to hold the key bitmask for the device
     * Populated by the ioctl call to query the device's key capabilities.
     * Each bit represents a key code supported by the device.
     * Clear the array before populating it with ioctl.
    */
    unsigned long bits[KEY_MAX / BITS_PER_LONG + 1];
    memset(bits, 0, sizeof(bits));

    /**Query the device's key capabilities using ioctl
     * Use EVIOCGBIT ioctl to get the key bitmask for the device
     * ioctl works by using the fd to communicate with the device driver,
     * there it is able to use the supported f->ops to handle the ioctl request.
     * EVIOCGBIT is a command code that copies data from kernel to user space, has an assoc.
     * magic number identifying the ioctl command. size of bits tells the kernel how much 
     * data to copy.
     */
    if(ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0){
        perror("Failed to get device key capabilities");
        return 0;
    }

    /*Check if the device supports the required menu keys*/
    int keys[] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_ENTER};
    
    /*Iterate through the required menu keys and check if each is supported*/
    for(int i = 0; i < NUM_MENU_KEYS; i++){
        if(!test_bit(keys[i], bits)){
            fprintf(stderr, "Required menu key not supported: %d\n", keys[i]);
            return 0;
        }
    }
    /*All required menu keys are supported*/
    return 1;
}

/**
 * Initializes the MCP23017 buttons interface.
 * Returns the file descriptor of the opened device on success, or a negative 
 * error code on failure.
 */
int mcp23017_buttons_open(void)
{
    /*Path buffer for constructing device file paths*/
    char path[MAX_PATH_LEN];
    char FN_BASE[]= "event";
        
    /*Open the directory for MCP23017 buttons input devices*/
    DIR *dir = opendir(BASE_PATH);
    if(!dir){
        perror("Failed to open directory");
        return ERR;
    }

    /*pointer to a directory entry, returned by readdir*/
    struct dirent *entry;

    /*Iterate through the directory entries to find a valid menu device*/
    while((entry = readdir(dir))){


        /** 
         * check to see if the name matches the string, if not
         * skip this entry and continue with the next one.
        */
        if(strncmp(entry->d_name, FN_BASE, strlen(FN_BASE)) != 0){
            continue;
        }

        /*Construct the full path to the device file*/
        snprintf(path, sizeof(path), "%s/%s", BASE_PATH, entry->d_name);

        /** 
         * Open the device file to check if it supports the required keys,
         *  if it does not, continue with the next entry.
        */
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if(fd < 0){
            perror("Failed to open device file");
            continue;
        }

        /** 
         * Check if the device supports the required menu keys.
         * If it does, return the file descriptor.
         */
        if(valid_menu_device(fd)){
            closedir(dir);
            return fd;
        }
        close(fd);
    }

    /*No valid menu device found, close the directory*/
    closedir(dir);
    fprintf(stderr, "No valid menu device found\n");
    return ERR;
}
