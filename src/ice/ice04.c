/**
 * @file ice04.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-01
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(ICE04)
#include "drivers.h"
#include <stdio.h>

char APP_DESCRIPTION[] = "ECE353: ICE 04 - PWM Buzzer";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
static cyhal_pwm_t pwm_obj_red;
static cyhal_pwm_t pwm_obj_green;
static cyhal_pwm_t pwm_obj_blue;

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
void buzzer_handler(void *handler_arg, cyhal_timer_event_t event){
    PORT_BUZZER->OUT_INV = MASK_BUZZER;
}

/**
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 */
void app_init_hw(void)
{
    cy_rslt_t rslt;

    console_init();
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");
    
    /* Initialize the buttons */
    rslt = buttons_init_gpio();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buttons GPIO\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);   
    }
    /* Initialize the timer for button debouncing */
    rslt = buttons_init_timer();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error initializing button timer\n\r");
        for(int i = 0; i < 100000; i++);
        CY_ASSERT(0);
    }

    /* initialize the PWM peripherals used to control the LEDs */
    // leds_init_gpio() 已经把 LED pin 配置成普通 GPIO 输出，再去 leds_init_pwm 时会冲突
    rslt = leds_init_pwm(&pwm_obj_red, &pwm_obj_green, &pwm_obj_blue);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to configure the RGB LED pins to be controlled by PWM\n");
        CY_ASSERT(0);
    }
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void){   
    cy_rslt_t rslt;
    static int duty_cycle_pwm_red = 0;
    static int duty_cycle_pwm_green = 0;
    static int duty_cycle_pwm_blue = 0;

    while(1){
        if(ECE353_Events.sw1){
            // clear the event
            ECE353_Events.sw1 = 0;

            // the intensity of the red LED is increased by 10%. 
            duty_cycle_pwm_red = duty_cycle_pwm_red + 10;
            // If the red LED intensity would be > 100%, then reset the intensity to 0%
            if(duty_cycle_pwm_red > 100){
                duty_cycle_pwm_red = 0;
            }
            printf("Intensity of the red LED: %d%%\n\r", duty_cycle_pwm_red);

            // Stop the PWM output
            rslt = cyhal_pwm_stop(&pwm_obj_red);
            // Set duty cycle and frequency of 1000Hz
            rslt = cyhal_pwm_set_duty_cycle(&pwm_obj_red, duty_cycle_pwm_red, 1000);
            // Start the PWM output
            rslt = cyhal_pwm_start(&pwm_obj_red);
        } else if(ECE353_Events.sw2){
            // clear the event
            ECE353_Events.sw2 = 0;

            // the intensity of the green LED is increased by 10%. 
            duty_cycle_pwm_green = duty_cycle_pwm_green + 10;
            // If the green LED intensity would be > 100%, then reset the intensity to 0%
            if(duty_cycle_pwm_green > 100){
                duty_cycle_pwm_green = 0;
            }
            printf("Intensity of the green LED: %d%%\n\r", duty_cycle_pwm_green);

            // Stop the PWM output
            rslt = cyhal_pwm_stop(&pwm_obj_green);
            // Set duty cycle and frequency of 1000Hz
            rslt = cyhal_pwm_set_duty_cycle(&pwm_obj_green, duty_cycle_pwm_green, 1000);
            // Start the PWM output
            rslt = cyhal_pwm_start(&pwm_obj_green);
        } else if(ECE353_Events.sw3){
            // clear the event
            ECE353_Events.sw3 = 0;

            // the intensity of the blue LED is increased by 10%. 
            duty_cycle_pwm_blue = duty_cycle_pwm_blue + 10;
            // If the blue LED intensity would be > 100%, then reset the intensity to 0%
            if(duty_cycle_pwm_blue > 100){
                duty_cycle_pwm_blue = 0;
            }
            printf("Intensity of the blue LED: %d%%\n\r", duty_cycle_pwm_blue);

            // Stop the PWM output
            rslt = cyhal_pwm_stop(&pwm_obj_blue);
            // Set duty cycle and frequency of 1000Hz
            rslt = cyhal_pwm_set_duty_cycle(&pwm_obj_blue, duty_cycle_pwm_blue, 1000);
            // Start the PWM output
            rslt = cyhal_pwm_start(&pwm_obj_blue);
        }
    }
}
#endif
