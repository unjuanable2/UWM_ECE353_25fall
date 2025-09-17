/**
 * @file ice02.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-01
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(ICE03)
#include "drivers.h"
#include <stdio.h>

char APP_DESCRIPTION[] = "ECE353: ICE 03 - Timer Interrupts/Debounce Buttons";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
// define an enumerated type for each of the states in the FSM
typedef enum {
    STATE_INIT,       // 初始状态（红色）
    STATE_SW1_DET,    // 检测到 SW1，红蓝灯
    STATE_SW2_DET_1,  // 第一次检测 SW2，蓝灯
    STATE_SW2_DET_2,  // 第二次检测 SW2，蓝+绿灯
    STATE_SW3_DET     // 检测到 SW3，绿灯
} fsm_state_t;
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

    // initialize the LEDs: enable the pins connected to the RGB LEDs as outputs
    if (leds_init_gpio() != CY_RSLT_SUCCESS){
        printf("Error: leds_init_gpio() failed\r\n");
        CY_ASSERT(0);
    }

    // initialize the buttons: enable the pins connected to SW1, SW2, and SW3 as inputs
    if (buttons_init_gpio() != CY_RSLT_SUCCESS){
        printf("Error: buttons_init_gpio() failed\r\n");
        CY_ASSERT(0);
    }

    // initialize the timer for button debouncing
    if (buttons_init_timer() != CY_RSLT_SUCCESS){
        printf("Error: buttons_init_timer() failed\r\n");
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
    static fsm_state_t current_state = STATE_INIT;   // 系统启动时在 INIT

    while(1){
        if(ECE353_Events.sw1 || ECE353_Events.sw2 || ECE353_Events.sw3){
            /* FSM */
            switch(current_state){
                case STATE_INIT:
                    if (ECE353_Events.sw1){
                        current_state = STATE_SW1_DET;
                        printf("ICE03: SW1 Detected in state INIT\r\n");
                        ECE353_Events.sw1 = 0; // clear the event flag
                    } else if (ECE353_Events.sw2){
                        current_state = STATE_INIT;
                        printf("ICE03: SW2 Detected in state INIT\r\n");
                        ECE353_Events.sw2 = 0; // clear the event flag
                    } else if (ECE353_Events.sw3){
                        current_state = STATE_INIT; 
                        printf("ICE03: SW3 Detected in state INIT\r\n");
                        ECE353_Events.sw3 = 0; // clear the event flag
                    }
                    break;
                case STATE_SW1_DET:
                    if (ECE353_Events.sw2){
                        current_state = STATE_SW2_DET_1;
                        printf("ICE03: SW2 Detected in state SW1_DET\r\n");
                        ECE353_Events.sw2 = 0; // clear the event flag
                    } else if (ECE353_Events.sw1){
                        current_state = STATE_INIT;
                        printf("ICE03: SW1 Detected in state SW1_DET\r\n");
                        ECE353_Events.sw1 = 0; // clear the event flag
                    } else if (ECE353_Events.sw3){
                        current_state = STATE_INIT;
                        printf("ICE03: SW3 Detected in state SW1_DET\r\n");
                        ECE353_Events.sw3 = 0; // clear the event flag
                    }
                    break;
                case STATE_SW2_DET_1:
                    if (ECE353_Events.sw2){
                        current_state = STATE_SW2_DET_2;
                        printf("ICE03: SW2 Detected in state SW2_DET_1\r\n");
                        ECE353_Events.sw2 = 0; // clear the event flag
                    } else if (ECE353_Events.sw1){
                        current_state = STATE_INIT;
                        printf("ICE03: SW1 Detected in state SW2_DET_1\r\n");
                        ECE353_Events.sw1 = 0; // clear the event flag
                    } else if (ECE353_Events.sw3){
                        current_state = STATE_INIT;
                        printf("ICE03: SW3 Detected in state SW2_DET_1\r\n");
                        ECE353_Events.sw3 = 0; // clear the event flag
                    }
                    break;
                case STATE_SW2_DET_2:
                    if (ECE353_Events.sw3){
                        current_state = STATE_SW3_DET;
                        printf("ICE03: SW3 Detected in state SW2_DET_2\r\n");
                        ECE353_Events.sw3 = 0; // clear the event flag
                    } else if (ECE353_Events.sw1){
                        current_state = STATE_INIT;
                        printf("ICE03: SW1 Detected in state SW2_DET_2\r\n");
                        ECE353_Events.sw1 = 0; // clear the event flag
                    } else if (ECE353_Events.sw2){
                        current_state = STATE_INIT;
                        printf("ICE03: SW2 Detected in state SW2_DET_2\r\n");
                        ECE353_Events.sw2 = 0; // clear the event flag
                    }
                    break;
                case STATE_SW3_DET:
                    if (ECE353_Events.sw1){
                        current_state = STATE_INIT;
                        printf("ICE03: SW1 Detected in state SW3_DET\r\n");
                        ECE353_Events.sw1 = 0; // clear the event flag
                    } else if (ECE353_Events.sw2){
                        current_state = STATE_INIT;
                        printf("ICE03: SW2 Detected in state SW3_DET\r\n");
                        ECE353_Events.sw2 = 0; // clear the event flag
                    } else if (ECE353_Events.sw3){
                        current_state = STATE_INIT;
                        printf("ICE03: SW3 Detected in state SW3_DET\r\n");
                        ECE353_Events.sw3 = 0; // clear the event flag
                    }
                    break;
                default:
                    printf("ICE03: Unknown state\r\n");
                    // reset the state machine
                    current_state = STATE_INIT;
            }

            /* update LEDs based on current state */
            switch(current_state){
                case STATE_INIT:
                    // turn on RED LED
                    leds_set_state(LED_RED, ON);
                    leds_set_state(LED_GREEN, OFF);
                    leds_set_state(LED_BLUE, OFF);
                    break;
                case STATE_SW1_DET:
                    // turn on red&blue LEDs
                    leds_set_state(LED_RED, ON);
                    leds_set_state(LED_BLUE, ON);
                    leds_set_state(LED_GREEN, OFF);
                    break;
                case STATE_SW2_DET_1:
                    // turn on blue LED
                    leds_set_state(LED_RED, OFF);
                    leds_set_state(LED_BLUE, ON);
                    leds_set_state(LED_GREEN, OFF);
                    break;
                case STATE_SW2_DET_2:
                    // turn on blue&green LEDs;
                    leds_set_state(LED_RED, OFF);
                    leds_set_state(LED_BLUE, ON);   
                    leds_set_state(LED_GREEN, ON);
                    break;
                case STATE_SW3_DET:
                    // turn on green LED
                    leds_set_state(LED_RED, OFF);
                    leds_set_state(LED_BLUE, OFF);
                    leds_set_state(LED_GREEN, ON);
                    break;
                default:
                    break;
            }
        }
    }
}
#endif

