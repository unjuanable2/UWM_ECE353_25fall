/**
 * @file task_lcd.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-18
 * 
 * @copyright Copyright (c) 2025
 * 
 */

 #include "task_lcd.h"

#ifdef ECE353_FREERTOS  

/**
 * @brief FreeRTOS Queue for sending messages to LCD gatekeeper task
 */
QueueHandle_t xQueue_LCD;

/**
 * @brief Gatekeeper task for the LCD.  
 * This task receives messages from other tasks. Each message contains a command.
 * This task is the only task that is allowed to directly access the LCD hardware
 * , and execute functions in lcd_console.c/lcd-io.c/lcd-fonts.c according to the received command.
 *
 * @param pvParameters
 */
void task_lcd(void *pvParameters)
{
    (void)pvParameters; // Unused parameter

    lcd_msg_t lcd_msg; // lcd_msg_t is defined in task_lcd.h
    while(1){
        xQueueReceive(xQueue_LCD, &lcd_msg, portMAX_DELAY);
        
        switch(lcd_msg.command){
            case LCD_CMD_CLEAR_SCREEN:{
                lcd_clear_screen(LCD_COLOR_BLACK); // Make the entire screen black
                // defined in lcd-io.c
                break;
            }
            case LCD_CONSOLE_DRAW_MESSAGE:{
                if(!lcd_console_draw_string(&lcd_msg.payload.console, 1)){ 
                    // defined in lcd_console.c
                    printf("Failed to draw console message: %s\n", lcd_msg.payload.console.message);
                }
                break;
            }
            case LCD_CMD_DRAW_BOARD:{ // Draw a 10x10 grid of blue Battleship rectangles.
                                      // Each rectangle is 20 pixels by 20 pixels.
                if(!battleship_draw_game_board(0)){ 
                    // defined in battleship.c
                    printf("Failed to draw battleship game board\n");
                }
                break;
            }
            case LCD_CMD_DRAW_CURSOR:{ // Draw the Battleship rectangle identified in the message
                if(!battleship_draw_cursor(lcd_msg.payload.battleship.col, lcd_msg.payload.battleship.row,
                    lcd_msg.payload.battleship.border_color,
                    lcd_msg.payload.battleship.fill_color)){
                    // defined in battleship.c
                    printf("Failed to draw battleship cursor\n");
                }
                break;
            }
            default: {
                break;
            }
        }
    }
}

/* 
LCD Task Initialization 
*/
bool task_lcd_init(void){
    BaseType_t result;
    
    xQueue_LCD = xQueueCreate(10, sizeof(lcd_msg_t));
    if(xQueue_LCD == NULL)
    {
        return false;
    }

    result= xTaskCreate(
        task_lcd,                       // Task function
        "LCD Task",                     // Task name
        5*configMINIMAL_STACK_SIZE,    // Stack size
        NULL,                           // Task parameters
        tskIDLE_PRIORITY+1,              // Task priority
        NULL                            // Task handle
    );
    if(result != pdPASS){
        return false;
    }   

    return true;
}
#endif