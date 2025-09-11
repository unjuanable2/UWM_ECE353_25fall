/**
 * @file buttons.h
 * @author  Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#ifndef __BUTTONS_H__
#define __BUTTONS_H__

#include <stdio.h>
#include "cybsp.h"
#include "cyhal_gpio.h"
#include "cyhal_timer.h" 
#include "ece353-pins.h"
#include "ece353-events.h"
#include "timer.h"

// used to Determine which button the user is trying to interface with
typedef enum { 
    BUTTON_SW1 = 0,
    BUTTON_SW2, // 1
    BUTTON_SW3, // 2
} ece353_button_t;

// used to Determine the state of the button
typedef enum {
    BUTTON_STATE_FALLING_EDGE = 0,
    BUTTON_STATE_LOW, // 1
    BUTTON_STATE_HIGH, // 2
    BUTTON_STATE_RISING_EDGE, // 3
} ece353_button_state_t;

// Function to initialize the buttons
cy_rslt_t buttons_init_gpio(void);

// Function to initialize the timer for button debouncing
cy_rslt_t buttons_init_timer(void);

// Function to read the state of a specific button
ece353_button_state_t buttons_get_state(ece353_button_t button);
// ece353_button_t button: Which button is being read using the enum you defined

#endif