/**
 * @file ex01.c
 * @author Jianing (jou32@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-10
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(EX01)
#include "drivers.h"

char APP_DESCRIPTION[] = "ECE353: Example 01 - Intro to C";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/
// GPIO_PRT9_OUT, address = 0x40310480, P9.2/GreenLED of Port9
#define REG_OUT_LED_GREEN   (*(volatile uint32_t *)0x40310480) 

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
    cy_rslt_t rst;

    console_init();
    
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    // <<=== (PIN_LED_GREEN <=> P9.2)
    // Initialize P9.2: multiplexed as GPIO, output, strong drive mode, initial value = 1 (active-low)
    printf("Initializing P9.2 as GPIO Output (Strong Drive Mode)\r\n");
    rst = cyhal_gpio_init(PIN_LED_GREEN, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 1);
    if (rst != CY_RSLT_SUCCESS){
        printf("Error: cyhal_gpio_init P9_2 failed\r\n");
        CY_ASSERT(0);
    }
    printf("Starting main application...\r\n");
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
    /* Enter Infinite Loop*/
    while (1)
    {
        // turn GREEN LED on
        // method 1: 
        cyhal_gpio_write(PIN_LED_GREEN, 1);
        // method 2: 
        // PORT_LED_GREEN->OUT |= MASK_LED_GREEN;
        // method 3:
        // REG_OUT_LED_GREEN |= MASK_LED_GREEN;
        
        cyhal_system_delay_ms(500);

        // turn GREEN LED off
        // method 1: 
        cyhal_gpio_write(PIN_LED_GREEN, 0);
        // method 2: 
        // PORT_LED_GREEN->OUT &= ~MASK_LED_GREEN;
        // method 3:
        // REG_OUT_LED_GREEN &= ~MASK_LED_GREEN;
        
        cyhal_system_delay_ms(500);
    }
}
#endif