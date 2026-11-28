/*
 * mcp23017_buttons.h
 *
 * Simple header file for 4-button navigation interface on MCP23017.
 *
 * Created on: November 28, 2026
 * Author: Ruben Reyes Moreno
 */

#ifndef MCP23017_BUTTONS_H
#define MCP23017_BUTTONS_H

#include <stdint.h>
#include <stdbool.h>

/** Button identifiers */
enum mcp_button {
    MCP_BTN_LEFT = 0,
    MCP_BTN_UP,
    MCP_BTN_DOWN,
    MCP_BTN_ENTER,
    MCP_BTN_COUNT
};

/** Function prototypes */
int mcp_buttons_init(const char *chip_path, uint8_t left_pin, uint8_t up_pin, uint8_t down_pin, uint8_t enter_pin);
int mcp_buttons_deinit(void);
int mcp_buttons_wait_press(int timeout_ms, enum mcp_button *pressed_btn);

#endif /* MCP23017_BUTTONS_H */
