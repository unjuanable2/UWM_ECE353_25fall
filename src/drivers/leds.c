/**
 * @file leds.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#include "leds.h"

// Function to initialize the LEDs
cy_rslt_t leds_init_gpio(void){
    cy_rslt_t rst;

    // Initialize LED_BLUE
    rst = cyhal_gpio_init(PIN_LED_BLUE, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 0);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_LED_BLUE failed\r\n");
        return rst;
    }

    // Initialize LED_RED
    rst = cyhal_gpio_init(PIN_LED_RED, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 0);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_LED_RED failed\r\n");
        return rst;
    }

    // Initialize LED_GREEN
    rst = cyhal_gpio_init(PIN_LED_GREEN, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 0);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_LED_GREEN failed\r\n");
        return rst;
    }

    return CY_RSLT_SUCCESS;
}

// Function to set the state of a specific LED
void leds_set_state(ece353_led_t led, ece353_led_state_t state){
    switch(led){
        case LED_BLUE:
            cyhal_gpio_write(PIN_LED_BLUE, (state == ON) ? 1 : 0); // Active-low LED
            break;
        case LED_RED:
            cyhal_gpio_write(PIN_LED_RED, (state == ON) ? 1 : 0); // Active-low LED
            break;
        case LED_GREEN:
            cyhal_gpio_write(PIN_LED_GREEN, (state == ON) ? 1 : 0); // Active-low LED
            break;
        default:
            printf("Error: Invalid LED specified in leds_set_state()\r\n");
            break;
    }
}

// Function that configures the RGB LED pins to be controlled by PWM
cy_rslt_t leds_init_pwm(cyhal_pwm_t *pwm_obj_red, cyhal_pwm_t *pwm_obj_green, cyhal_pwm_t *pwm_obj_blue){
    cy_rslt_t rslt;

    // Initialize pin of red LED to be controlled by PWM and assign a new clock
    rslt = cyhal_pwm_init(pwm_obj_red, PIN_LED_RED, NULL);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to configure pin of red LED to be controlled by PWM\n");
        CY_ASSERT(0);
    }

    // Initialize pin of green LED to be controlled by PWM and assign a new clock
    rslt = cyhal_pwm_init(pwm_obj_green, PIN_LED_GREEN, NULL);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to pin of green LED to be controlled by PWM\n");
        CY_ASSERT(0);
    }

    // Initialize pin of blue LED to be controlled by PWM and assign a new clock
    rslt = cyhal_pwm_init(pwm_obj_blue, PIN_LED_BLUE, NULL);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to pin of blue LED to be controlled by PWM\n");
        CY_ASSERT(0);
    }
}