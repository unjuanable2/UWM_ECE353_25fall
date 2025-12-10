/**
 * @file task_lcd.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-18
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#ifndef TASK_LCD_H
#define TASK_LCD_H

#include "main.h"

#ifdef ECE353_FREERTOS
#include "drivers.h"
#include "rtos_events.h"
#include "battleship.h"
#include "lcd_console.h"
#include "lcd-io.h"

extern uint32_t bg_color_based_on_light_sensor; // defined in hw06.c

typedef enum {
    LCD_CMD_CLEAR_SCREEN,
    LCD_CMD_DRAW_BOARD,
    LCD_CMD_DRAW_MY_TURN_TILE,
    LCD_CMD_DRAW_OPP_TURN_TILE,
    LCD_CMD_DRAW_SHIP,
    LCD_CONSOLE_DRAW_MESSAGE,
} lcd_command_t;

typedef enum {
    LCD_CMD_STATUS_SUCCESS, // =0
    LCD_CMD_STATUS_ERROR,
} lcd_cmd_status_t;

typedef struct {
    lcd_command_t command;  // Command to execute
    // lcd_command_t: see above, defined in task_lcd.h
    QueueHandle_t response_queue; // Queue for receiving messages from LCD gatekeeper task
    // QueueHandle_t: defined in FreeRTOS/Source/include/queue.h
    union {
        lcd_console_payload_t console; // Console payload
        // defined in lcd_console.h
        battleship_payload_t battleship; // Battleship game payload
        // defined in battleship.h
    } payload; // Payload for the command
} lcd_msg_t; // This structure is then sent to the gatekeeper task via a queue. 


/**
 * @brief FreeRTOS Queue for sending messages to LCD gatekeeper task
 */
extern QueueHandle_t xQueue_LCD;

// defined in task_lcd.c
void task_lcd(void *pvParameters); /* LCD Task */
bool task_lcd_init(void); /* LCD Task Initialization */

bool system_draw_board(QueueHandle_t return_queue, uint8_t player_id);
bool system_draw_message(QueueHandle_t return_queue, lcd_console_payload_t *console_payload);
bool system_MY_TURN_draw_new_cursor(QueueHandle_t return_queue, uint8_t col, uint8_t row, uint16_t border_color, uint16_t fill_color);
bool system_OPP_TURN_draw_new_cursor(QueueHandle_t return_queue, uint8_t col, uint8_t row, uint16_t border_color, uint16_t fill_color);
bool system_PLACE_SHIP_draw_ship(QueueHandle_t return_queue, battleship_payload_t *ship);

#endif
#endif /* TASK_LCD_H */