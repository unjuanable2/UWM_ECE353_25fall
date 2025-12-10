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
#include "lcd-io.h"
 #include "task_lcd.h"

 #ifdef ECE353_FREERTOS

 // Added for hw06
 #include "task_console.h"

 // border color of this cell:
static uint32_t g_board_border_color[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Used in OPPONENT_TURN state
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// true = this cell already has a ship drawn on it
static bool g_OPP_TURN_board_occupied[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
// fill color of this cell
static uint32_t g_OPP_TURN_board_fill_color[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
// ship type of this cell
static battleship_type_t g_OPP_TURN_board_ship_type[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
// how many cells of this ship are left un-hit: 0->CARRIER, 1->BATTLESHIP, 2->CRUISER, 3->SUBMARINE, 4->DESTROYER
static uint8_t g_OPP_TURN_ship_cells_left[5];
void battleship_reset_OPP_TURN_board_state(void){
    for (uint8_t r = 0; r < BATTLESHIP_GRID_ROWS; r++) {
        for (uint8_t c = 0; c < BATTLESHIP_GRID_COLS; c++) {
            g_OPP_TURN_board_occupied[r][c]    = false;
            g_OPP_TURN_board_fill_color[r][c]  = bg_color_based_on_light_sensor;
            g_OPP_TURN_board_ship_type[r][c]   = BATTLESHIP_TYPE_NONE;
        }
    }
    g_OPP_TURN_ship_cells_left[0] = 5; // Carrier
    g_OPP_TURN_ship_cells_left[1] = 4; // Battleship
    g_OPP_TURN_ship_cells_left[2] = 3; // Cruiser
    g_OPP_TURN_ship_cells_left[3] = 3; // Submarine
    g_OPP_TURN_ship_cells_left[4] = 2; // Destroyer
}

/////////////////////////////////////////////////////////////////////////////////
// Used in MY_TURN state
/////////////////////////////////////////////////////////////////////////////////
// fill color of this cell
static bool g_MY_TURN_board_occupied[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
static uint32_t g_MY_TURN_board_fill_color[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
void battleship_reset_MY_TURN_board_state(void){
    for (uint8_t r = 0; r < BATTLESHIP_GRID_ROWS; r++) {
        for (uint8_t c = 0; c < BATTLESHIP_GRID_COLS; c++) {
            g_MY_TURN_board_occupied[r][c]   = false;
            g_MY_TURN_board_fill_color[r][c] = bg_color_based_on_light_sensor;
        }
    }
}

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
        coord->x = BATTLESHIP_LEFT_MARGIN + (col * BATTLESHIP_BOX_WIDTH);
        coord->y = BATTLESHIP_TOP_MARGIN + (row * BATTLESHIP_BOX_HEIGHT);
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
                return false; // Failed to get box coordinates
            }

            if (player_id == 1){
                // For Player 1, draw a 20×20 pixel blue square
                lcd_draw_rectangle(
                coord.x, // x_start
                coord.y, // y_start
                BATTLESHIP_BOX_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT, // height
                BATTLESHIP_PLAYER_1_COLOR, // fill color
                false); // not centered

                // Update border color of this cell
                g_board_border_color[row][col] = BATTLESHIP_PLAYER_1_COLOR;
            } else if (player_id == 2){
                // For Player 2, draw a 20×20 pixel red square
                lcd_draw_rectangle(
                coord.x, // x_start
                coord.y, // y_start
                BATTLESHIP_BOX_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT, // height
                BATTLESHIP_PLAYER_2_COLOR, // fill color
                false); // not centered

                // Update border color of this cell
                g_board_border_color[row][col] = BATTLESHIP_PLAYER_2_COLOR;
            } else { // For INIT state or any other, draw a 20×20 pixel white square
                lcd_draw_rectangle(
                coord.x, // x_start
                coord.y, // y_start
                BATTLESHIP_BOX_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT, // height
                (bg_color_based_on_light_sensor == LCD_COLOR_BLACK) ? LCD_COLOR_WHITE : LCD_COLOR_BLACK, // fill color
                false); // not centered
            } 
            
            // Draw the inner rectangle: a 16×16 pixel black square
            lcd_draw_rectangle(
                coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
                coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
                BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
                BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
                bg_color_based_on_light_sensor, // fill color
                false); // not centered
        }
    }

    return true;
}

/**
 * @brief Draws a ship on the LCD screen.
 * 
 * @param ship Pointer to the battleship_payload_t structure containing ship information.
 * @return true if the ship was drawn successfully, false otherwise.
 */
bool battleship_PLACE_SHIP_draw_ship(battleship_payload_t *ship){
    if(ship == NULL){
        return false;
    }

    // Determine ship length and name based on type
    uint8_t ship_length;
    char *ship_name;
    if(ship->type == BATTLESHIP_TYPE_CARRIER){
        ship_length = 5;
        ship_name = "Carrier";
    } else if(ship->type == BATTLESHIP_TYPE_BATTLESHIP){
        ship_length = 4;
        ship_name = "Battleship";
    } else if(ship->type == BATTLESHIP_TYPE_CRUISER){
        ship_length = 3;
        ship_name = "Cruiser";
    } else if(ship->type == BATTLESHIP_TYPE_SUBMARINE){
        ship_length = 3;
        ship_name = "Submarine";
    } else if(ship->type == BATTLESHIP_TYPE_DESTROYER){
        ship_length = 2;
        ship_name = "Destroyer";
    } else {
        return false; // Invalid ship type
    }

    // Validate all coordinate parameters before drawing
    if(ship->col >= 10 || ship->row >= 10){ // Invalid starting coordinates
        task_console_printf("Correctly detected invalid ship placement (invalid coordinates)\n");
        return false; 
    }
    if(ship->horizontal){// Horizontal ship
        if(ship->col + ship_length > 10){
            task_console_printf("Correctly detected invalid ship placement (too far right)\n");
            return false; 
        }
    } else { // Vertical ship
        if(ship->row + ship_length > 10){
            task_console_printf("Correctly detected invalid ship placement (too far down)\n");
            return false; 
        }
    }

    // Verify that no part of the ship overlaps with an existing ship
    for (uint8_t i = 0; i < ship_length; i++) {
        uint8_t cell_row = ship->row + (ship->horizontal ? 0 : i);
        uint8_t cell_col = ship->col + (ship->horizontal ? i : 0);
        if (g_OPP_TURN_board_occupied[cell_row][cell_col]) {
            task_console_printf("Detected invalid ship placement (overlap at row=%d, col=%d)\n",
                                cell_row, cell_col);
            return false;
        }
    }

    // Decide the color of the ship based on player ID
    uint32_t ship_color;
    if(ship->player_id == 1){
        ship_color = BATTLESHIP_PLAYER_1_COLOR;
    } else if(ship->player_id == 2){
        ship_color = BATTLESHIP_PLAYER_2_COLOR;
    } else {
        task_console_printf("Invalid player ID: %d\n", ship->player_id);
        return false; // Invalid player ID
    }

    // Draw the ship on the LCD
    if(ship->horizontal){ // Horizontal ship
        for(uint8_t i = 0; i < ship_length; i++){
            if(!battleship_OPP_TURN_draw_cursor(ship->col+i, ship->row, ship_color, ship_color)){
                task_console_printf("Failed to draw %s at (%d, %d)\n", ship_name, ship->row, ship->col+i);
                return false;
            } else {
                // Update internal board state
                g_OPP_TURN_board_occupied[ship->row][ship->col+i] = true;
                g_OPP_TURN_board_fill_color[ship->row][ship->col+i] = ship_color;
                g_OPP_TURN_board_ship_type[ship->row][ship->col+i] = ship->type;
            }
        }
        // Successfully drew the ship
        task_console_printf("Drew %s successfully at (%d, %d)\n",ship_name, ship->row, ship->col);
    } else { // Vertical ship
        for(uint8_t i = 0; i < ship_length; i++){
            if(!battleship_OPP_TURN_draw_cursor(ship->col, ship->row+i, ship_color, ship_color)){
                task_console_printf("Failed to draw %s at (%d, %d)\n", ship_name, ship->row+i, ship->col);
                return false;
            } else {
                // Update internal board state
                g_OPP_TURN_board_occupied[ship->row+i][ship->col] = true;
                g_OPP_TURN_board_fill_color[ship->row+i][ship->col] = ship_color;
                g_OPP_TURN_board_ship_type[ship->row+i][ship->col] = ship->type;
            }
        }
        // Successfully drew the ship
        task_console_printf("Drew %s successfully at (%d, %d)\n", ship_name, ship->row, ship->col);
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
bool battleship_OPP_TURN_draw_cursor(uint8_t col, uint8_t row, uint32_t border_color, uint32_t fill_color){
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

    // Determine the actual fill color based on whether the cell is occupied
    uint32_t actual_fill_color;
    if(g_OPP_TURN_board_occupied[row][col]){ // If there is a ship in this cell
        actual_fill_color = g_OPP_TURN_board_fill_color[row][col]; // Use the stored fill color
    } else { // If there is no ship in this cell
        actual_fill_color = fill_color; // Default fill color for empty cell
    }
    // Draw the inner rectangle: a 16×16 pixel fill
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        actual_fill_color, // fill color
        false); // not centered

    return true;
}



/**
 * @brief handle received FIRE ipc packet, used only in OPP_TURN state
 * 
 */
battleship_box_status_t battleship_OPP_TURN_handle_fire(uint8_t row, uint8_t col, uint8_t player_id){
    //////////////////////////////////////////////////////////////////////////////////////////
    // 1. If received invalid row/col, treat as MISS
    //////////////////////////////////////////////////////////////////////////////////////////
    if (row < 0 ||row >= BATTLESHIP_GRID_ROWS || col < 0 || col >= BATTLESHIP_GRID_COLS){
        return LCD_BOX_STATUS_MISS;
    }

    //////////////////////////////////////////////////////////////////////////////////////////
    // 2. If there is no ship in this cell
    //////////////////////////////////////////////////////////////////////////////////////////
    if(!g_OPP_TURN_board_occupied[row][col]){
        // Mark this cell as miss by changing its fill color to white
        g_OPP_TURN_board_fill_color[row][col] = LCD_COLOR_YELLOW;
        // Draw this cell white as miss
        lcd_coord_t coord;
        if(!battleship_get_box_coordinates(&coord, col, row)){
            return false; // Failed to get box coordinates
        }
        lcd_draw_rectangle(
            coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
            coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
            BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
            BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
            LCD_COLOR_YELLOW, // fill color
            false); // not centered

        return LCD_BOX_STATUS_MISS; // Miss
    } 
    
    ///////////////////////////////////////////////////////////////////////////////////////////////
    // 3. If there is a ship in this cell： The opponent hit my ship
    ///////////////////////////////////////////////////////////////////////////////////////////////
    // Mark this cell as hit by changing its fill color based on player ID
    g_OPP_TURN_board_fill_color[row][col] = (player_id == 1) ? BATTLESHIP_PLAYER_2_COLOR : BATTLESHIP_PLAYER_1_COLOR;
    // Draw this cell red as hit
    lcd_coord_t coord;
    if(!battleship_get_box_coordinates(&coord, col, row)){
        return false; // Failed to get box coordinates
    }
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        (player_id == 1) ? BATTLESHIP_PLAYER_2_COLOR : BATTLESHIP_PLAYER_1_COLOR, // fill color
        false); // not centered
    
    // Decrement the ship cells left counter
    battleship_type_t ship_type = g_OPP_TURN_board_ship_type[row][col];
    switch(ship_type){
        case BATTLESHIP_TYPE_CARRIER:
            g_OPP_TURN_ship_cells_left[0]--;
            // Check if this ship is sunk
            if (g_OPP_TURN_ship_cells_left[0] == 0) {
                task_console_printf("Your Carrier (ship 1) has been sunk!\n");
                return LCD_BOX_STATUS_EMPTY;
            }
            break;
        case BATTLESHIP_TYPE_BATTLESHIP:
            g_OPP_TURN_ship_cells_left[1]--;
            // Check if this ship is sunk
            if (g_OPP_TURN_ship_cells_left[1] == 0) {
                task_console_printf("Your Battleship (ship 2) has been sunk!\n");
                return LCD_BOX_STATUS_EMPTY;
            }
            break;
        case BATTLESHIP_TYPE_CRUISER:
            g_OPP_TURN_ship_cells_left[2]--;
            // Check if this ship is sunk
            if (g_OPP_TURN_ship_cells_left[2] == 0) {
                task_console_printf("Your Cruiser (ship 3) has been sunk!\n");
                return LCD_BOX_STATUS_EMPTY;
            }
            break;
        case BATTLESHIP_TYPE_SUBMARINE:
            g_OPP_TURN_ship_cells_left[3]--;
            // Check if this ship is sunk
            if (g_OPP_TURN_ship_cells_left[3] == 0) {
                task_console_printf("Your Submarine (ship 4) has been sunk!\n");
                return LCD_BOX_STATUS_EMPTY;
            }
            break;
        case BATTLESHIP_TYPE_DESTROYER:
            g_OPP_TURN_ship_cells_left[4]--;
            // Check if this ship is sunk
            if (g_OPP_TURN_ship_cells_left[4] == 0) {
                task_console_printf("Your Destroyer (ship 5) has been sunk!\n");
                return LCD_BOX_STATUS_EMPTY;
            }
            break;
        default:
            break;
    }
    // If the ship is not sunk yet
    return LCD_BOX_STATUS_HIT;
}

bool battleship_MY_TURN_draw_cursor(uint8_t col, uint8_t row, uint32_t border_color, uint32_t fill_color){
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

    
    // Determine the actual fill color based on whether the cell is occupied
    uint32_t actual_fill_color;
    if(g_MY_TURN_board_occupied[row][col]){ // If there is a ship in this cell
        actual_fill_color = g_MY_TURN_board_fill_color[row][col]; // Use the stored fill color
    } else { // If there is no ship in this cell
        actual_fill_color = fill_color; // Default fill color for empty cell
    }
    // Draw the inner rectangle: a 16×16 pixel fill
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        actual_fill_color, // fill color
        false); // not centered

    return true;
}

/**
 * @brief 
 * 
 */
bool battleship_MY_TURN_draw_hit(uint8_t col, uint8_t row){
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
        g_board_border_color[row][col], // border color, opponent's color
        false); // not centered

    // Draw the inner rectangle: a 16×16 pixel fill in red color to indicate hit
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        (g_board_border_color[row][col] == LCD_COLOR_RED) ? LCD_COLOR_BLUE : LCD_COLOR_RED, // fill color for hit
        false); // not centered

    // update internal board state
    g_MY_TURN_board_occupied[row][col] = true;
    g_MY_TURN_board_fill_color[row][col] = (g_board_border_color[row][col] == LCD_COLOR_RED) ? LCD_COLOR_BLUE : LCD_COLOR_RED;
}

/**
 * @brief 
 * 
 */
bool battleship_MY_TURN_draw_miss(uint8_t col, uint8_t row){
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
        g_board_border_color[row][col], // border color
        false); // not centered

    // Draw the inner rectangle: a 16×16 pixel fill in red color to indicate hit
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        LCD_COLOR_YELLOW, // fill color for miss
        false); // not centered

    // update internal board state
    g_MY_TURN_board_occupied[row][col] = true;
    g_MY_TURN_board_fill_color[row][col] = LCD_COLOR_YELLOW;
}

/**
 * @brief Restores a box border to the color of the game board 
 * @param col 
 * @param row 
 * @return true 
 * @return false 
 */
bool battleship_clear_cursor(uint8_t col, uint8_t row){
    lcd_coord_t coord;
    if(!battleship_get_box_coordinates(&coord, col, row)){
        return false; // Failed to get box coordinates
    }

    // erase the outer rectangle: restore border color based on player ID
    lcd_draw_rectangle(
        coord.x, // x_start
        coord.y, // y_start
        BATTLESHIP_BOX_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT, // height
        g_board_border_color[row][col], // restore border color
        false); // not centered

    // erase the inner rectangle: restore fill color to black
    uint32_t actual_fill_color;
    if(g_OPP_TURN_board_occupied[row][col]){ // If there is a ship in this cell
        actual_fill_color = g_OPP_TURN_board_fill_color[row][col]; // Use the stored fill color
    } else { // If there is no ship in this cell
        actual_fill_color = bg_color_based_on_light_sensor; // Default fill color for empty cell
    }
    lcd_draw_rectangle(
        coord.x + BATTLESHIP_BORDER_WIDTH/2, // x_start
        coord.y + BATTLESHIP_BORDER_WIDTH/2, // y_start
        BATTLESHIP_BOX_WIDTH - BATTLESHIP_BORDER_WIDTH, // width
        BATTLESHIP_BOX_HEIGHT - BATTLESHIP_BORDER_WIDTH, // height
        actual_fill_color, // restore fill color
        false); // not centered

    return true;
}

/**
 * @brief Sends a message to draw all valid ships on the LCD. 
 * Only used in hw02.c
 * 
 * @param xQueue_LCD 
 * @param xQueue_LCD_response 
 * @return true 
 * @return false 
 */
bool send_draw_valid_ships(QueueHandle_t xQueue_LCD, QueueHandle_t xQueue_LCD_response){
    // send LCD_CMD_DRAW_SHIP for each ship
    lcd_msg_t lcd_msg;
    lcd_msg.command = LCD_CMD_DRAW_SHIP;
    lcd_msg.response_queue = xQueue_LCD_response;
    battleship_payload_t ship;
    
    // variable to hold response status from LCD task
    lcd_cmd_status_t cmd_status;
    
    // Carrier (9,0) (horizontal)
    ship.row = 9;
    ship.col = 0;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = true;
    ship.type = BATTLESHIP_TYPE_CARRIER; // 5 spaces
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_SHIP for carrier (valid placement) failed\n");
        return false;
    }

    // Battleship (0,0) (horizontal)
    ship.row = 0;
    ship.col = 0;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = true;
    ship.type = BATTLESHIP_TYPE_BATTLESHIP;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_SHIP for battleship (valid placement) failed\n");
        return false;
    }

    // Destroyer (2,2) (Vertical)
    ship.row = 2;
    ship.col = 2;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = false;
    ship.type = BATTLESHIP_TYPE_DESTROYER;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_SHIP for destroyer (valid placement)failed\n");
        return false;
    }
    
    // Submarine (5,5) (horizontal)
    ship.row = 5;
    ship.col = 5;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = true;
    ship.type = BATTLESHIP_TYPE_SUBMARINE;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_SHIP for submarine (valid placement) failed\n");
        return false;
    }

    // Cruiser (7,7) (vertical)
    ship.row = 7;
    ship.col = 7;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = false;
    ship.type = BATTLESHIP_TYPE_CRUISER;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        printf("LCD_CMD_DRAW_SHIP for cruiser (valid placement) failed\n");
        return false;
    }

    return true;
}

/**
 * @brief Sends a message to draw all invalid ships on the LCD.
 * Only used in hw02.c
 * 
 * @param xQueue_LCD 
 * @param xQueue_LCD_response 
 * @return true 
 * @return false 
 */
bool send_draw_invalid_ships(QueueHandle_t xQueue_LCD, QueueHandle_t xQueue_LCD_response){
    // send LCD_CMD_DRAW_SHIP for each ship
    lcd_msg_t lcd_msg;
    lcd_msg.command = LCD_CMD_DRAW_SHIP;
    lcd_msg.response_queue = xQueue_LCD_response;
    battleship_payload_t ship;
    
    // variable to hold response status from LCD task
    lcd_cmd_status_t cmd_status;
    
    // Battleship (0,7) (horizontal) - invalid
    ship.row = 0;
    ship.col = 7;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = true;
    ship.type = BATTLESHIP_TYPE_BATTLESHIP;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_ERROR){
        printf("LCD_CMD_DRAW_SHIP for battleship (invalid placement) did not fail as expected\n");
        return false;
    }

    // Submarine (8,0) (vertical) - invalid
    ship.row = 8;
    ship.col = 0;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = false;
    ship.type = BATTLESHIP_TYPE_SUBMARINE;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_ERROR){
        printf("LCD_CMD_DRAW_SHIP for submarine (invalid placement) did not fail as expected\n");
        return false;
    }

    // Carrier (15,0) (vertical) - invalid
    ship.row = 15;
    ship.col = 0;
    ship.border_color = LCD_COLOR_BLUE;
    ship.fill_color = LCD_COLOR_BLUE;
    ship.horizontal = false;
    ship.type = BATTLESHIP_TYPE_CARRIER;
    lcd_msg.payload.battleship = ship;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_ERROR){
        printf("LCD_CMD_DRAW_SHIP for carrier (invalid placement) did not fail as expected\n");
        return false;
    }
    return true;
}
#endif