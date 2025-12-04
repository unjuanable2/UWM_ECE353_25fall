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
#include "main.h"

#if defined(HW06)
#include "drivers.h"
#include "battleship.h"
#include "devices.h"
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
    uint8_t num_ships_placed; // Number of my ships placed, 0 initially, max 5
    uint8_t first_game; // 1 If this is the first game, 0 otherwise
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

    EventBits_t events;
    lcd_msg_t lcd_msg;
    lcd_cmd_status_t cmd_status;
    static game_info_t game_info;
    game_info.current_state = GAME_STATE_INIT;
    char *press_sw1_msg;
    char *hits_msg;
    char *misses_msg;

    // clear board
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
                /////////////////////////////////////////////////////
                // draw empty board (black bg + white frame)
                /////////////////////////////////////////////////////
                system_draw_board(xQueue_LCD_response, 0);
                vTaskDelay(pdMS_TO_TICKS(100));
                ///////////////////////////////////////////////////////
                // draw "Press SW1 to start"
                ///////////////////////////////////////////////////////
                // Configure lcd_msg to draw "Press SW1 to start" at (0, 200)
                press_sw1_msg = pvPortMalloc(9);  // "PressSW1" + '\0' = 9 bytes
                strcpy(press_sw1_msg, "PressSW1");
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 120;
                lcd_msg.payload.console.message = press_sw1_msg; 
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                press_sw1_msg = pvPortMalloc(10);  // "to start!" + '\0' = 10 bytes
                strcpy(press_sw1_msg, "to start!");
                lcd_msg.payload.console.x_offset = 210;
                lcd_msg.payload.console.y_offset = 160;
                lcd_msg.payload.console.message = press_sw1_msg; 
                lcd_msg.payload.console.length = strlen(lcd_msg.payload.console.message);
                // Send the message to the LCD task
                system_draw_message(xQueue_LCD_response, &lcd_msg.payload.console);
                vTaskDelay(pdMS_TO_TICKS(100));
                ////////////////////////////////////////////////////////
                // draw "hit 0"\n"miss 0"
                ////////////////////////////////////////////////////////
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
                //////////////////////////////////////////////////////////////////
                // draw "Misses: 0" at (210, 80)
                //////////////////////////////////////////////////////////////////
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
                events = xEventGroupWaitBits(ECE353_RTOS_Events,
                    EVENT_BUTTON_SW1_PRESSED | EVENT_BUTTON_SW2_PRESSED,
                    pdTRUE, // Clear bits on exit
                    pdFALSE, // Wait for any bit
                    portMAX_DELAY);
                break;
            case GAME_STATE_PLACE_SHIPS:
            case GAME_STATE_WAIT_READY:
            case GAME_STATE_MY_TURN:
            case GAME_STATE_OPP_TURN:
            case GAME_STATE_GAME_OVER:
            default:
                game_info.next_state = GAME_STATE_INIT;
                break;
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
    console_init();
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
    if(!task_system_control_resources_init()){
        printf("System Control Task initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    /////////////////////////////////////////////////
    // System_Init_00                              //
    /////////////////////////////////////////////////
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