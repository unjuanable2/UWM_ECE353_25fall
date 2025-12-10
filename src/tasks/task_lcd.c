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
 * @brief provided to any other tasks which need to send messages (draw board according to player_id) to the LCD gatekeeper task
 * 
 */
bool system_draw_board(QueueHandle_t return_queue, uint8_t player_id){
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    lcd_msg.command = LCD_CMD_DRAW_BOARD;
    lcd_msg.payload.battleship.player_id = player_id;
    lcd_msg.response_queue = return_queue;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);

    // Wait for response
    xQueueReceive(return_queue, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CMD_DRAW_BOARD failed\n");
        return false;
    }
    return true;
}

/**
 * @brief provided to any other tasks which need to send messages (draw message according to console payload) to the LCD gatekeeper task
 * 
 */
bool system_draw_message(QueueHandle_t return_queue, lcd_console_payload_t *console_payload){
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    lcd_msg.command = LCD_CONSOLE_DRAW_MESSAGE;
    lcd_msg.payload.console = *console_payload;
    lcd_msg.response_queue = return_queue;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);

    // Wait for response
    xQueueReceive(return_queue, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CONSOLE_DRAW_MESSAGE failed\n");
        return false;
    }
    return true;
}


/**
 * @brief provided to any other tasks which need to send messages (draw cursor according to col, row, border_color, fill_color) to the LCD gatekeeper task
 * 
 */
bool system_MY_TURN_draw_new_cursor(QueueHandle_t return_queue, uint8_t col, uint8_t row, uint16_t border_color, uint16_t fill_color){
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    lcd_msg.command = LCD_CMD_DRAW_MY_TURN_TILE;
    lcd_msg.payload.battleship.col = col;
    lcd_msg.payload.battleship.row = row;
    lcd_msg.payload.battleship.border_color = border_color;
    lcd_msg.payload.battleship.fill_color = fill_color;
    lcd_msg.response_queue = return_queue;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);

    // Wait for response
    xQueueReceive(return_queue, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CMD_DRAW_TILE failed\n");
        return false;
    }
    return true;
}

bool system_OPP_TURN_draw_new_cursor(QueueHandle_t return_queue, uint8_t col, uint8_t row, uint16_t border_color, uint16_t fill_color){
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    lcd_msg.command = LCD_CMD_DRAW_OPP_TURN_TILE;
    lcd_msg.payload.battleship.col = col;
    lcd_msg.payload.battleship.row = row;
    lcd_msg.payload.battleship.border_color = border_color;
    lcd_msg.payload.battleship.fill_color = fill_color;
    lcd_msg.response_queue = return_queue;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);

    // Wait for response
    xQueueReceive(return_queue, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CMD_DRAW_TILE failed\n");
        return false;
    }
    return true;
}

/**
 * @brief provided to any other tasks which need to send messages (draw ship according to ship payload) to the LCD gatekeeper task
 * 
 */
bool system_PLACE_SHIP_draw_ship(QueueHandle_t return_queue, battleship_payload_t *ship){
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;

    lcd_msg.command = LCD_CMD_DRAW_SHIP;
    lcd_msg.payload.battleship = *ship;
    lcd_msg.response_queue = return_queue;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);

    // Wait for response
    xQueueReceive(return_queue, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CMD_DRAW_SHIP failed\n");
        return false;
    }
    return true;
}

/**
 * @brief Gatekeeper task for the LCD.  
 * This task receives messages from other tasks. Each message contains a command.
 * This task is the only task that is allowed to directly access the LCD hardware
 * , and execute functions in lcd_console.c/lcd-io.c/lcd-fonts.c/battleship.c according to the received command.
 *
 * @param pvParameters
 */
void task_lcd(void *pvParameters)
{
    (void)pvParameters; // Unused parameter

    lcd_msg_t lcd_msg; 
    // lcd_msg_t is defined in task_lcd.h
    lcd_cmd_status_t cmd_status; 
    // lcd_cmd_status_t is defined in task_lcd.h

    while(1){
        if(xQueueReceive(xQueue_LCD, &lcd_msg, portMAX_DELAY) != pdTRUE){
            printf("Failed to receive message from LCD queue\n");
            cmd_status = LCD_CMD_STATUS_ERROR;
            // return a status response via the sender's response queue
            xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
            continue; // Go back to the beginning of the while loop
        }
        
        switch(lcd_msg.command){
            case LCD_CMD_CLEAR_SCREEN:{
                lcd_clear_screen(bg_color_based_on_light_sensor); // Make the entire screen black
                // defined in lcd-io.c
                cmd_status = LCD_CMD_STATUS_SUCCESS;
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            case LCD_CMD_DRAW_BOARD:{ // Draw a 10x10 grid of Battleship rectangles.
                                      // Each rectangle is 20 pixels by 20 pixels.
                if(battleship_draw_game_board(lcd_msg.payload.battleship.player_id) == false){ 
                    // defined in battleship.c
                    cmd_status = LCD_CMD_STATUS_ERROR;
                } else {
                    cmd_status = LCD_CMD_STATUS_SUCCESS;
                }
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            case LCD_CMD_DRAW_MY_TURN_TILE:{ // Draw the Battleship tile identified in the message
                if(!battleship_MY_TURN_draw_cursor(lcd_msg.payload.battleship.col, 
                    lcd_msg.payload.battleship.row,
                    lcd_msg.payload.battleship.border_color,
                    lcd_msg.payload.battleship.fill_color)){
                    // defined in battleship.c
                    cmd_status = LCD_CMD_STATUS_ERROR;
                } else {
                    cmd_status = LCD_CMD_STATUS_SUCCESS;
                }
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            case LCD_CMD_DRAW_OPP_TURN_TILE:{ // Draw the Battleship tile identified in the message
                if(!battleship_OPP_TURN_draw_cursor(lcd_msg.payload.battleship.col, 
                    lcd_msg.payload.battleship.row,
                    lcd_msg.payload.battleship.border_color,
                    lcd_msg.payload.battleship.fill_color)){
                    // defined in battleship.c
                    cmd_status = LCD_CMD_STATUS_ERROR;
                } else {
                    cmd_status = LCD_CMD_STATUS_SUCCESS;
                }
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            case LCD_CMD_DRAW_SHIP:{ // Draw the Battleship rectangle identified in the message
                if(!battleship_PLACE_SHIP_draw_ship(&lcd_msg.payload.battleship)){
                    // defined in battleship.c
                    cmd_status = LCD_CMD_STATUS_ERROR;
                } else {
                    cmd_status = LCD_CMD_STATUS_SUCCESS;
                }
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            case LCD_CONSOLE_DRAW_MESSAGE:{
                if(!lcd_console_draw_string(&lcd_msg.payload.console, lcd_msg.payload.console.y_offset / LCD_CONSOLE_LINE_HEIGHT)){ 
                    // defined in lcd_console.c
                    cmd_status = LCD_CMD_STATUS_ERROR;
                } else {
                    cmd_status = LCD_CMD_STATUS_SUCCESS;
                }
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
                break;
            }
            default: {
                printf("Received invalid LCD command: %d\n", lcd_msg.command);
                cmd_status = LCD_CMD_STATUS_ERROR;
                // return a status response via the sender's response queue
                xQueueSend(lcd_msg.response_queue, &cmd_status, portMAX_DELAY);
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
    
    // Use a FreeRTOS queue with a configurable length (default: 10)
    xQueue_LCD = xQueueCreate(10, sizeof(lcd_msg_t));
    if(xQueue_LCD == NULL){
        return false;
    }

    result= xTaskCreate(
        task_lcd, // Task function (see above, defined in this file)
        "LCD Task", // Task name
        8*configMINIMAL_STACK_SIZE, // Stack size = 8*128 = 1024bytes
        NULL, // Task parameters
        2, // Task priority=2 (specified in hw2.pdf)
        NULL                            // Task handle
    );
    if(result != pdPASS){
        return false;
    }   

    return true;
}
#endif