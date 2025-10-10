/**
 * @file battleship.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-20
 * 
 * @copyright Copyright (c) 2025
 * 
 */

 #include "battleship.h"

 #ifdef ECE353_FREERTOS

/**
 * @brief Get the coordinates of a box on the LCD screen.
 * 
 * @param coord Pointer to the lcd_coord_t structure to store the coordinates.
 * @param col The column of the box (0-9).
 * @param row The row of the box (0-9).
 * @return true if the coordinates were successfully calculated, false otherwise.
 */
bool battleship_get_box_coordinates(lcd_coord_t *coord, uint8_t col, uint8_t row){
    if( row < 10 && col < 10){
        coord->x = BATTLE_SHIP_LEFT_MARGIN + (col * BATTLESHIP_BOX_WIDTH);
        coord->y = BATTLE_SHIP_TOP_MARGIN + (row * BATTLESHIP_BOX_HEIGHT);
        return true;
    } else {
        return false; // Invalid row or column
    }
}

/**
 * @brief  Draw a 10x10 grid of blue Battleship rectangles.
 * Each rectangle is 20 pixels by 20 pixels.
 * 
 * @param player_id 
 * @return true if the game board was drawn successfully, false otherwise.
 */
bool battleship_draw_game_board(uint8_t player_id){
    uint8_t row;
    uint8_t col;
    lcd_coord_t coord;
    
    for(row = 0; row <= 9; row++){
        for(col = 0; col <= 9; col++){
            if(!battleship_get_box_coordinates(&coord, col, row)){
                printf("Failed to get box coordinates for row: %d, col: %d\n", row, col);
                return false; // Failed to get box coordinates
            }
            // Draw the outer rectangle: a 20×20 pixel blue square
            lcd_draw_rectangle(
                coord.x, // x_start
                coord.y, // y_start
                BATTLESHIP_BOX_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT, // height
                LCD_COLOR_BLUE, // fill color
                false); // not centered
            // Draw the inner rectangle: a 16×16 pixel white square
            lcd_draw_rectangle(
                coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
                coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
                BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
                LCD_COLOR_WHITE, // fill color
                false); // not centered
        }
    }

    return true;
}

/**
 * @brief Draws the cursor for the currently active location by changing the color of the box border.
 * 
 * @param col 
 * @param row 
 * @return true if the cursor was drawn successfully, false otherwise.
 */
bool battleship_draw_cursor(uint8_t col, uint8_t row, uint16_t border_color, uint16_t fill_color){
    lcd_coord_t coord;
    if(!battleship_get_box_coordinates(&coord, col, row)){
        return false; // Failed to get box coordinates
    }
    
    // Draw the outer rectangle: a 20×20 pixel border
    lcd_draw_rectangle(
        coord.x, // x_start
        coord.y, // y_start
        BATTLESHIP_BOX_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT, // height
        border_color, // border color
        false); // not centered
    // Draw the inner rectangle: a 16×16 pixel fill
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        fill_color, // fill color
        false); // not centered

    return true;
}

/**
 * @brief 
 *  Restores a box border to the color of the game board 
 * @param col 
 * @param row 
 * @param player_id 
 * @return true 
 * @return false 
 */
bool battleship_clear_cursor(uint8_t col, uint8_t row, uint8_t player_id)
{
    return false;
}
#endif