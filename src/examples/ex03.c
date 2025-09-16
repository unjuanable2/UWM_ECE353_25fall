/**
 * @file ex03.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(EX03)
#include "drivers.h"
#include "cyhal_hw_types.h"
#include "cyhal_system.h"
#include "ece353-events.h"

char APP_DESCRIPTION[] = "ECE353: Example 03 - Timer Interrupts";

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
    cy_rslt_t rslt;

    console_init();
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    // Initialize the buttons
    rslt = buttons_init_gpio();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error: buttons_init_gpio failed\r\n");
        for(int i=0; i<1000000 ;i++); // delay for a while
        CY_ASSERT(0);
    }

    // Initialize the timer for button debouncing
    rslt = buttons_init_timer();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error: buttons_init_timer failed\r\n");
        for(int i=0; i<1000000 ;i++); // delay for a while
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
    while (1)
    {
        /* check ECE353_Events button presses */
        if(ECE353_Events.sw1 == 1){
            ECE353_Events.sw1 = 0; // clear event flag
            printf("SW1 Pressed!\n");
        }
        if(ECE353_Events.sw2 == 1){
            ECE353_Events.sw2 = 0; // clear event flag
            printf("SW2 Pressed!\n");
        } 
        if(ECE353_Events.sw3 == 1){
            ECE353_Events.sw3 = 0; // clear event flag
            printf("SW3 Pressed!\n");
        }
    }
}
#endif