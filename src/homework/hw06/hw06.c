/**
 * @file hw06.c
 * @author Jianing Ou (jou32@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "cyhal_hw_types.h"
#include "lcd-io.h"
#include "main.h"
#include "projdefs.h"

#if defined(HW06)
#include "drivers.h"
#include "battleship.h"
#include "devices.h"
#include "task_ipc.h" 
#include "task_lcd.h"
#include "task_console.h"
#include "task_io_expander.h"
#include "task_light_sensor.h"
#include "task_temp_sensor.h"
#include "task_eeprom.h"
#include "task_imu.h"
#include "task_joystick.h"
#include "leds.h"
#include "buttons.h"
#include "buzzer.h"
#include "joystick.h"

char APP_DESCRIPTION[] = "ECE353: HW06 - Battleship Game";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/
typedef enum{
    GAME_STATE_INIT = 0,
    GAME_STATE_DECIDE_PLAYER, // Decide who is Player1/Player2
    GAME_STATE_PLACE_SHIPS, // Both players place ships
    GAME_STATE_WAIT_READY, // Wait for both players to finish placing ships and be ready
    GAME_STATE_MY_TURN, // 
    GAME_STATE_OPP_TURN, // 
    GAME_STATE_GAME_OVER // 
} game_state_t;

typedef enum {
    CELL_EMPTY = 0, // displayed as black
    CELL_MY_SHIP_NOT_HIT, // my ship that is not hit, displayed on opponent_turn_board as blue/red based on my player1/2
    CELL_MY_SHIP_HIT, // my ship that has been hit, displayed on opponent_turn_board as blue/red based on my player2/1
    CELL_OPPONENT_MISS,// Opponent missed, displayed on opponent_turn_board as white
} cell_opponent_turn_state;

typedef enum {
    CELL_TARGET_EMPTY = 0, // displayed as black
    CELL_TARGET_HIT, // I hit opponent's ship, displayed as blue/red based on my player1/2
    CELL_TARGET_MISS   // I missed opponent's ship, displayed as white
} cell_my_turn_state;

typedef struct{
    uint8_t I_am_player1; // 1 if I am player 1, 0 if I am player 2
    uint8_t first_game; // 1 If this is the first game, 0 otherwise
    uint8_t GAME_STATE_INIT_init; // 1 if first time entering INIT state
    
    ///////////////////////// For ship placement ////////////////////////////
    uint8_t GAME_STATE_PLACE_SHIPS_init; // 1 if first time entering PLACE_SHIPS state
    uint8_t num_ships_placed; // Number of my ships placed, 0 initially, max 5
    uint8_t PlaceShip_cursor_row;
    uint8_t PlaceShip_cursor_col;
    uint8_t PlaceShip_horizontal; // 1 = horizontal, 0 = vertical
    TickType_t PlaceShip_last_move_tick; // Tick count of last IMU movement

    ///////////////////////////// For gameplay //////////////////
    uint8_t GAME_STATE_MY_TURN_init; // 1 if first time entering MY_TURN state
    uint8_t GAME_STATE_OPP_TURN_init; // 1 if first time entering OPP_TURN state
    uint8_t GamePlay_cursor_row;
    uint8_t GamePlay_cursor_col;
    uint8_t my_hits;
    uint8_t my_misses;
    uint8_t my_sunk;
    uint8_t opponent_hits;
    uint8_t opponent_misses;
    uint8_t opponent_sunk;
    cell_opponent_turn_state opponent_turn_board[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];
    cell_my_turn_state my_turn_board[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS];

    ///////////////////////////// For game over //////////////////
    uint8_t I_win; // 1 if I win, 0 if I lose
    uint8_t OPP_win; // 1 if opponent wins, 0 if opponent loses

    ///////////////////////////// For background color //////////////////
    uint32_t bg_color_based_on_light_sensor; // background color based on light sensor reading

    game_state_t current_state;
    game_state_t next_state;
} game_info_t;

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
cyhal_i2c_t *I2C_Obj = NULL;
cyhal_spi_t *SPI_Obj = NULL;

SemaphoreHandle_t Semaphore_I2C = NULL;
SemaphoreHandle_t Semaphore_SPI = NULL;

EventGroupHandle_t ECE353_RTOS_Events;

extern uint8_t g_last_fire_row_from_opponent;
extern uint8_t g_last_fire_col_from_opponent;

// Used to receive responses from external devices
// Every member is device_response_msg_t
QueueHandle_t Queue_System_Control_Responses;

// Used to receive responses from task_lcd.c
// Every member is lcd_cmd_status_t
QueueHandle_t xQueue_LCD_response;

// Used to receive joystick positions
// defined in task_joystick.c
extern QueueHandle_t Queue_Joystick;

// Used to receive light sensor readings
QueueHandle_t Queue_LIGHT_SENSOR_response;

///////////////////////// Used for ship placement ////////////////////////////
static const battleship_type_t PlaceShip_ship_order[5] = {
    BATTLESHIP_TYPE_CARRIER,
    BATTLESHIP_TYPE_BATTLESHIP,
    BATTLESHIP_TYPE_CRUISER,
    BATTLESHIP_TYPE_SUBMARINE,
    BATTLESHIP_TYPE_DESTROYER
};
// the minimum interval between two IMU movements is 500 ms
const TickType_t IMU_MOVE_INTERVAL = pdMS_TO_TICKS(500);
// the threshold to detect tilt movement
const int16_t IMU_TILT_THRESHOLD = 4000;

// light sensor threshold to detect cover/uncover
const uint16_t LIGHT_SENSOR_COVER_THRESHOLD = 100;
static uint16_t light_sensor_reading;
uint32_t bg_color_based_on_light_sensor;

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/
void task_system_control(void *arg);

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
/**
 * @brief Every time I enter GAME_STATE_MY_TURN, draw my_turn_board
 * display opponent's color
 */
bool system_draw_my_turn_board(cell_my_turn_state board[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS],
                               uint8_t I_am_player1){
    uint8_t player_id = I_am_player1 ? 2 : 1; // display opponent's board
    uint16_t my_color   = I_am_player1 ? BATTLESHIP_PLAYER_1_COLOR : BATTLESHIP_PLAYER_2_COLOR;
    uint16_t opponent_color = I_am_player1 ? BATTLESHIP_PLAYER_2_COLOR : BATTLESHIP_PLAYER_1_COLOR;
    uint16_t miss_color = LCD_COLOR_YELLOW;

    // draw base board based on player_id
    system_draw_board(xQueue_LCD_response, player_id);

    // redraw every cell based on my_turn_board
    for (uint8_t r = 0; r < BATTLESHIP_GRID_ROWS; r++) {
        for (uint8_t c = 0; c < BATTLESHIP_GRID_COLS; c++) {
            switch (board[r][c]) {
                case CELL_TARGET_HIT: // border: my_color, fill: my_color
                    system_MY_TURN_draw_new_cursor(xQueue_LCD_response, c, r, opponent_color, my_color);
                    break;
                case CELL_TARGET_MISS: // border: my_color, fill: white
                    system_MY_TURN_draw_new_cursor(xQueue_LCD_response, c, r, opponent_color, miss_color);
                    break;
                case CELL_TARGET_EMPTY:
                default:
                    break;
            }
        }
    }
    return true;
}

/**
 * @brief Every time I enter GAME_STATE_OPP_TURN, draw opponent_turn_board
 * display my color
 * @param board 
 * @param I_am_player1 
 * @return true 
 * @return false 
 */
bool system_draw_opponent_turn_board(cell_opponent_turn_state board[BATTLESHIP_GRID_ROWS][BATTLESHIP_GRID_COLS],
                                     uint8_t I_am_player1){
    uint8_t player_id = I_am_player1 ? 1 : 2;
    uint16_t my_color   = I_am_player1 ? BATTLESHIP_PLAYER_1_COLOR : BATTLESHIP_PLAYER_2_COLOR;
    uint16_t opponent_color = I_am_player1 ? BATTLESHIP_PLAYER_2_COLOR : BATTLESHIP_PLAYER_1_COLOR;
    uint16_t miss_color = LCD_COLOR_YELLOW;

    // draw base board based on player_id
    system_draw_board(xQueue_LCD_response, player_id);

    for (uint8_t r = 0; r < BATTLESHIP_GRID_ROWS; r++) {
        for (uint8_t c = 0; c < BATTLESHIP_GRID_COLS; c++) {
            switch (board[r][c]) {
                // systen_draw_OPP_TURN_new_cursor(xQueue_LCD_response, c, r, my_color, don't_care);
                case CELL_MY_SHIP_NOT_HIT: // my ship not hit: border my_color, fill my_color
                    system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, c, r, my_color, my_color);
                    break;
                case CELL_MY_SHIP_HIT: // my ship hit: border my_color, fill opponent_color
                    system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, c, r, my_color, opponent_color);
                    break;
                case CELL_OPPONENT_MISS: // opponent miss: border my_color, fill white
                    system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, c, r, my_color, miss_color);
                    break;
                case CELL_EMPTY:
                default:
                    break;
            }
        }
    }
    return true;
}

static uint8_t get_ship_size_from_type(battleship_type_t type){
    switch (type) {
        case BATTLESHIP_TYPE_CARRIER:    return 5;
        case BATTLESHIP_TYPE_BATTLESHIP: return 4;
        case BATTLESHIP_TYPE_CRUISER:    return 3;
        case BATTLESHIP_TYPE_SUBMARINE:  return 3;
        case BATTLESHIP_TYPE_DESTROYER:  return 2;
        default:                         return 0;
    }
}


/**
 * @brief 
 * This function will initialize all of the software resources for the 
 * System Control Task
 * @return true 
 * @return false 
 */
bool task_system_control_resources_init(void){
    /* Create the I2C Semaphore */
    Semaphore_I2C = xSemaphoreCreateMutex();
    if (Semaphore_I2C == NULL){
        return false;
    }

    /* Create the SPI Semaphore */
    Semaphore_SPI = xSemaphoreCreateMutex();
    if (Semaphore_SPI == NULL){
        return false;
    }

    /* Create the IO Expander Response Queue */
    Queue_System_Control_Responses = xQueueCreate(1, sizeof(device_response_msg_t));
    if (Queue_System_Control_Responses == NULL){
        return false;
    }

    // Initialize the LCD response queue
    xQueue_LCD_response = xQueueCreate(1, sizeof(lcd_cmd_status_t));
    if (xQueue_LCD_response == NULL){
        printf("Failed to create LCD response queue\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    // Initialize the Light Sensor response queue
    Queue_LIGHT_SENSOR_response = xQueueCreate(1, sizeof(device_response_msg_t));
    if (Queue_LIGHT_SENSOR_response == NULL){
        printf("Failed to create Light Sensor response queue\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    // Create the RTOS event group
    ECE353_RTOS_Events = xEventGroupCreate();
    if (ECE353_RTOS_Events == NULL){
        printf("Failed to create RTOS Events\n\r");
        for(int i = 0; i < 100000; i++) {}
        CY_ASSERT(0);
    }

    /* Create the System Control Task */
    if (xTaskCreate(
        task_system_control,
        "System Control Task",
        configMINIMAL_STACK_SIZE*5,
        NULL,
        tskIDLE_PRIORITY + 1,
        NULL) != pdPASS)
    {
        return false;
    }

    return true;
}

/**
 * @brief 
 * This function implements the behavioral requirements for the ICE 
 * @param arg 
 */
void task_system_control(void *arg){
    (void)arg; // Unused parameter

    task_console_printf("Starting System Control Task\r\n");

    /* Configure the IO Expander*/
    system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_CONFIG, 0x80); //Set P7 as input, all others as outputs
    // Write 0x1000_0000 to CONFIG register (0x03) to
    // set Pin7 as input and all others as outputs(Pin0-Pin6)
    /* Set the initial state of the LEDs*/
    //system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_OUTPUT_PORT, 0x00);
    // Write value to OUTPUT PORT register (0x01) to 
    // turn on LED0: led_value = 0x0000_0001
    // turn on LED1: led_value = 0x0000_0010
    // turn on LED2: led_value = 0x0000_0100
    // turn on LED3: led_value = 0x0000_1000
    // turn on LED4: led_value = 0x0001_0000
    // turn on LED5: led_value = 0x0010_0000
    // turn on LED6: led_value = 0x0100_0000 = 0x40
    // turn off all LEDs: led_value = 0x000_0000

    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;
    char *state_msg;
    char *hits_msg;
    char *misses_msg;
    EventBits_t game_state_events;
    EventBits_t game_state_events_2;
    static game_info_t game_info;
    game_info.current_state = GAME_STATE_INIT;
    game_info.first_game = 1; // First game
    game_info.GAME_STATE_INIT_init = 1; // first time entering INIT state
    bg_color_based_on_light_sensor = LCD_COLOR_BLACK; // default background color

    while(1){
        switch(game_info.current_state){
            case GAME_STATE_INIT: 
                ////////////////////////////////////////////////////////////////////////////////
                // If this is the first time entering INIT state, draw initial messages
                ////////////////////////////////////////////////////////////////////////////////
                if (game_info.GAME_STATE_INIT_init){
                    game_info.GAME_STATE_INIT_init = 0; // clear init flag

                    /////////////////////////////////////////////////////////////////////////////
                    // clear screen
                    /////////////////////////////////////////////////////////////////////////////
                    lcd_msg.command = LCD_CMD_CLEAR_SCREEN;
                    lcd_msg.response_queue = xQueue_LCD_response;
                    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
                    // Wait for response
                    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
                    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
                        task_console_printf("LCD_CMD_CLEAR_SCREEN failed\n");
                    }

                    /////////////////////////////////////////////////////////////////////////////
                    // Draw "SW2 to confirm light" at (210, 120) and (210, 160)
                    /////////////////////////////////////////////////////////////////////////////
                    state_msg = pvPortMalloc(31);  // "Press SW3 to confirm:" + "\0" = 31 bytes
                    strcpy(state_msg, "Press SW3 to confirm:");
                    lcd_msg.payload.console.x_offset = 0;
                    lcd_msg.payload.console.y_offset = 40;
                    lcd_msg.payload.console.message = state_msg;    
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);       
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);

                    ////////////////////////////////////////////////////////////////////////////
                    // Initialize game state
                    ///////////////////////////////////////////////////////////////////////////
                    game_info.my_hits = 0;
                    game_info.my_misses = 0;
                    game_info.my_sunk = 0;
                    game_info.opponent_hits = 0;
                    game_info.opponent_misses = 0;
                    game_info.opponent_sunk = 0;
                    game_info.num_ships_placed = 0;
                    game_info.I_win = 0;
                    game_info.OPP_win = 0;
                    memset(game_info.my_turn_board, 0, sizeof(game_info.my_turn_board));
                    memset(game_info.opponent_turn_board, 0, sizeof(game_info.opponent_turn_board));
                    battleship_reset_MY_TURN_board_state();
                    battleship_reset_OPP_TURN_board_state();
                    system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_OUTPUT_PORT, 0x00); // turn off all LEDs
                }

                ////////////////////////////////////////////////////////////////////////////////
                // Read light sensor to set background color
                ////////////////////////////////////////////////////////////////////////////////
                system_sensors_get_light(Queue_LIGHT_SENSOR_response, &light_sensor_reading);
                if (light_sensor_reading > LIGHT_SENSOR_COVER_THRESHOLD){
                    bg_color_based_on_light_sensor = LCD_COLOR_WHITE;

                    // Draw "Light Mode" at (50, 80)
                    state_msg = pvPortMalloc(11);  // "Light Mode" + '\0' = 11 bytes
                    strcpy(state_msg, "Light Mode");
                    lcd_msg.payload.console.x_offset = 0;
                    lcd_msg.payload.console.y_offset = 80;
                    lcd_msg.payload.console.message = state_msg; 
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console); 
                } else {
                    bg_color_based_on_light_sensor = LCD_COLOR_BLACK;

                    // Draw "Dark Mode" at (50, 80)
                    state_msg = pvPortMalloc(10);  // "Dark Mode" + '\0 = 10 bytes
                    strcpy(state_msg, "Dark Mode");
                    lcd_msg.payload.console.x_offset = 0;
                    lcd_msg.payload.console.y_offset = 80;
                    lcd_msg.payload.console.message = state_msg; 
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                }
                
                ////////////////////////////////////////////////////////////////////////////
                // Wait for SW2 press
                ////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_BUTTON_SW3_PRESSED,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    pdMS_TO_TICKS(100));
                if(game_state_events & EVENT_BUTTON_SW3_PRESSED){
                    task_console_printf("SW3 pressed, confirming light condition: %s\n",
                        (bg_color_based_on_light_sensor == LCD_COLOR_WHITE) ? "bright" : "dark");

                    // clear any asserted EVENT_BUTTON_SW3_PRESSED bits
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW3_PRESSED);

                    // clear board based on light sensor
                    lcd_msg.command = LCD_CMD_CLEAR_SCREEN;
                    lcd_msg.response_queue = xQueue_LCD_response;
                    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
                    // Wait for response
                    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
                    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
                        task_console_printf("LCD_CMD_CLEAR_SCREEN failed\n");
                    }

                    // draw empty board based on light sensor
                    system_draw_board(xQueue_LCD_response, 0);

                    /////////////////////////////////////////////////////////////////////////////////
                    // draw "Press SW1 to start" at (210, 120) and (210, 160)
                    /////////////////////////////////////////////////////////////////////////////////
                    state_msg = pvPortMalloc(9);  // "PressSW1" + '\0' = 9 bytes
                    strcpy(state_msg, "PressSW1");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 120;
                    lcd_msg.payload.console.message = state_msg; 
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    state_msg = pvPortMalloc(10);  // "to start!" + '\0' = 10 bytes
                    strcpy(state_msg, "to start!");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 160;
                    lcd_msg.payload.console.message = state_msg; 
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    ////////////////////////////////////////////////////////////////////////
                    // draw "Hits: 0" at (210, 0) 
                    ///////////////////////////////////////////////////////////////////////
                    // Configure lcd_msg to draw "Hits: 0" at (210, 0)
                    hits_msg = pvPortMalloc(8);  // "Hits: 0" + '\0' = 8 字节
                    strcpy(hits_msg, "Hits: 0");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 0;
                    lcd_msg.payload.console.message = hits_msg; 
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    ////////////////////////////////////////////////////////////////////////
                    // draw "Misses: 0" at (210, 40)
                    ////////////////////////////////////////////////////////////////////////
                    // Configure lcd_msg to draw "Miss: 0" at (210, 40)
                    misses_msg = pvPortMalloc(10);  // "Misses: 0" + '\0' = 10 bytes
                    strcpy(misses_msg, "Misses: 0");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 40;
                    lcd_msg.payload.console.message = misses_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    ///////////////////////////////////////////////////////////////////////////
                    // draw "Sunk: 0" at (210, 80)
                    ///////////////////////////////////////////////////////////////////////////
                    // Configure lcd_msg to draw "Sunk: 0" at (210, 80)
                    misses_msg = pvPortMalloc(8);  // "Sunk: 0" + '\0' = 8 bytes
                    strcpy(misses_msg, "Sunk: 0");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 80;
                    lcd_msg.payload.console.message = misses_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    // transition to next state
                    game_info.next_state = GAME_STATE_DECIDE_PLAYER;
                    break;
                } 
                break;
            case GAME_STATE_DECIDE_PLAYER:
                ///////////////////////////////////////////////////////////////////////////////
                // Wait for either SW1 press or IPC_GAME_CONTROL_NEW_GAME
                ///////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_BUTTON_SW1_PRESSED | EVENT_RX_IPC_GAME_CONTROL_NEW_GAME,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    portMAX_DELAY);

                if(game_info.first_game == 1){
                    game_info.first_game = 0;

                    if(game_state_events & EVENT_BUTTON_SW1_PRESSED){
                        task_console_printf("I am Player 1\r\n");
                        game_info.I_am_player1 = 1;
                        /////////////////////////////////////////////////////////////////////////
                        // Draw "You are Player1" at (210, 120) and (210, 160)
                        ////////////////////////////////////////////////////////////////////////
                        state_msg = pvPortMalloc(8);  // "You are" + '\0' = 8 字节
                        strcpy(state_msg, "You are");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 120;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        state_msg = pvPortMalloc(8);  // "Player1" + '\0' = 8 字节
                        strcpy(state_msg, "Player1");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 160;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // draw blue board
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        system_draw_board(xQueue_LCD_response, 1); // player_id = 1: blue board
                        vTaskDelay(pdMS_TO_TICKS(100));
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // send IPC_GAME_CONTROL_NEW_GAME ipc packet and wait to rx ACK IPC_GAME_CONTROL_ACK
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        if(ipc_send_game_control(IPC_GAME_CONTROL_NEW_GAME)){
                            game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_ACK,
                                pdTRUE, // Clear bits on exit
                                pdFALSE, // Wait for any bit
                                portMAX_DELAY);
                            if (game_state_events & EVENT_RX_IPC_GAME_CONTROL_ACK){
                                task_console_printf("GAME_STATE_DECIDE_PLAYER: Received IPC_GAME_CONTROL_ACK\r\n");
                                game_info.GAME_STATE_PLACE_SHIPS_init = 1;
                                game_info.next_state = GAME_STATE_PLACE_SHIPS;
                            } else {
                                task_console_printf("GAME_STATE_DECIDE_PLAYER: Failed to receive IPC game control ACK\r\n");
                            }
                        } else {
                            task_console_printf("GAME_STATE_DECIDE_PLAYER: Fail to send IPC game control\r\n");
                        }
                    } else if(game_state_events & EVENT_RX_IPC_GAME_CONTROL_NEW_GAME){
                        task_console_printf("I am Player 2\r\n");
                        game_info.I_am_player1 = 0;
                        /////////////////////////////////////////////////////////////////////////
                        // Draw "You are Player2" at (210, 120) and (210, 160)
                        ////////////////////////////////////////////////////////////////////////
                        state_msg = pvPortMalloc(8);  // "You are" + '\0' = 8 字节
                        strcpy(state_msg, "You are");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 120;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        state_msg = pvPortMalloc(8);  // "Player2" + '\0' = 8 字节
                        strcpy(state_msg, "Player2");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 160;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // draw red board
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        system_draw_board(xQueue_LCD_response, 2); // player_id = 2: red board
                        vTaskDelay(pdMS_TO_TICKS(100));
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // send IPC_GAME_CONTROL_ACK ipc packet
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        if(ipc_send_game_control(IPC_GAME_CONTROL_ACK)){
                            game_info.GAME_STATE_PLACE_SHIPS_init = 1;
                            game_info.next_state = GAME_STATE_PLACE_SHIPS;
                            task_console_printf("GAME_STATE_DECIDE_PLAYER: Sent IPC_GAME_CONTROL_ACK\r\n");
                        } else {
                            task_console_printf("GAME_STATE_DECIDE_PLAYER: Fail to send IPC game control ACK\r\n");
                        }
                    }
                ////////////////////////////////////////////////////////////////////////////////////////////////////
                // For each subsequent game, the first player to attach will rotate.
                ////////////////////////////////////////////////////////////////////////////////////////////////////
                } else {
                    game_info.I_am_player1 = !game_info.I_am_player1;
                    ////////////////////////////////////////////////////////////////////////////////////////////////
                    // draw board and message according to player id
                    ////////////////////////////////////////////////////////////////////////////////////////////////
                    if (game_info.I_am_player1){
                        task_console_printf("I am Player 1\r\n");
                        // draw blue board
                        system_draw_board(xQueue_LCD_response, 1);
                        // draw "You are Player1" at (210, 120) and (210, 160)
                        state_msg = pvPortMalloc(8);  // "You are" + '\0' = 8 字节
                        strcpy(state_msg, "You are");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 120;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        state_msg = pvPortMalloc(8);  // "Player1" + '\0' = 8 字节
                        strcpy(state_msg, "Player1");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 160;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                    } else {
                        task_console_printf("I am Player 2\r\n");
                        // draw red board
                        system_draw_board(xQueue_LCD_response, 2);
                        // draw "You are Player2" at (210, 120) and (210, 160)
                        state_msg = pvPortMalloc(8);  // "You are" + '\0' = 8 字节
                        strcpy(state_msg, "You are");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 120;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        state_msg = pvPortMalloc(8);  // "Player2" + '\0' = 8 字节
                        strcpy(state_msg, "Player2");
                        lcd_msg.payload.console.x_offset = 210;
                        lcd_msg.payload.console.y_offset = 160;
                        lcd_msg.payload.console.message = state_msg;
                        lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                        // Send the message to the LCD task
                        system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                        vTaskDelay(pdMS_TO_TICKS(100));
                    }
                    ////////////////////////////////////////////////////////////////////////////////////////////////
                    // start game when either SW1 pressed or receive IPC_GAME_CONTROL_NEW_GAME
                    ////////////////////////////////////////////////////////////////////////////////////////////////
                    if(game_state_events & EVENT_BUTTON_SW1_PRESSED){
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // send IPC_GAME_CONTROL_NEW_GAME ipc packet and wait to rx IPC_GAME_CONTROL_ACK
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        if(ipc_send_game_control(IPC_GAME_CONTROL_NEW_GAME)){
                            game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_ACK,
                                pdTRUE, pdFALSE, portMAX_DELAY);
                                // Wait for any bit // Clear bits on exit
                            if (game_state_events & EVENT_RX_IPC_GAME_CONTROL_ACK){
                                game_info.GAME_STATE_PLACE_SHIPS_init = 1;
                                game_info.next_state = GAME_STATE_PLACE_SHIPS;
                            } else {
                                task_console_printf("GAME_STATE_DECIDE_PLAYER: Fail to receive IPC game control ACK\r\n");
                            }
                        } else {
                            task_console_printf("GAME_STATE_DECIDE_PLAYER: Fail to send IPC game control\r\n");
                        }
                    } else if(game_state_events & EVENT_RX_IPC_GAME_CONTROL_NEW_GAME){
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        // respond with IPC_GAME_CONTROL_ACK
                        ////////////////////////////////////////////////////////////////////////////////////////////
                        if (ipc_send_game_control(IPC_GAME_CONTROL_ACK)){
                            game_info.GAME_STATE_PLACE_SHIPS_init = 1;
                            game_info.next_state = GAME_STATE_PLACE_SHIPS;
                        } else {
                            task_console_printf("GAME_STATE_DECIDE_PLAYER: Fail to send IPC game control ACK\r\n");
                        }
                    }
                }
                break;
            case GAME_STATE_PLACE_SHIPS:
                ////////////////////////////////////////////////////////////////////////////////////////////
                // Draw "Place Ships" at (210, 120) and (210, 160)
                ////////////////////////////////////////////////////////////////////////////////////////////
                state_msg = pvPortMalloc(9);  // "PlaceShi" + '\0' = 9 bytes
                strcpy(state_msg, "PlaceShi");
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 120;
                lcd_msg.payload.console.message = state_msg;
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                state_msg = pvPortMalloc(10);  // "p1: size5" + '\0' = 10 bytes
                if (game_info.num_ships_placed == 0) {
                    strcpy(state_msg, "p1: size5");
                } else if (game_info.num_ships_placed == 1) {
                    strcpy(state_msg, "p2: size4");
                } else if (game_info.num_ships_placed == 2) {
                    strcpy(state_msg, "p3: size3");
                } else if (game_info.num_ships_placed == 3) {
                    strcpy(state_msg, "p4: size3");
                } else if (game_info.num_ships_placed == 4) {
                    strcpy(state_msg, "p5: size2");
                }
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 160;
                lcd_msg.payload.console.message = state_msg;
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                //////////////////////////////////////////////////////////////////////////////////////
                // If this is the first time that we enter GAME_STATE_PLACE_SHIPS
                //////////////////////////////////////////////////////////////////////////////////////
                if (game_info.GAME_STATE_PLACE_SHIPS_init == 1) {
                    // Initialize ship placement variables
                    game_info.num_ships_placed = 0;
                    game_info.PlaceShip_cursor_row = 0;
                    game_info.PlaceShip_cursor_col = 0;
                    game_info.PlaceShip_horizontal = 1; // start with horizontal placement
                    task_console_printf("GAME_STATE_PLACE_SHIPS: Starting placing ships %s\r\n",
                        game_info.PlaceShip_horizontal ? "horizontally" : "vertically");
                    
                    // Draw initial cursor
                    system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                        BATTLESHIP_CURSOR_COLOR, bg_color_based_on_light_sensor);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    task_console_printf("GAME_STATE_PLACE_SHIPS: Successfully drew initial cursor at (%d, %d)\r\n",
                        game_info.PlaceShip_cursor_row, game_info.PlaceShip_cursor_col);
                    
                    game_info.PlaceShip_last_move_tick = xTaskGetTickCount();
                    
                    // clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW1_PRESSED | EVENT_BUTTON_SW2_PRESSED);

                    game_info.GAME_STATE_PLACE_SHIPS_init = 0;
                }
                
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // Every time when entering GAME_STATE_PLACE_SHIPS, Use IMU to determine the start point (cursor) of ship
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                int16_t accel[3] = {0};
                if (system_imu_read_data(Queue_System_Control_Responses, accel)) {
                    TickType_t now_Tick = xTaskGetTickCount();

                    if ((now_Tick - game_info.PlaceShip_last_move_tick) >= IMU_MOVE_INTERVAL) {
                        uint8_t new_row = game_info.PlaceShip_cursor_row;
                        uint8_t new_col = game_info.PlaceShip_cursor_col;
                        // move left/right according to value of X axis
                        if (accel[0] > IMU_TILT_THRESHOLD && game_info.PlaceShip_cursor_col >= 1 && game_info.PlaceShip_cursor_col <= 9) {
                            new_col = game_info.PlaceShip_cursor_col - 1;
                        } else if (accel[0] < -IMU_TILT_THRESHOLD && game_info.PlaceShip_cursor_col >= 0 && game_info.PlaceShip_cursor_col <= 8) {
                            new_col = game_info.PlaceShip_cursor_col + 1;
                        }
                        // move up/down according to value of Y axis
                        if (accel[1] > IMU_TILT_THRESHOLD && game_info.PlaceShip_cursor_row >= 0 && game_info.PlaceShip_cursor_row <= 8) {
                            new_row = game_info.PlaceShip_cursor_row + 1;
                        } else if (accel[1] < -IMU_TILT_THRESHOLD && game_info.PlaceShip_cursor_row >= 1 && game_info.PlaceShip_cursor_row <= 9) {
                            new_row = game_info.PlaceShip_cursor_row - 1;
                        }
                        // draw cursor if position changed
                        if (new_row != game_info.PlaceShip_cursor_row || new_col != game_info.PlaceShip_cursor_col) {
                            task_console_printf("GAME_STATE_PLACE_SHIPS: Move cursor to (%d, %d)\r\n", new_row, new_col);

                            // erase old cursor
                            system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                                ((game_info.I_am_player1)? LCD_COLOR_BLUE : LCD_COLOR_RED), bg_color_based_on_light_sensor);
                            vTaskDelay(pdMS_TO_TICKS(100));

                            // redraw cursor
                            game_info.PlaceShip_cursor_row = new_row;
                            game_info.PlaceShip_cursor_col = new_col;
                            system_OPP_TURN_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                                BATTLESHIP_CURSOR_COLOR, bg_color_based_on_light_sensor);
                            vTaskDelay(pdMS_TO_TICKS(100));

                            game_info.PlaceShip_last_move_tick = xTaskGetTickCount();
                        }
                    }
                }
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // Everytime when entering GAME_STATE_PLACE_SHIPS, use SW1 to rotate ship and SW2 to confirm ship placement
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_BUTTON_SW1_PRESSED | EVENT_BUTTON_SW2_PRESSED,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    pdMS_TO_TICKS(100)); // Check every 100 ms
                if (game_state_events & EVENT_BUTTON_SW1_PRESSED) {
                    game_info.PlaceShip_horizontal = !game_info.PlaceShip_horizontal;
                    task_console_printf("GAME_STATE_PLACE_SHIPS: Ship orientation changed to %s\r\n",
                        game_info.PlaceShip_horizontal ? "Horizontal" : "Vertical");

                    // clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW1_PRESSED);
                }
                if (game_state_events & EVENT_BUTTON_SW2_PRESSED) {
                    task_console_printf("GAME_STATE_PLACE_SHIPS: Confirm placing ship %d at (%d, %d) %s\r\n",
                        game_info.num_ships_placed+1,
                        game_info.PlaceShip_cursor_row,
                        game_info.PlaceShip_cursor_col,
                        game_info.PlaceShip_horizontal ? "horizontally" : "vertically");

                    // draw placed ship on board
                    battleship_payload_t PlaceShip_ship;
                    PlaceShip_ship.player_id = game_info.I_am_player1 ? 1 : 2;
                    PlaceShip_ship.row = game_info.PlaceShip_cursor_row;
                    PlaceShip_ship.col = game_info.PlaceShip_cursor_col;
                    PlaceShip_ship.border_color = game_info.I_am_player1 ? BATTLESHIP_PLAYER_1_COLOR : BATTLESHIP_PLAYER_2_COLOR;
                    PlaceShip_ship.fill_color = game_info.I_am_player1 ? BATTLESHIP_PLAYER_1_COLOR : BATTLESHIP_PLAYER_2_COLOR;
                    PlaceShip_ship.type = PlaceShip_ship_order[game_info.num_ships_placed];
                    PlaceShip_ship.horizontal = game_info.PlaceShip_horizontal;
                    if(system_PLACE_SHIP_draw_ship(xQueue_LCD_response, &PlaceShip_ship)) { 
                        // Update the number of ships placed after drawing the ship
                        game_info.num_ships_placed++;
                    
                        // update opponent_turn_board to mark placed ship positions
                        uint8_t ship_size = get_ship_size_from_type(PlaceShip_ship.type);
                        for (uint8_t i = 0; i < ship_size; i++) {
                            uint8_t r = PlaceShip_ship.row + (PlaceShip_ship.horizontal ? 0 : i);
                            uint8_t c = PlaceShip_ship.col + (PlaceShip_ship.horizontal ? i : 0);
                            game_info.opponent_turn_board[r][c] = CELL_MY_SHIP_NOT_HIT;
                        }
                    } else {
                        task_console_printf("GAME_STATE_PLACE_SHIPS: Failed to draw ship %d %s on board\r\n", 
                            game_info.num_ships_placed+1,
                            PlaceShip_ship.horizontal ? "horizontally" : "vertically");
                    }

                    // clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW2_PRESSED);
                }
                
                ////////////////////////////////////////////////////////////////////////////////////////////////
                // When all 5 ships are placed, send IPC_GAME_CONTROL_PLAYER_READY and move to next state
                ////////////////////////////////////////////////////////////////////////////////////////////////
                if (game_info.num_ships_placed >= 5) {
                    task_console_printf("GAME_STATE_PLACE_SHIPS: All ships placed.\r\n");

                    // Send IPC_GAME_CONTROL_PLAYER_READY
                    if (ipc_send_game_control(IPC_GAME_CONTROL_PLAYER_READY)){
                        game_info.next_state = GAME_STATE_WAIT_READY;
                        task_console_printf("GAME_STATE_PLACE_SHIPS: Sent IPC_GAME_CONTROL_PLAYER_READY\r\n");
                    } else {
                        task_console_printf("GAME_STATE_PLACE_SHIPS: Fail to send IPC_GAME_CONTROL_PLAYER_READY\r\n");
                    }
                } // else stay in GAME_STATE_PLACE_SHIPS
                break;
            case GAME_STATE_WAIT_READY:
                task_console_printf("GAME_STATE_WAIT_READY: Waiting for opponent ready...\r\n");
                ////////////////////////////////////////////////////////////////////////////////////////////////
                // Wait for IPC_GAME_CONTROL_PLAYER_READY ipc packet from opponent
                ////////////////////////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    portMAX_DELAY);
                if(game_state_events & EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY){
                    task_console_printf("GAME_STATE_WAIT_READY: Received IPC_GAME_CONTROL_PLAYER_READY\r\n");

                    // Send IPC_GAME_CONTROL_ACK
                    if (ipc_send_game_control(IPC_GAME_CONTROL_ACK)){
                        task_console_printf("GAME_STATE_WAIT_READY: Sent IPC_GAME_CONTROL_ACK\r\n");
                    } else {
                        task_console_printf("GAME_STATE_WAIT_READY: Fail to send IPC_GAME_CONTROL_ACK\r\n");
                    }

                    // Both players are ready, Player 1 starts first
                    if (game_info.I_am_player1) {
                        game_info.GAME_STATE_MY_TURN_init = 1;
                        game_info.next_state = GAME_STATE_MY_TURN;
                    } else {
                        game_info.GAME_STATE_OPP_TURN_init = 1;
                        game_info.next_state = GAME_STATE_OPP_TURN;
                    }
                }
                ////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // display IOEXP LEDs to indicate opponent has 5 ships placed after ready
                ////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_OUTPUT_PORT,0x1F); // turn on first 5 LEDs to indicate opponent has placed 5 ships

                break;
            case GAME_STATE_MY_TURN:
                ///////////////////////////////////////////////////////////////////////////////////////////////
                // 1. In every turn when first enter
                ///////////////////////////////////////////////////////////////////////////////////////////////
                if (game_info.GAME_STATE_MY_TURN_init == 1) {
                    task_console_printf("GAME_STATE_MY_TURN: My turn to play.\r\n");

                    // 1.1. draw my_turn_board: should display opponent color instead of my color
                    system_draw_my_turn_board(game_info.my_turn_board, game_info.I_am_player1);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    ////////////////////////////////////////////////////////////////////
                    // 1.2. draw "Your Turn" at (210, 120) and (210, 160)
                    ////////////////////////////////////////////////////////////////////
                    state_msg = pvPortMalloc(5);  // "Your" + '\0' = 5 bytes
                    strcpy(state_msg, "Your");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 120;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    state_msg = pvPortMalloc(8);  // "Turn..." + '\0' = 8 bytes
                    strcpy(state_msg, "Turn...");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 160;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    // 1.3. Initialize variables
                    game_info.GamePlay_cursor_row = 0;
                    game_info.GamePlay_cursor_col = 0;
                    
                    // 1.4. Draw initial cursor
                    system_MY_TURN_draw_new_cursor(xQueue_LCD_response, game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row,
                        BATTLESHIP_CURSOR_COLOR, bg_color_based_on_light_sensor);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    task_console_printf("GAME_STATE_MY_TURN: Successfully drew initial cursor at (%d, %d)\r\n",
                        game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);

                    // 1.5. clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW1_PRESSED | EVENT_BUTTON_SW2_PRESSED);

                    // 1.6. send IPC_GAME_CONTROL_PLAYER_ALIVE
                    if (ipc_send_game_control(IPC_GAME_CONTROL_PLAYER_ALIVE)){
                        task_console_printf("GAME_STATE_MY_TURN: Sent IPC_GAME_CONTROL_PLAYER_ALIVE\r\n");
                    } else {
                        task_console_printf("GAME_STATE_MY_TURN: Fail to send IPC_GAME_CONTROL_PLAYER_ALIVE\r\n");
                    }

                    game_info.GAME_STATE_MY_TURN_init = 0;
                }
                
                ////////////////////////////////////////////////////////////////////////////////////////////
                // 2. Use joystick to select target cell
                ////////////////////////////////////////////////////////////////////////////////////////////
                joystick_position_t joystick_pos;
                if (xQueueReceive(Queue_Joystick, &joystick_pos, pdMS_TO_TICKS(10)) == pdTRUE) {
                    uint8_t new_row = game_info.GamePlay_cursor_row;
                    uint8_t new_col = game_info.GamePlay_cursor_col;
                    // update cursor position based on joystick position
                    switch (joystick_pos) {
                        case JOYSTICK_POS_LEFT:
                            if (game_info.GamePlay_cursor_col >= 1 && game_info.GamePlay_cursor_col <= 9) {
                                new_col = game_info.GamePlay_cursor_col - 1;
                            } // if at left edge, do nothing
                            break;
                        case JOYSTICK_POS_RIGHT:
                            if (game_info.GamePlay_cursor_col >= 0 && game_info.GamePlay_cursor_col <= 8) {
                                new_col = game_info.GamePlay_cursor_col + 1;
                            } // if at right edge, do nothing
                            break;
                        case JOYSTICK_POS_UP:
                            if (game_info.GamePlay_cursor_row >= 1 && game_info.GamePlay_cursor_row <= 9) {
                                new_row = game_info.GamePlay_cursor_row - 1;
                            } // if at top edge, do nothing
                            break;
                        case JOYSTICK_POS_DOWN:
                            if (game_info.GamePlay_cursor_row >= 0 && game_info.GamePlay_cursor_row <= 8) {
                                new_row = game_info.GamePlay_cursor_row + 1;
                            } // if at bottom edge, do nothing
                            break;
                        case JOYSTICK_POS_LOWER_LEFT:
                            if (game_info.GamePlay_cursor_row <= 8 && game_info.GamePlay_cursor_col >=1) {
                                new_row = game_info.GamePlay_cursor_row + 1;
                                new_col = game_info.GamePlay_cursor_col - 1;
                            } // if at bottom or left edge, do nothing
                            break;
                        case JOYSTICK_POS_LOWER_RIGHT:
                            if (game_info.GamePlay_cursor_row <= 8 && game_info.GamePlay_cursor_col <=8) {
                                new_row = game_info.GamePlay_cursor_row + 1;
                                new_col = game_info.GamePlay_cursor_col + 1;
                            } // if at bottom or right edge, do nothing
                            break;
                        case JOYSTICK_POS_UPPER_LEFT:
                            if (game_info.GamePlay_cursor_row >=1 && game_info.GamePlay_cursor_col >=1) {
                                new_row = game_info.GamePlay_cursor_row - 1;
                                new_col = game_info.GamePlay_cursor_col - 1;
                            } // if at top or left edge, do nothing
                            break;
                        case JOYSTICK_POS_UPPER_RIGHT:
                            if (game_info.GamePlay_cursor_row >=1 && game_info.GamePlay_cursor_col <=8) {
                                new_row = game_info.GamePlay_cursor_row - 1;
                                new_col = game_info.GamePlay_cursor_col + 1;
                            } // if at top or right edge, do nothing
                            break;
                        case JOYSTICK_POS_CENTER:
                        default:
                            // do nothing
                            break;
                    }

                    // draw cursor if position changed
                    if (new_row != game_info.GamePlay_cursor_row || new_col != game_info.GamePlay_cursor_col) {
                        task_console_printf("GAME_STATE_MY_TURN: Move cursor to (%d, %d)\r\n", new_row, new_col);

                        // erase old cursor
                        system_MY_TURN_draw_new_cursor(xQueue_LCD_response, game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row,
                            (game_info.I_am_player1 ? LCD_COLOR_RED : LCD_COLOR_BLUE), bg_color_based_on_light_sensor);
                        //vTaskDelay(pdMS_TO_TICKS(100));

                        // update cursor position
                        game_info.GamePlay_cursor_row = new_row;
                        game_info.GamePlay_cursor_col = new_col;
                        // redraw cursor
                        system_MY_TURN_draw_new_cursor(xQueue_LCD_response, game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row,
                            BATTLESHIP_CURSOR_COLOR, bg_color_based_on_light_sensor);
                        //vTaskDelay(pdMS_TO_TICKS(100));
                    }
                }

                ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // 3. Use SW1 to confirm FIRE ipc packet and then send FIRE ipc packet
                ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_BUTTON_SW1_PRESSED,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    pdMS_TO_TICKS(100)); // Check every 100 ms
                if (game_state_events & EVENT_BUTTON_SW1_PRESSED) {
                    task_console_printf("GAME_STATE_MY_TURN: Confirm FIRE at (%d, %d)\r\n",
                        game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                    
                    // 3.1. clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW1_PRESSED);
                    
                    // 3.2. send FIRE ipc packet
                    if (ipc_send_fire(game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col)) {
                        task_console_printf("GAME_STATE_MY_TURN: Sent FIRE ipc packet at (%d, %d)\r\n",
                            game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                    } else {
                        task_console_printf("GAME_STATE_MY_TURN: Failed to send FIRE ipc packet at (%d, %d)\r\n",
                            game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                        break;
                    }

                    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                    // 3.3. Wait for RESULT ipc packet from opponent
                    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                    game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                        EVENT_RX_IPC_RESULT_MISS | EVENT_RX_IPC_RESULT_HIT | EVENT_RX_IPC_RESULT_SUNK,
                        pdTRUE, // Clear bits on exit
                        pdFALSE, // Wait for any bit
                        portMAX_DELAY);
                    if (game_state_events & EVENT_RX_IPC_RESULT_HIT) { // 3.3.1. If I HIT one of opponent's ship
                        // update hits
                        game_info.my_hits++;
                        task_console_printf("GAME_STATE_MY_TURN: It's a HIT! Total hits now: %d\r\n", game_info.my_hits);

                        // update my_turn_board to mark hit position
                        game_info.my_turn_board[game_info.GamePlay_cursor_row][game_info.GamePlay_cursor_col] = CELL_TARGET_HIT;

                        // update the hit cell
                        battleship_MY_TURN_draw_hit(game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row);
                        vTaskDelay(pdMS_TO_TICKS(100));

                        // update "Hits: xx" on right side
                        state_msg = pvPortMalloc(9); // "Hits: xx" + '\0' = 9 bytes
                        if (state_msg != NULL) {
                            snprintf(state_msg, 9, "Hits: %d", game_info.my_hits);
                            lcd_msg.payload.console.x_offset = 210;
                            lcd_msg.payload.console.y_offset = 0;
                            lcd_msg.payload.console.message = state_msg;
                            lcd_msg.payload.console.length = strlen(state_msg);
                            system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                            vTaskDelay(pdMS_TO_TICKS(100));
                        }

                        // continue game
                        // send PASS_TURN ipc packet
                        if (ipc_send_game_control(IPC_GAME_CONTROL_PASS_TURN)) {
                            task_console_printf("GAME_STATE_MY_TURN: Sent IPC_GAME_CONTROL_PASS_TURN. Switching to GAME_STATE_OPP_TURN.\r\n");
                            game_info.GAME_STATE_OPP_TURN_init = 1; // initialize opponent turn state
                            game_info.next_state = GAME_STATE_OPP_TURN;
                        } else {
                            task_console_printf("GAME_STATE_MY_TURN: Failed to send IPC_GAME_CONTROL_PASS_TURN ipc packet at (%d, %d)\r\n",
                                game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                        }
                    } else if (game_state_events & EVENT_RX_IPC_RESULT_MISS) { // 3.3.2. If I MISS 
                        // update misses
                        game_info.my_misses++;
                        task_console_printf("GAME_STATE_MY_TURN: It's a MISS! Total misses now: %d\r\n", game_info.my_misses);

                        // update my_turn_board to mark miss position
                        game_info.my_turn_board[game_info.GamePlay_cursor_row][game_info.GamePlay_cursor_col] = CELL_TARGET_MISS;

                        // update the miss cell
                        battleship_MY_TURN_draw_miss(game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row);
                        vTaskDelay(pdMS_TO_TICKS(100));

                        // update "Misses:yy" on right side
                        state_msg = pvPortMalloc(10);  // "Misses:yy" + '\0' = 10 bytes
                        if (state_msg != NULL) {
                            snprintf(state_msg, 10, "Misses:%d", game_info.my_misses);
                            lcd_msg.payload.console.x_offset = 210;
                            lcd_msg.payload.console.y_offset = 40;
                            lcd_msg.payload.console.message = state_msg;
                            lcd_msg.payload.console.length = strlen(state_msg);
                            system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                            vTaskDelay(pdMS_TO_TICKS(100));
                        }

                        // continue game
                        // send PASS_TURN ipc packet
                        if (ipc_send_game_control(IPC_GAME_CONTROL_PASS_TURN)) {
                            task_console_printf("GAME_STATE_MY_TURN: Sent IPC_GAME_CONTROL_PASS_TURN. Switching to GAME_STATE_OPP_TURN.\r\n");
                            game_info.GAME_STATE_OPP_TURN_init = 1; // reset for next turn
                            game_info.next_state = GAME_STATE_OPP_TURN;
                        } else {
                            task_console_printf("GAME_STATE_MY_TURN: Failed to send IPC_GAME_CONTROL_PASS_TURN ipc packet at (%d, %d)\r\n",
                                game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                        }
                    } else if (game_state_events & EVENT_RX_IPC_RESULT_SUNK) { // 3.3.3. If I SUNK one of opponent's ship
                        // update hits and sunk
                        game_info.my_hits++;
                        game_info.my_sunk++;
                        task_console_printf("GAME_STATE_MY_TURN: You SUNK a ship! Total hits and sunk now: %d, %d\r\n", 
                            game_info.my_hits, game_info.my_sunk);

                        // update my_turn_board to mark sunk position
                        game_info.my_turn_board[game_info.GamePlay_cursor_row][game_info.GamePlay_cursor_col] = CELL_TARGET_HIT;

                        // update the sunk cell
                        battleship_MY_TURN_draw_hit(game_info.GamePlay_cursor_col, game_info.GamePlay_cursor_row);
                        vTaskDelay(pdMS_TO_TICKS(100));

                        // update "Hits: xx" on right side
                        state_msg = pvPortMalloc(9); // "Hits: xx" + '\0 = 9 bytes
                        if (state_msg != NULL) {
                            snprintf(state_msg, 9, "Hits: %d", game_info.my_hits);
                            lcd_msg.payload.console.x_offset = 210;
                            lcd_msg.payload.console.y_offset = 0;
                            lcd_msg.payload.console.message = state_msg;
                            lcd_msg.payload.console.length = strlen(state_msg);
                            system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                            vTaskDelay(pdMS_TO_TICKS(100));
                        }

                        // update "Sunk: z" on right side
                        state_msg = pvPortMalloc(8); // "Sunk: z" + '\0' = 8 bytes
                        if (state_msg != NULL) {
                            snprintf(state_msg, 8, "Sunk: %d", game_info.my_sunk);
                            lcd_msg.payload.console.x_offset = 210;
                            lcd_msg.payload.console.y_offset = 80;
                            lcd_msg.payload.console.message = state_msg;
                            lcd_msg.payload.console.length = strlen(state_msg);
                            system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                            vTaskDelay(pdMS_TO_TICKS(100));
                        }
                        // Since I SUNK one of opponent's ship, change IOEXP LEDs to indicate opponent's remaining ships
                        system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_OUTPUT_PORT, 0x1f >> game_info.my_sunk);

                        // If all opponent's 5 ships are sunk, I wins/ opponent loses
                        if (game_info.my_sunk >= 5) {
                            // wait for opponent's END_GAME ipc packet
                            game_state_events_2 = xEventGroupWaitBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_END_GAME,
                                pdTRUE, pdFALSE, portMAX_DELAY); // Clear bits on exit // Wait for any bit
                            if (game_state_events_2 & EVENT_RX_IPC_GAME_CONTROL_END_GAME) {
                                task_console_printf("GAME_STATE_MY_TURN: Received END_GAME from opponent. I WIN!\r\n");

                                // clear any asserted events before moving to GAME_STATE_GAME_OVER
                                xEventGroupClearBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_END_GAME);

                                // send ACK ipc packet before moving to GAME_STATE_GAME_OVER
                                if (ipc_send_game_control(IPC_GAME_CONTROL_ACK)){
                                    task_console_printf("GAME_STATE_MY_TURN: Sent IPC_GAME_CONTROL_ACK\r\n");
                                } else {
                                    task_console_printf("GAME_STATE_MY_TURN: Fail to send IPC_GAME_CONTROL_ACK\r\n");
                                }

                                // move to GAME_STATE_GAME_OVER
                                game_info.I_win = 1;
                                game_info.next_state = GAME_STATE_GAME_OVER;
                            }
                        } else { // not all ships sunk yet, continue game
                            // send PASS_TURN ipc packet
                            if (ipc_send_game_control(IPC_GAME_CONTROL_PASS_TURN)) {
                                task_console_printf("GAME_STATE_MY_TURN: Sent IPC_GAME_CONTROL_PASS_TURN. Switching to GAME_STATE_OPP_TURN.\r\n");
                                game_info.GAME_STATE_OPP_TURN_init = 1; // set opponent turn init
                                game_info.next_state = GAME_STATE_OPP_TURN;
                            } else {
                                task_console_printf("GAME_STATE_MY_TURN: Failed to send IPC_GAME_CONTROL_PASS_TURN ipc packet at (%d, %d)\r\n",
                                    game_info.GamePlay_cursor_row, game_info.GamePlay_cursor_col);
                            }
                        }
                    }
                    // 3.3.4. clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_RX_IPC_RESULT_MISS | EVENT_RX_IPC_RESULT_HIT | EVENT_RX_IPC_RESULT_SUNK);
                    
                    // 3.5. clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_BUTTON_SW1_PRESSED);
                }
                break;
            case GAME_STATE_OPP_TURN:
                task_console_printf("GAME_STATE_OPP_TURN: Opponent's turn to play.\r\n");
                ///////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // 1. If this is the first time that we enter GAME_STATE_OPP_TURN
                ///////////////////////////////////////////////////////////////////////////////////////////////////////////////
                if (game_info.GAME_STATE_OPP_TURN_init == 1) {
                    // 1.1. draw opponent_turn_board: should display my color instead of opponent color
                    system_draw_opponent_turn_board(game_info.opponent_turn_board, game_info.I_am_player1);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    // 1.2. Draw "Opponent's Turn" at (210, 120) and (210, 160)
                    state_msg = pvPortMalloc(9);  // "Opponen" + '\0' = 8 bytes
                    strcpy(state_msg, "Opponen");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 120;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    state_msg = pvPortMalloc(9);  // "t's Turn" + '\0' = 9 bytes
                    strcpy(state_msg, "t's Turn");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 160;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
        
                    game_info.GAME_STATE_OPP_TURN_init = 0;
                }
                
                //////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // 2. Wait for opponent's FIRE ipc packet, process it and send RESULT ipc packet
                //////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_RX_IPC_FIRE,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    portMAX_DELAY);
                if (game_state_events & EVENT_RX_IPC_FIRE) {
                    task_console_printf("GAME_STATE_OPP_TURN: Received FIRE ipc packet from opponent.\r\n");

                    // 2.1. process FIRE based on own board (including drawing hit/miss)
                    battleship_box_status_t fire_result = battleship_OPP_TURN_handle_fire(g_last_fire_row_from_opponent, 
                        g_last_fire_col_from_opponent, game_info.I_am_player1 ? 1 : 2);

                    // 2.2. send RESULT ipc packet based on fire_result
                    switch (fire_result) {
                        case LCD_BOX_STATUS_HIT:
                            game_info.opponent_hits++;

                            // update opponent_turn_board to mark hit position
                            game_info.opponent_turn_board[g_last_fire_row_from_opponent][g_last_fire_col_from_opponent] = CELL_MY_SHIP_HIT;

                            if (ipc_send_result(IPC_RESULT_HIT)) {
                                task_console_printf("GAME_STATE_OPP_TURN: Sent IPC_RESULT_HIT to opponent.\r\n");
                            } else {
                                task_console_printf("GAME_STATE_OPP_TURN: Failed to send IPC_RESULT_HIT to opponent.\r\n");
                            }
                            break;
                        case LCD_BOX_STATUS_MISS:
                            game_info.opponent_misses++;

                            // update opponent_turn_board to mark miss position
                            game_info.opponent_turn_board[g_last_fire_row_from_opponent][g_last_fire_col_from_opponent] = CELL_OPPONENT_MISS;

                            if (ipc_send_result(IPC_RESULT_MISS)) {
                                task_console_printf("GAME_STATE_OPP_TURN: Sent IPC_RESULT_MISS to opponent.\r\n");
                            } else {
                                task_console_printf("GAME_STATE_OPP_TURN: Failed to send IPC_RESULT_MISS to opponent.\r\n");
                            }
                            break;
                        case LCD_BOX_STATUS_EMPTY:
                            game_info.opponent_sunk++;

                            // update opponent_turn_board to mark hit position
                            game_info.opponent_turn_board[g_last_fire_row_from_opponent][g_last_fire_col_from_opponent] = CELL_MY_SHIP_HIT;

                            if (ipc_send_result(IPC_RESULT_SUNK)) {
                                task_console_printf("GAME_STATE_OPP_TURN: Sent IPC_RESULT_SUNK to opponent.\r\n");
                            } else {
                                task_console_printf("GAME_STATE_OPP_TURN: Failed to send IPC_RESULT_SUNK to opponent.\r\n");
                            }
                            break;
                        default:
                            task_console_printf("GAME_STATE_OPP_TURN: Invalid fire_result received from battleship_handle_fire().\r\n");
                            break;
                    }
                    
                    // 2.3. check if all my own ships are sunk
                    if (game_info.opponent_sunk >= 5) {
                        task_console_printf("GAME_STATE_OPP_TURN: All my ships are sunk. I LOSE!\r\n");

                        // send END_GAME ipc packet to opponent
                        if (ipc_send_game_control(IPC_GAME_CONTROL_END_GAME)){
                            task_console_printf("GAME_STATE_OPP_TURN: Sent IPC_GAME_CONTROL_END_GAME to opponent.\r\n");
                        } else {
                            task_console_printf("GAME_STATE_OPP_TURN: Fail to send IPC_GAME_CONTROL_END_GAME to opponent.\r\n");
                        }

                        // move to GAME_STATE_GAME_OVER
                        game_info.OPP_win =  1;
                        game_info.next_state = GAME_STATE_GAME_OVER;
                    } else {
                        /*
                        // Not all ships are sunk, wait for PASS_TURN ipc packet from opponent
                        task_console_printf("GAME_STATE_OPP_TURN: Waiting for opponent's PASS_TURN...\r\n");
                        game_state_events_2 = xEventGroupWaitBits(ECE353_RTOS_Events,
                            EVENT_RX_IPC_GAME_CONTROL_PASS_TURN,
                            pdTRUE, // Clear bits on exit
                            pdFALSE, // Wait for any bit
                            portMAX_DELAY);
                        if (game_state_events_2 & EVENT_RX_IPC_GAME_CONTROL_PASS_TURN) {
                            task_console_printf("GAME_STATE_OPP_TURN: Received PASS_TURN from opponent. Switching to GAME_STATE_MY_TURN.\r\n");*/
                            game_info.GAME_STATE_MY_TURN_init = 1; // set for next my turn
                            game_info.next_state = GAME_STATE_MY_TURN;
                        //}

                        // clear any asserted events
                        //xEventGroupClearBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_PASS_TURN);
                    }

                    // 2.4. clear any asserted events
                    xEventGroupClearBits(ECE353_RTOS_Events, EVENT_RX_IPC_FIRE);
                }
                break;
            case GAME_STATE_GAME_OVER:
                task_console_printf("GAME_STATE_GAME_OVER: Game Over.\r\n");
                ////////////////////////////////////////////////////////////////////////////////////////////////
                // 1. Display WIN/LOSE message based on game_info.I_win / game_info.OPP_win at (210, 120) and (210, 160)
                ////////////////////////////////////////////////////////////////////////////////////////////////
                if (game_info.I_win && !game_info.OPP_win) {
                    // Draw "WIN" message
                    state_msg = pvPortMalloc(4);  // "YOU" + '\0' = 4 bytes
                    strcpy(state_msg, "YOU");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 120;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    // Draw "WIN" message
                    state_msg = pvPortMalloc(4);  // "WIN" + '\0' = 4 bytes
                    strcpy(state_msg, "WIN");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 160;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                } else if (!game_info.I_win && game_info.OPP_win) {
                    // Draw "WIN" message
                    state_msg = pvPortMalloc(4);  // "YOU" + '\0' = 4 bytes
                    strcpy(state_msg, "YOU");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 120;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));

                    // Draw "LOSE" message
                    state_msg = pvPortMalloc(5);  // "LOSE" + '\0' = 5 bytes
                    strcpy(state_msg, "LOSE");
                    lcd_msg.payload.console.x_offset = 210;
                    lcd_msg.payload.console.y_offset = 160;
                    lcd_msg.payload.console.message = state_msg;
                    lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                    // Send the message to the LCD task
                    system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                    vTaskDelay(pdMS_TO_TICKS(100));
                }
                
                // 2. go back to GAME_STATE_INIT after some delay
                game_info.GAME_STATE_INIT_init = 1; // set for next init
                game_info.next_state = GAME_STATE_INIT;
                break;
            default:
                game_info.GAME_STATE_INIT_init = 1; // set for next init
                game_info.next_state = GAME_STATE_INIT;
                break;
        }
        game_info.current_state = game_info.next_state;
    }
}

/**
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 */
void app_init_hw(void)
{
    console_init();
    printf("\x1b[40;95m");
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name: %s\n\r", NAME);
    printf("**************************************************\n\r");

    cy_rslt_t rslt;

    /////////////////////////////////////////////////
    // System_Init_00                              //
    /////////////////////////////////////////////////
    // Initialize LCD
    rslt = lcd_initialize();
    if (rslt != CY_RSLT_SUCCESS){
        printf("LCD initialization failed with error: %d\n", rslt);
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize Buttons
    rslt = buttons_init_gpio();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error: buttons_init_gpio failed\r\n");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize joystick
    rslt = joystick_init();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error: joystick_init failed\r\n");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the i2c interface
    I2C_Obj = i2c_init(PIN_I2C_SDA, PIN_I2C_SCL);
    if (I2C_Obj == NULL)
    {
        printf("I2C initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the spi interface
    SPI_Obj = spi_init(PIN_SPI_MOSI, PIN_SPI_MISO, PIN_SPI_SCLK);
    if (SPI_Obj == NULL)
    {
        printf("SPI initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }
    // Configure the chip select pins for the EEPROM and IMU
    cyhal_gpio_init(PIN_SPI_EEPROM_CS, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, true);
    cyhal_gpio_init(PIN_SPI_IMU_CS, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, true);
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void){
    /////////////////////////////////////////////////
    // System_Init_00                              //
    /////////////////////////////////////////////////
    if(!task_system_control_resources_init()){
        printf("System Control Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the console Task
    if(!task_console_init()){
        printf("Console initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the LCD Task
    if(!task_lcd_init()){
        printf("LCD Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the button Task
    if(!task_button_init()){
        printf("Button Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the IPC Task
    if(!task_ipc_init()){
        printf("IPC Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }
    
    // Initialize the IMU Task
    if(!task_imu_resources_init(&Semaphore_SPI, SPI_Obj, PIN_SPI_IMU_CS)){
        printf("IMU Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the Joystick Task
    if(!task_joystick_init()){
        printf("Joystick Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the IO Expander Task
    if(!task_io_expander_resources_init(&Semaphore_I2C, I2C_Obj)){
        printf("IO Expander Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }
    
    // Initialize the Light Sensor Task
    if(!task_light_sensor_resources_init(&Semaphore_I2C, I2C_Obj)){
        printf("Light Sensor Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    printf("All tasks initialized successfully!\n\r");

    /*
    if(!task_eeprom_resources_init(&Semaphore_SPI, SPI_Obj, PIN_SPI_EEPROM_CS)){
        printf("EEPROM Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }
    */

    /* Start the scheduler*/
    vTaskStartScheduler();

    /* Will never reach this loop once the scheduler starts */
    while (1)
    {
    }
}



#endif