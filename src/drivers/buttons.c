/**
 * @file buttons.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#include "buttons.h"

// Function to initialize the buttons
cy_rslt_t buttons_init_gpio(void)
{
    cy_rslt_t rst;

    // Initialize SW1
    rst = cyhal_gpio_init(PIN_BUTTON_SW1, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW1 failed\r\n");
        return rst;
    }

    // Initialize SW2
    rst = cyhal_gpio_init(PIN_BUTTON_SW2, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW2 failed\r\n");
        return rst;
    }

    // Initialize SW3
    rst = cyhal_gpio_init(PIN_BUTTON_SW3, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW3 failed\r\n");
        return rst;
    }

    return CY_RSLT_SUCCESS;
}

// Function to initialize the timer for button debouncing
//cy_rslt_t buttons_init_timer(void)


// Function to read the state of a specific button
// ece353_button_t button: Which button is being read using the enum you defined
// button_state_t state: defined by looking at the current logic level and the logic level detected the previous time the function was called. 
//  Write this function to optimize for speed
ece353_button_state_t buttons_get_state(ece353_button_t button)
{ 
    static bool prev_state[3] = {true, true, true}; // Assume all (active-low) buttons are not pressed at the start 
    bool current_state;
    ece353_button_state_t state;

    // Read the current state of the specified button
    switch (button)
    {
        case BUTTON_SW1:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW1);
            break;
        case BUTTON_SW2:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW2);
            break;
        case BUTTON_SW3:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW3);
            break;
        default: // Invalid button, return a default state for safety
            return BUTTON_STATE_HIGH; 
    }

    // Determine the button state based on current and previous states
    if (prev_state[button] && !current_state)
    {
        state = BUTTON_STATE_FALLING_EDGE; // Button pressed: 1->0, prev = 1, current = 0
    }
    else if (!prev_state[button] && current_state)
    {
        state = BUTTON_STATE_RISING_EDGE; // Button released: 0->1, prev = 0, current = 1
    }
    else if (!current_state)
    {
        state = BUTTON_STATE_LOW; // Button is being held down: current = 0 (prev = 0)
    }
    else
    {
        state = BUTTON_STATE_HIGH; // Button is not pressed: current = 1 (prev = 1)
    }

    // Update the previous state for the next call
    prev_state[button] = current_state;

    return state;
}
