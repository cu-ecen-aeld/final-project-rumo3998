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

/*Scans /dev/input/event* and opens the corresponding input device for the MCP23017 
buttons for KEY_LEFT, KEY_UP, KEY_DOWN, and KEY_ENTER */
int mcp23017_buttons_open(void);
#endif /* MCP23017_BUTTONS_H */
