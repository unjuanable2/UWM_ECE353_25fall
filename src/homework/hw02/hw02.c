 /**
 * @file hw02.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-10-08
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "hw02.h"
#include "battleship.h"
#include "main.h"
#include "projdefs.h"
#include "task_lcd.h"
#include <stdbool.h>

#if defined(HW02)

char APP_DESCRIPTION[] = "ECE353 F25 HW02 -- LCD Gatekeeper";

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
QueueHandle_t xQueue_LCD_response;
EventGroupHandle_t ECE353_RTOS_Events;

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
void task_hw02_system_control(void *pvParameters)
{
    (void)pvParameters; // Unused parameter
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    /************************************
    /* Clear the screen (to all black)  
    /************************************/
    lcd_msg.command = LCD_CMD_CLEAR_SCREEN;
    lcd_msg.response_queue = xQueue_LCD_response;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_CLEAR_SCREEN failed\n");
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    /************************************
    /* Draw the game board
    /* (10x10 grid of blue rectangles)  
    /************************************/
    lcd_msg.command = LCD_CMD_DRAW_BOARD;
    lcd_msg.response_queue = xQueue_LCD_response;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_BOARD failed\n");
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    /************************************
    /* Test all tiles 
    /* (a green tile moving across the board)
    /************************************/
    uint8_t row;
    uint8_t col;
    row = 0;
    col = 0;
    while(row < 10){
        // Draw cursor at (row, col)
        lcd_msg.command = LCD_CMD_DRAW_TILE;
        lcd_msg.response_queue = xQueue_LCD_response;
        lcd_msg.payload.battleship.row = row;
        lcd_msg.payload.battleship.col = col;
        lcd_msg.payload.battleship.border_color = LCD_COLOR_BLUE;
        lcd_msg.payload.battleship.fill_color = LCD_COLOR_GREEN;
        xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
        // Wait for response
        xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
        if(cmd_status != LCD_CMD_STATUS_SUCCESS){
            printf("LCD_CMD_DRAW_TILE (draw) failed at row=%d col=%d\n", row, col);
        }

        // Wait 100mS before moving to the next tile
        vTaskDelay(pdMS_TO_TICKS(100));

        // Clear cursor at (row, col)
        lcd_msg.command = LCD_CMD_DRAW_TILE;
        lcd_msg.response_queue = xQueue_LCD_response;
        lcd_msg.payload.battleship.row = row;
        lcd_msg.payload.battleship.col = col;
        lcd_msg.payload.battleship.border_color = LCD_COLOR_BLUE;
        lcd_msg.payload.battleship.fill_color = LCD_COLOR_BLACK;
        xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
        // Wait for response
        xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
        if(cmd_status != LCD_CMD_STATUS_SUCCESS){
            printf("LCD_CMD_DRAW_TILE (clear) failed at row=%d col=%d\n", row, col);
        }

        // Update row and col for next iteration
        col++;
        if(col >= 10){
            col = 0;
            row++;
        }
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    /****************************
    /* Draw valid ships
    /****************************/
    send_draw_valid_ships(xQueue_LCD, xQueue_LCD_response);
    // defined in battleship.c
    // which will send LCD_CMD_DRAW_SHIP for each valid ship placement
    vTaskDelay(pdMS_TO_TICKS(100));

    /*****************************
    /* Test invalid ship placements
    /****************************/
    if(send_draw_invalid_ships(xQueue_LCD, xQueue_LCD_response)){
        // defined in battleship.c
        // which will send LCD_CMD_DRAW_SHIP for each invalid ship placement
        printf("All invalid ship placement tests passed\n");
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    /*****************************
    /* Print the hits/misses to the LCD
    /*****************************/
    lcd_msg.command = LCD_CONSOLE_DRAW_MESSAGE;
    lcd_msg.response_queue = xQueue_LCD_response;
    // Configure lcd_msg to draw "Hits: 5" at (210, 40)
    char *hits_msg = pvPortMalloc(8);  // "Hits: 5" + '\0' = 8 字节
    strcpy(hits_msg, "Hits: 5");
    lcd_msg.payload.console.x_offset = 210;
    lcd_msg.payload.console.y_offset = 40;
    lcd_msg.payload.console.message = hits_msg; 
    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
    // Send the message to the LCD task
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CONSOLE_DRAW_MESSAGE for hits failed\n");
    }

    vTaskDelay(pdMS_TO_TICKS(100));

    // Configure lcd_msg to draw "Misses: 3" at (210, 80)
    char *misses_msg = pvPortMalloc(8);  // "Miss: 3" + '\0' = 9 字节
    strcpy(misses_msg, "Miss: 3");
    lcd_msg.payload.console.x_offset = 210;
    lcd_msg.payload.console.y_offset = 80;
    lcd_msg.payload.console.message = misses_msg;
    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
    // Send the message to the LCD task
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CONSOLE_DRAW_MESSAGE for misses failed\n");
    }

    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}


/*************************************************
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 ************************************************/
void app_init_hw(void)
{
    cy_rslt_t rslt;

    console_init();
    // Set text color to black
    printf("\x1b[30m");
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    // Initialize the LCD
    rslt = lcd_initialize();
    if (rslt != CY_RSLT_SUCCESS)
    {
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

    /* Create RTOS Events */
    ECE353_RTOS_Events = xEventGroupCreate();
    if (ECE353_RTOS_Events == NULL)
    {
        printf("Failed to create RTOS Events\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    /* Initialize the response queue */
    xQueue_LCD_response = xQueueCreate(1, sizeof(lcd_cmd_status_t));
    if (xQueue_LCD_response == NULL)
    {
        printf("Failed to create LCD response queue\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    /* Initialize LCD resources */
    if (!task_lcd_init())
    {
        printf("Failed to initialize joystick task\n\r");
        for(int i = 0; i < 100000; i++) {}
       CY_ASSERT(0); // If the task initialization fails, assert
    }

    /* Create the UART task */
    if (!task_console_init())
    {
        printf("Failed to initialize console task\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    /* Create the system control task */
    xTaskCreate(
        task_hw02_system_control, 
        "Task System Control", 
        configMINIMAL_STACK_SIZE*10, 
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