/*
 * sensor_testv2.c
 *
 * Simple integration test for SHT3x, MCP23017 buttons, and GPS6MV2.
 *
 * Created on: November 28, 2026
 * Author: Ruben Reyes Moreno
 */

#include "sht3x.h"
#include "mcp23017_buttons.h"
#include "gps6mv2.h"

#include <stdio.h>
#include <stdbool.h>
#include <signal.h>

/* Adjust these paths and pins to match your BeagleBone Black hardware */
#define GPIO_CHIP_PATH  "/dev/gpiochip1"
#define GPS_UART_PATH   "/dev/ttyS1"

#define BTN_LEFT_PIN    0   /* GPA0 */
#define BTN_UP_PIN      1   /* GPA1 */
#define BTN_DOWN_PIN    2   /* GPA2 */
#define BTN_ENTER_PIN   3   /* GPA3 */

static volatile bool running = true;

static void handle_sigint(int sig) {
    (void)sig;
    running = false;
}

int main(void) {
    struct sht3x_data env_data;
    struct gps_data gps_data;
    enum mcp_button btn;

    signal(SIGINT, handle_sigint);

    /* 1. Initialize all three peripherals */
    if (sht3x_init() < 0) {
        fprintf(stderr, "Failed to init SHT3x\n");
        return -1;
    }

    if (mcp_buttons_init(GPIO_CHIP_PATH, BTN_LEFT_PIN, BTN_UP_PIN, BTN_DOWN_PIN, BTN_ENTER_PIN) < 0) {
        fprintf(stderr, "Failed to init MCP23017 buttons\n");
        sht3x_deinit();
        return -1;
    }

    if (gps6mv2_init(GPS_UART_PATH) < 0) {
        fprintf(stderr, "Failed to init GPS6MV2\n");
        mcp_buttons_deinit();
        sht3x_deinit();
        return -1;
    }

    printf("System initialized. Press buttons or Ctrl+C to exit.\n\n");

    /* 2. Main test loop */
    while (running) {
        /* Wait up to 1000 ms for a button interrupt */
        int btn_status = mcp_buttons_wait_press(1000, &btn);

        if (btn_status == 1) {
            switch (btn) {
                case MCP_BTN_LEFT:  printf("[BUTTON] LEFT pressed\n");  break;
                case MCP_BTN_UP:    printf("[BUTTON] UP pressed\n");    break;
                case MCP_BTN_DOWN:  printf("[BUTTON] DOWN pressed\n");  break;
                case MCP_BTN_ENTER: printf("[BUTTON] ENTER pressed\n"); break;
                default: break;
            }
        } else if (btn_status < 0) {
            fprintf(stderr, "Button wait error\n");
            break;
        }

        /* Read and print SHT3x data (scaled from millidegrees/milli-%RH) */
        if (sht3x_read_data(&env_data) == 0) {
            printf("[SHT3X]  Temp: %.2f C | Humidity: %.2f %%\n",
                   env_data.temp1_input / 1000.0,
                   env_data.humidity1_input / 1000.0);
        }

        /* Read and print GPS data */
        if (gps6mv2_read_data(&gps_data) == 0) {
            if (gps_data.fix_valid) {
                printf("[GPS]    Lat: %.6f | Lon: %.6f | Alt: %.1f m | Sats: %u\n",
                       gps_data.latitude, gps_data.longitude,
                       gps_data.altitude_m, gps_data.satellites_used);
            } else {
                printf("[GPS]    No fix yet (Sats: %u)\n", gps_data.satellites_used);
            }
        }

        printf("--------------------------------------------------\n");
    }

    /* 3. Clean up */
    printf("\nShutting down...\n");
    gps6mv2_deinit();
    mcp_buttons_deinit();
    sht3x_deinit();

    return 0;
}
