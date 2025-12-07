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

typedef struct{
    uint8_t I_am_player1; // 1 if I am player 1, 0 if I am player 2
    uint8_t first_game; // 1 If this is the first game, 0 otherwise
    
    ///// For ship placement /////
    uint8_t GAME_STATE_PLACE_SHIPS_init; // 1 if first time entering PLACE_SHIPS state
    uint8_t num_ships_placed; // Number of my ships placed, 0 initially, max 5
    uint8_t PlaceShip_cursor_row;
    uint8_t PlaceShip_cursor_col;
    uint8_t PlaceShip_horizontal; // 1 = horizontal, 0 = vertical
    TickType_t PlaceShip_last_move_tick; // Tick count of last IMU movement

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

// Used to receive responses from external devices
// Every member is device_response_msg_t
QueueHandle_t Queue_System_Control_Responses;

// Used to receive responses from task_lcd.c
// Every member is lcd_cmd_status_t
QueueHandle_t xQueue_LCD_response;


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

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/
void task_system_control(void *arg);

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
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
    //system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_CONFIG, 0x80); //Set P7 as input, all others as outputs
    // Write 0x1000_0000 to CONFIG register (0x03) to
    // set Pin7 as input and all others as outputs(Pin0-Pin6)

    /* Set the initial state of the LEDs*/
    //system_sensors_io_expander_write(Queue_System_Control_Responses, IOXP_ADDR_OUTPUT_PORT, 0x7f); //Turn on LED0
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
    static game_info_t game_info;
    game_info.current_state = GAME_STATE_INIT;
    game_info.first_game = 1; // First game
    

    ////////////////////////////////////////////////////////////////////////
    // clear board
    ////////////////////////////////////////////////////////////////////////
    lcd_msg.command = LCD_CMD_CLEAR_SCREEN;
    lcd_msg.response_queue = xQueue_LCD_response;
    xQueueSend(xQueue_LCD, &lcd_msg, portMAX_DELAY);
    // Wait for response
    xQueueReceive(xQueue_LCD_response, &cmd_status, pdMS_TO_TICKS(50));
    if(cmd_status != LCD_CMD_STATUS_SUCCESS){
        task_console_printf("LCD_CMD_CLEAR_SCREEN failed\n");
    }

    while(1){
        switch(game_info.current_state){
            case GAME_STATE_INIT: 
                ////////////////////////////////////////////////////////////////////////
                // draw empty board (black bg + white frame)
                ////////////////////////////////////////////////////////////////////////
                system_draw_board(xQueue_LCD_response, 0);
                vTaskDelay(pdMS_TO_TICKS(100));
                ////////////////////////////////////////////////////////////////////////
                // draw "Press SW1 to start"
                ////////////////////////////////////////////////////////////////////////
                // Draw "Press SW1 to start" at (210, 120) and (210, 160)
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
                // draw "hit 0"\n"miss 0"
                ///////////////////////////////////////////////////////////////////////
                // Configure lcd_msg to draw "Hits: 0" at (210, 40)
                hits_msg = pvPortMalloc(8);  // "Hits: 0" + '\0' = 8 字节
                strcpy(hits_msg, "Hits: 0");
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 40;
                lcd_msg.payload.console.message = hits_msg; 
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                ////////////////////////////////////////////////////////////////////////
                // draw "Misses: 0" at (210, 80)
                ////////////////////////////////////////////////////////////////////////
                // Configure lcd_msg to draw "Miss: 0" at (210, 80)
                misses_msg = pvPortMalloc(9);  // "Misses: 0" + '\0' = 9 bytes
                strcpy(misses_msg, "Misses: 0");
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 80;
                lcd_msg.payload.console.message = misses_msg;
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                //////////////////////////////////////////////////////////////////////
                // directly go to next state
                //////////////////////////////////////////////////////////////////////
                game_info.next_state = GAME_STATE_DECIDE_PLAYER;
                break;
            case GAME_STATE_DECIDE_PLAYER:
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
                state_msg = pvPortMalloc(78);  // "p1: size5" + '\0' = 8 bytes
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
                    system_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                        BATTLESHIP_CURSOR_COLOR, LCD_COLOR_BLACK);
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
                            system_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                                ((game_info.I_am_player1)? LCD_COLOR_BLUE : LCD_COLOR_RED), LCD_COLOR_BLACK);
                            vTaskDelay(pdMS_TO_TICKS(100));

                            // redraw cursor
                            game_info.PlaceShip_cursor_row = new_row;
                            game_info.PlaceShip_cursor_col = new_col;
                            system_draw_new_cursor(xQueue_LCD_response, game_info.PlaceShip_cursor_col, game_info.PlaceShip_cursor_row,
                                BATTLESHIP_CURSOR_COLOR, LCD_COLOR_BLACK);
                            vTaskDelay(pdMS_TO_TICKS(100));

                            game_info.PlaceShip_last_move_tick = xTaskGetTickCount();
                        }
                    }
                }
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                // Everytime when entering GAME_STATE_PLACE_SHIPS, use SW1 to rotate ship and SW2 to confirm ship placement
                /////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                EventBits_t game_state_events = xEventGroupWaitBits(ECE353_RTOS_Events,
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
                    if(system_draw_ship_on_board(xQueue_LCD_response, &PlaceShip_ship)) { 
                        // Update the number of ships placed after drawing the ship
                        game_info.num_ships_placed++;
                        vTaskDelay(pdMS_TO_TICKS(100));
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
                    EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY ,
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
                        game_info.next_state = GAME_STATE_MY_TURN;
                    } else {
                        game_info.next_state = GAME_STATE_OPP_TURN;
                    }
                }
                break;
            case GAME_STATE_MY_TURN:
                // - 显示 "Current Move: Yours"
                // - 用摇杆选择目标格子 (Input_Control_05)
                // - 按 SW1 发送 FIRE (ipc_send_fire(row, col))
                // - 等 RESULT (MISS/HIT/SUNK)：
                //      * 更新 game_info.hits / misses
                //      * 更新右侧 "Hits: x" / "Misses: y"
                //      * 如果对方所有船都被 SUNK -> GAME_OVER
                //      * 否则发送 PASS_TURN，跳到 OPP_TURN
                break;
            case GAME_STATE_OPP_TURN:
                // - 显示 "Current Move: Opponent"
                // - 等对方的 FIRE 包（在 task_ipc_rx 里收到后，通知到这里）
                // - 根据自己棋盘判断 MISS/HIT/SUNK，回发 RESULT
                // - 如果自己所有船都被炸光 -> GAME_OVER
                // - 否则对方 PASS_TURN 后再回到 MY_TURN
                break;
            case GAME_STATE_GAME_OVER:
                // - 显示 Winner/Loser
                // - 失败方发 IPC_GAME_CONTROL_END_GAME (Communication_Flow_05)
                // - 任意一方按 SW1 发送 NEW_GAME，重新开始一局
                break;
            default:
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

    // Initialize the button Task
    if(!task_button_init()){
        printf("Button Task initialization failed!\n\r");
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

    if(!task_light_sensor_resources_init(&Semaphore_I2C, I2C_Obj)){
        printf("Light Sensor Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    if(!task_io_expander_resources_init(&Semaphore_I2C, I2C_Obj)){
        printf("IO Expander Task initialization failed!\n\r");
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