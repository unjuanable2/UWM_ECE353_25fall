/**
 * @file battleship.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-20
 * 
 * @copyright Copyright (c) 2025
 * 
 */
 #ifndef __BATTLESHIP_H__
 #define __BATTLESHIP_H__

 #include "main.h"

#ifdef ECE353_FREERTOS
#include "drivers.h"
#include "rtos_events.h"

#define BATTLESHIP_GRID_ROWS 10
#define BATTLESHIP_GRID_COLS 10

// Each square of the Battleship game board shall be 20x20 pixels
#define BATTLESHIP_BOX_WIDTH   20
#define BATTLESHIP_BOX_HEIGHT  20
#define BATTLESHIP_BORDER_WIDTH 4

#define BATTLESHIP_PLAYER_1_COLOR LCD_COLOR_BLUE
#define BATTLESHIP_PLAYER_2_COLOR LCD_COLOR_RED
#define BATTLESHIP_CURSOR_COLOR LCD_COLOR_GREEN

#define BATTLESHIP_LEFT_MARGIN  10 
#define BATTLESHIP_TOP_MARGIN   20 

extern uint32_t bg_color_based_on_light_sensor; // defined in hw06.c

typedef enum{
    BATTLESHIP_TYPE_CARRIER, // 5 spaces
    BATTLESHIP_TYPE_BATTLESHIP, // 4 spaces
    BATTLESHIP_TYPE_CRUISER, // 3 spaces
    BATTLESHIP_TYPE_SUBMARINE, // 3 spaces
    BATTLESHIP_TYPE_DESTROYER, // 2 spaces
    BATTLESHIP_TYPE_NONE
} battleship_type_t;

typedef enum {
    LCD_BOX_STATUS_HIT,
    LCD_BOX_STATUS_MISS,
    LCD_BOX_STATUS_EMPTY,
} battleship_box_status_t;

typedef struct{
    uint8_t player_id; 
    uint8_t row; // Row (0-9)
    uint8_t col; // Column (0-9)
    uint16_t border_color; // Border color of the box
    uint16_t fill_color; // Fill color of the box
    battleship_type_t type; // Type of ship
    bool horizontal; // Orientation of the ship: true = horizontal, false = vertical
} battleship_payload_t;

void battleship_reset_OPP_TURN_board_state(void);
void battleship_reset_MY_TURN_board_state(void);
bool battleship_draw_game_board(uint8_t player_id);
bool battleship_PLACE_SHIP_draw_ship(battleship_payload_t *ship);
bool battleship_OPP_TURN_draw_cursor(uint8_t col, uint8_t row, uint32_t border_color, uint32_t fill_color);
battleship_box_status_t battleship_OPP_TURN_handle_fire(uint8_t row, uint8_t col, uint8_t player_id);
bool battleship_MY_TURN_draw_cursor(uint8_t col, uint8_t row, uint32_t border_color, uint32_t fill_color);

#endif // ECE353_FREERTOS

 #endif /* __BATTLESHIP_H__ */