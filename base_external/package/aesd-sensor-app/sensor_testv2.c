/*
 * sensor_testv2.c
 *
 * Simple periodic test for MCP23017 buttons, SHT3x temperature/humidity,
 * and GY-GPS6MV2 GPS parser in a single poll() loop.
 */

#include "mcp23017_buttons.h"
#include "sht3x.h"
#include "gps6mv2.h"

#include <errno.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#define PRINT_INTERVAL_MS 2000

/*Global to control the running state of the program */
static volatile sig_atomic_t running = 1;

/* Signal handler for clean exit on SIGINT or SIGTERM */
static void sig_handler(int signo)
{
    (void)signo;
    running = 0;
}

/* Returns the current time in milliseconds since an arbitrary point (monotonic) */
static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

/* Checks the state of the MCP23017 buttons and prints any pressed keys */
static void check_buttons(int btn_fd)
{
    /*Struct to hold input event data from the buttons */
    struct input_event ev;

    /*Read and process all available input events from the button device */
    while (read(btn_fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        /** 
         * We only process key press events (value == 1).
         * type can be EV_KEY, EV_REL, EV_ABS, etc. We are only interested in key press events */
        if (ev.type == EV_KEY && ev.value == 1) { 
            switch (ev.code) {
                case KEY_UP:    
                    printf("[BTN] UP pressed\n");    
                    break;
                case KEY_DOWN:  
                    printf("[BTN] DOWN pressed\n");  
                    break;
                case KEY_LEFT:  
                    printf("[BTN] LEFT pressed\n");  
                    break;
                case KEY_ENTER: 
                    printf("[BTN] ENTER pressed\n"); 
                    break;
                default:        
                    printf("[BTN] Key %u pressed\n", ev.code); 
                    break;
            }
        }
    }
}

int main(void)
{
    /* Register signal handlers for clean exit */
    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    /*---------- Initialize peripherals ---------- */
    int btn_fd = mcp23017_buttons_open();
    if (btn_fd < 0) {
        fprintf(stderr, "Failed to open buttons\n");
        return 1;
    }

    if (sht3x_init() < 0) {
        fprintf(stderr, "Failed to init SHT3x\n");
        close(btn_fd);
        return 1;
    }
    sht3x_set_measurement(SHT3X_MEASUREMENT_PERIODIC_1HZ);

    if (gps6mv2_init() < 0) {
        fprintf(stderr, "Failed to init GPS\n");
        sht3x_deinit();
        close(btn_fd);
        return 1;
    }

    /*---------- Setup polling for buttons and GPS ---------- */

    /** 
     * Set up the pollfd array for monitoring button and GPS input.
     * pfds[0] corresponds to the button file descriptor.
     * pfds[1] corresponds to the GPS file descriptor.
     * POLLIN indicates that there is data to read on the file descriptor.
     */
    struct pollfd pfds[2];

    /*watch for input events on the button*/
    pfds[0].fd = btn_fd;
    pfds[0].events = POLLIN;

    /*watch for input events on the GPS*/
    pfds[1].fd = gps6mv2_get_fd();
    pfds[1].events = POLLIN;

    /* Initialize sensor data structures and last print timestamp */
    struct sht3x_data env = {0};
    struct gps_data   gps = {0};
    uint64_t last_print   = 0;

    /* Main loop for polling and handling sensor data */
    printf("Running sensor_testv2 (Ctrl+C to quit)...\n");

    while (running) {

        /** 
         * Poll the file descriptors for button and GPS input.
         * Timeout is set to 200 ms.
         */
        int ret = poll(pfds, 2, 200);

        /* Check the return value of poll for errors */
        if (ret < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            break;
        }

        /*polls returns number of file descriptors with events, if non-zero, check which ones have events*/
        if (pfds[0].revents & POLLIN) {
            check_buttons(btn_fd);
        }

        if (pfds[1].revents & POLLIN) {
            gps6mv2_read_data(&gps);
        }

        uint64_t t = now_ms();

        /** 
         * Check if it's time to print sensor data based on the last print timestamp.
         */
        if (t - last_print >= PRINT_INTERVAL_MS) {
            last_print = t;

            if (sht3x_read_data(&env) == 0) {
                printf("Temp: %.2f C | Humidity: %.2f %%RH\n",
                       env.temp1_input / 1000.0,
                       env.humidity1_input / 1000.0);
            }

            if (gps.fix_valid) {
                printf("GPS: Lat=%.6f, Lon=%.6f, Alt=%.1fm, Sats=%u, UTC=%s\n\n",
                       gps.latitude, gps.longitude, gps.altitude_m,
                       gps.satellites_used, gps.utc_time);
            } else {
                printf("GPS: No fix yet (Sats=%u, UTC=%s)\n\n",
                       gps.satellites_used, gps.utc_time[0] ? gps.utc_time : "--");
            }
        }
    }

    gps6mv2_deinit();
    sht3x_deinit();
    close(btn_fd);
    printf("Exited cleanly.\n");
    return 0;
}
