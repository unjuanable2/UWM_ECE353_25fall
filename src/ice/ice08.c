/**
 * @file ice08.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(ICE08)
#include "drivers.h"        
#include "rtos_events.h"
#include "task_buttons.h"
#include "task_lcd.h"
#include "task_joystick.h"

char APP_DESCRIPTION[] = "ECE353: ICE 08 - FreeRTOS LCD Gatekeeper";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
EventGroupHandle_t ECE353_RTOS_Events;

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
void task_system_control(void *pvParameters)
{
    (void)pvParameters; // Unused parameter

    int8_t row = 0;
    int8_t col = 0;
    
    lcd_msg_t lcd_msg;
    
    // Clear the screen
    lcd_msg.command = LCD_CMD_CLEAR_SCREEN;

    // Draw the battleship game board
    lcd_msg.command = LCD_CMD_DRAW_BOARD;
    if(xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY) != pdPASS) {
        printf("Failed to send LCD_CMD_DRAW_BOARD\n");
    }
    // sleep for 1s
    vTaskDelay(pdMS_TO_TICKS(1000));

    while(1){
        // Sleep for 100 ms
        vTaskDelay(pdMS_TO_TICKS(100));

        lcd_msg.command = LCD_CMD_DRAW_CURSOR;
        lcd_msg.payload.battleship.row = row;
        lcd_msg.payload.battleship.col = col;
        lcd_msg.payload.battleship.border_color = BATTLESHIP_CURSOR_COLOR;
        lcd_msg.payload.battleship.fill_color = LCD_COLOR_BLACK;
        if(xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY) != pdPASS) {
            printf("Failed to send LCD_CMD_DRAW_CURSOR when row=%d col=%d\n", row, col);
        }

        // Update row and col for next iteration: The cursor should move from left to right across the screen
        col++;
        if(col > 9) {
            col = 0;
            row++;
            if(row > 9) {
                row = 0;
            }
        }

    }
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
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    rslt = lcd_initialize();
    if (rslt != CY_RSLT_SUCCESS){
        printf("LCD initialization failed!\n\r");
        for(int i = 0; i < 100000; i++) {}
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
    
    /* Register the tasks with FreeRTOS*/

    ECE353_RTOS_Events = xEventGroupCreate();

    /* Initialize LCD resources */
    if (!task_lcd_init())
    {
        printf("Failed to initialize LCD task\n\r");
        for(int i = 0; i < 100000; i++) {}
       CY_ASSERT(0); // If the task initialization fails, assert
    }

    /* Start the buttons task
    xTaskCreate(
        task_buttons, 
        "Task Buttons", 
        configMINIMAL_STACK_SIZE, 
        NULL, 
        tskIDLE_PRIORITY + 1, 
        NULL
    );*/

    xTaskCreate(
        task_system_control, 
        "Task System Control", 
        configMINIMAL_STACK_SIZE*5, 
        NULL, 
        tskIDLE_PRIORITY + 1, 
        NULL
    );

    /* Start the scheduler*/
    vTaskStartScheduler();

    /* Will never reach this loop once the scheduler starts */
    while (1)
    {
    }
}
#endif
