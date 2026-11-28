/*
 * mcp23017_buttons.c
 *
 * Simple source file for 4-button interrupt interface on MCP23017 (libgpiod v1.x).
 *
 * Created on: November 28, 2026
 * Author: Ruben Reyes Moreno
 */

#include "mcp23017_buttons.h"
#include <gpiod.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define ERR (-1)
#define DEBOUNCE_NS 50000000ULL /* 50 ms debounce window */

static struct gpiod_chip *chip = NULL;
static struct gpiod_line_bulk btn_bulk;
static unsigned int btn_pins[MCP_BTN_COUNT];
static uint64_t last_press_ts[MCP_BTN_COUNT];
static bool initialized = false;

int mcp_buttons_init(const char *chip_path, uint8_t left_pin, uint8_t up_pin, uint8_t down_pin, uint8_t enter_pin) {
    struct gpiod_line_request_config config;

    if (initialized) {
        return 0;
    }
    if (!chip_path) {
        fprintf(stderr, "Invalid chip_path\n");
        return ERR;
    }

    btn_pins[MCP_BTN_LEFT]  = left_pin;
    btn_pins[MCP_BTN_UP]    = up_pin;
    btn_pins[MCP_BTN_DOWN]  = down_pin;
    btn_pins[MCP_BTN_ENTER] = enter_pin;

    for (int i = 0; i < MCP_BTN_COUNT; i++) {
        last_press_ts[i] = 0;
    }

    chip = gpiod_chip_open(chip_path);
    if (!chip) {
        perror("Error opening gpiochip");
        return ERR;
    }

    gpiod_line_bulk_init(&btn_bulk);

    for (int i = 0; i < MCP_BTN_COUNT; i++) {
        struct gpiod_line *line = gpiod_chip_get_line(chip, btn_pins[i]);
        if (!line) {
            perror("Error getting GPIO line");
            gpiod_chip_close(chip);
            chip = NULL;
            return ERR;
        }
        gpiod_line_bulk_add(&btn_bulk, line);
    }

    memset(&config, 0, sizeof(config));
    config.consumer = "mcp23017_buttons";
    /*
     * Physical falling edge when button connects pin to GND (DTS provides pull-up).
     * ACTIVE_LOW makes gpiod_line_get_value() return 1 when pressed.
     */
    config.request_type = GPIOD_LINE_REQUEST_EVENT_FALLING_EDGE;
    config.flags = GPIOD_LINE_REQUEST_FLAG_ACTIVE_LOW;

    if (gpiod_line_request_bulk(&btn_bulk, &config, NULL) < 0) {
        perror("Error requesting GPIO button lines");
        gpiod_chip_close(chip);
        chip = NULL;
        return ERR;
    }

    initialized = true;
    return 0;
}

int mcp_buttons_deinit(void) {
    if (!initialized) {
        return ERR;
    }

    gpiod_line_release_bulk(&btn_bulk);
    if (chip) {
        gpiod_chip_close(chip);
        chip = NULL;
    }

    initialized = false;
    return 0;
}

/**
 * @return 1 if button pressed, 0 on timeout, ERR (-1) on error
 */
int mcp_buttons_wait_press(int timeout_ms, enum mcp_button *pressed_btn) {
    struct gpiod_line_bulk event_bulk;
    struct timespec ts;
    struct timespec *ts_ptr = NULL;

    if (!initialized || !pressed_btn) {
        return ERR;
    }

    if (timeout_ms >= 0) {
        ts.tv_sec = timeout_ms / 1000;
        ts.tv_nsec = (timeout_ms % 1000) * 1000000L;
        ts_ptr = &ts;
    }

    while (1) {
        gpiod_line_bulk_init(&event_bulk);

        int ret = gpiod_line_event_wait_bulk(&btn_bulk, ts_ptr, &event_bulk);
        if (ret < 0) {
            if (errno == EINTR) continue;
            perror("Error waiting for button event");
            return ERR;
        }
        if (ret == 0) {
            return 0; /* Timeout */
        }

        unsigned int num_events = gpiod_line_bulk_num_lines(&event_bulk);
        for (unsigned int i = 0; i < num_events; i++) {
            struct gpiod_line *line = gpiod_line_bulk_get_line(&event_bulk, i);
            struct gpiod_line_event gpio_ev;

            if (gpiod_line_event_read(line, &gpio_ev) < 0) {
                perror("Error reading button event");
                return ERR;
            }

            unsigned int offset = gpiod_line_offset(line);
            for (int btn = 0; btn < MCP_BTN_COUNT; btn++) {
                if (btn_pins[btn] == offset) {
                    uint64_t ev_ts = ((uint64_t)gpio_ev.ts.tv_sec * 1000000000ULL) +
                                     (uint64_t)gpio_ev.ts.tv_nsec;

                    if ((ev_ts - last_press_ts[btn]) < DEBOUNCE_NS) {
                        break; /* Ignore mechanical bounce */
                    }
                    last_press_ts[btn] = ev_ts;
                    *pressed_btn = (enum mcp_button)btn;
                    return 1;
                }
            }
        }
    }
}
