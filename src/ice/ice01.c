/**
 * @file ice01.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-01
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(ICE01)
#include "drivers.h"

char APP_DESCRIPTION[] = "ECE353: ICE 01 - Memory Mapped IO - GPIO";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/

/**
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 */
void app_init_hw(void)
{
    console_init();
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    /* initialize the buttons*/
    if (buttons_init_gpio() != CY_RSLT_SUCCESS)
    {
        printf("Error: buttons_init_gpio() failed\r\n");
        CY_ASSERT(0);
    }

    /* initialize the LEDs */
    if (leds_init_gpio() != CY_RSLT_SUCCESS)
    {
        printf("Error: leds_init_gpio() failed\r\n");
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
void app_main(void)
{
    while(1)
    {
        // When a falling edge is detected on SW1, print a message to the user indicating that SW1 has been pressed.
        // AND turn on the red LED.
        // When a rising edge is detected on SW1, print a message to the user indicating that SW1 has been released.
        // AND turn off the red LED.
        ece353_button_state_t SW1_state = buttons_get_state(BUTTON_SW1);
        if (SW1_state == BUTTON_STATE_FALLING_EDGE)
        {
            printf("Button SW1 has been pressed.\r\n");
            leds_set_state(LED_RED, ON);
        }
        else if (SW1_state == BUTTON_STATE_RISING_EDGE)
        {
            printf("Button SW1 has been released.\r\n");
            leds_set_state(LED_RED, OFF);
        }

        // When a falling edge is detected on SW2, print a message to the user indicating that SW2 has been pressed.
        // AND turn on the green LED.
        // When a rising edge is detected on SW2, print a message to the user indicating that SW2 has been released.
        // AND turn off the green LED.
        ece353_button_state_t SW2_state = buttons_get_state(BUTTON_SW2);
        if (SW2_state == BUTTON_STATE_FALLING_EDGE)
        {
            printf("Button SW2 has been pressed.\r\n");
            leds_set_state(LED_GREEN, ON);
        }
        else if (SW2_state == BUTTON_STATE_RISING_EDGE)
        {
            printf("Button SW2 has been released.\r\n");
            leds_set_state(LED_GREEN, OFF);
        }
        
        // When a falling edge is detected on SW3, print a message to the user indicating that SW3 has been pressed.
        // AND turn on the blue LED.
        // When a rising edge is detected on SW3, print a message to the user indicating that SW3 has been released.
        // AND turn off the blue LED.
        ece353_button_state_t SW3_state = buttons_get_state(BUTTON_SW3);
        if (SW3_state == BUTTON_STATE_FALLING_EDGE)
        {
            printf("Button SW3 has been pressed.\r\n");
            leds_set_state(LED_BLUE, ON);
        }
        else if (SW3_state == BUTTON_STATE_RISING_EDGE)
        {
            printf("Button SW3 has been released.\r\n");
            leds_set_state(LED_BLUE, OFF);
        }

        // After each iteration of the loop, delay for 100mS.
        cyhal_system_delay_ms(100);
    }
}
#endif
