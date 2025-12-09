/**
 * @file task_console_rx.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-21
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#ifdef ECE353_FREERTOS
#include "drivers.h"
#include "task_console.h"
#include "cyhal_uart.h"

// Added for Homework 05
#include "devices.h"
#include "task_imu.h"

// Added for Homework 06
 #include "rtos_events.h"
 #include "task_ipc.h"

/**
 * @brief
 * This file contains the implementation of the console receive (Rx) task.
 * The task is responsible for processing incoming console commands and
 * controlling the state of the LEDs accordingly.
 * 
 * Once a newline character is received, the ISR will 
 * The task uses a double buffer to process the incoming console commands.
 * The supported commands will be "RED_ON" and "RED_OFF" to control the red LED.
 * 
 * More explanation of how this works:
 * When receiving characters from the console, UART should be configured to generate an interrupt.
 * So, we're just receiving interrupts from the UART peripheral.
 * Then, UART InterruptServiceRoutine will handle receiving characters and buffering them (produced buffer) until a newline character is received.
 * Once a newline character is received (The user hit Enter key), the two buffers switch.
 * - The produced buffer turns into consume buffer
 * - The consume buffer turns into produced buffer
 */

// Global variables used for receiving data
console_buffer_t console_buffer1;
console_buffer_t console_buffer2;
console_buffer_t *produce_console_buffer; 
console_buffer_t *consume_console_buffer;
TaskHandle_t TaskHandle_Console_Rx; // allocate a task handle
QueueHandle_t Queue_Console_Rx_Responses; 

// return queues (Added for Homework 05)
QueueHandle_t Queue_IMU_Response = NULL;
QueueHandle_t Queue_EEPROM_Response = NULL;
QueueHandle_t Queue_LIGHT_SENSOR_Response = NULL;
QueueHandle_t Queue_IO_Expander_Response = NULL;

/**
 * @brief
 * This function is the bottom half task for receiving console input.
 *
 * It waits for a task notification from the ISR indicating that a new 
 * command has been received. The task then processes the command and 
 * controls the state of the LEDs accordingly.
 *
 * @param param Unused parameter
 */
void task_console_rx(void *param){
    (void)param; // Unused parameter
    while (1){
        // 接受任务通知Taking a Task Notification: place task_console_rx in the Blocked state (not consuming any CPU time) until the notification is received.
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // pdTRUE: Clear the notification value to 0 upon exit
        // portMAX_DELAY: Wait indefinitely for a notification to be received

        char *buf = consume_console_buffer->data;
        char *buf_token1 = strtok(buf, " "); // Tokenize the input string using space as the delimiter

        // Process the data pointed by console buffer pointer
        if (strcasecmp(buf_token1, "LED_RED_ON") == 0){
            leds_set_state(LED_RED, ON); // defined in leds.h/c
        } else if (strcasecmp(buf_token1, "LED_RED_OFF") == 0){
            leds_set_state(LED_RED, OFF); // defined in leds.h/c
        } 
        // (Added for Homework 05)
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        // IMU command to read accelerometer data
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        else if (strcasecmp(buf_token1, "IMU") == 0){ // strcasecmp: case-insensitive string comparison
            int16_t accel_data[3];
            if(system_imu_read_data(Queue_IMU_Response, accel_data)){
                task_console_printf("IMU Data X: %d, Y: %d, Z: %d\r\n", (int16_t)accel_data[0], (int16_t)accel_data[1], (int16_t)accel_data[2]);
            } else {
                task_console_printf("Failed to read IMU data.\r\n");
            }
        } 
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        // EEPROM command to read/write data
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        else if (strcasecmp(buf_token1, "EEPROM") == 0){ // strcasecmp: case-insensitive string comparison
            // buf_token2 is R/r or W/w
            char *buf_token2 = strtok(NULL, " \t\r\n"); 
            // buf_token3 is ADDR
            char *buf_token3 = strtok(NULL, " \t\r\n"); 
            if (buf_token2 == NULL || buf_token3 == NULL){
                task_console_printf("Invalid EEPROM command format.\r\n");
                continue;
            }
            uint16_t addr = (uint16_t)strtoul(buf_token3, NULL, 16);
            
            if (strcasecmp(buf_token2, "R") == 0) { // read command
                uint8_t eeprom_read_data;
                if (system_sensors_eeprom_read(Queue_EEPROM_Response, addr, &eeprom_read_data)) {
                    task_console_printf("EEPROM READ: Adder=0x%04X, Value=0x%02X\r\n", addr, eeprom_read_data);
                } else {
                    task_console_printf("Failed to read EEPROM data.\r\n");
                }
            } else if (strcasecmp(buf_token2, "W") == 0) { // write command
                // buf_token4 is DATA (only for write)
                char *buf_token4 = strtok(NULL, " \t\r\n");
                if (buf_token4 == NULL) {
                    task_console_printf("Invalid EEPROM write command format.\r\n");
                    continue;
                }
                uint8_t eeprom_write_data = (uint8_t)strtoul(buf_token4, NULL, 16);
                if (system_sensors_eeprom_write(Queue_EEPROM_Response, addr, eeprom_write_data)) {
                    task_console_printf("EEPROM WRITE: Addr=0x%04X, Value=0x%02X\r\n", addr, eeprom_write_data);
                } else {
                    task_console_printf("Failed to write EEPROM data.\r\n");
                }
            } else {
                task_console_printf("Invalid EEPROM command.\r\n");
            }
        } 
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        // LIGHT command to read light sensor data
        ///////////////////////////////////////////////////////////////////////////////////////////////////
        else if (strcasecmp(buf_token1, "LIGHT") == 0){ // strcasecmp: case-insensitive string comparison
            uint16_t ambient_light;
            if(system_sensors_get_light(Queue_LIGHT_SENSOR_Response, &ambient_light)){
                task_console_printf("Ambient Light: %d\r\n", ambient_light);
            } else {
                task_console_printf("Failed to read light sensor data.\r\n");
            }
        }
        //////////////////////////////////////////////////////////////////////////////////////////////////
        // I/O Expander command to read/write data
        //////////////////////////////////////////////////////////////////////////////////////////////////
        else if (strcasecmp(buf_token1, "IOEXP") == 0){
            // buf_token2 is R/r or W/w
            char *buf_token2 = strtok(NULL, " \t\r\n"); 
            // buf_token3 is ADDR
            char *buf_token3 = strtok(NULL, " \t\r\n"); 
            if (buf_token2 == NULL || buf_token3 == NULL){
                task_console_printf("Invalid IO Expander command format.\r\n");
                continue;
            }
            uint8_t addr = (uint8_t)strtoul(buf_token3, NULL, 16);
            
            if (strcasecmp(buf_token2, "R") == 0) { // read command
                uint8_t io_expander_read_data;
                if (system_sensors_io_expander_read(Queue_IO_Expander_Response, addr, &io_expander_read_data)) {
                    task_console_printf("IO Expander READ: Adder=0x%02X, Value=0x%02X\r\n", addr, io_expander_read_data);
                } else {
                    task_console_printf("Failed to read IO Expander data.\r\n");
                }
            } else if (strcasecmp(buf_token2, "W") == 0) { // write command
                // buf_token4 is DATA (only for write)
                char *buf_token4 = strtok(NULL, " \t\r\n");
                if (buf_token4 == NULL) {
                    task_console_printf("Invalid IO Expander write command format.\r\n");
                    continue;
                }
                uint8_t io_expander_write_data = (uint8_t)strtoul(buf_token4, NULL, 16);
                if (system_sensors_io_expander_write(Queue_IO_Expander_Response, addr, io_expander_write_data)) {
                    task_console_printf("IO Expander WRITE: Addr=0x%02X, Value=0x%02X\r\n", addr, io_expander_write_data);
                } else {
                    task_console_printf("Failed to write IO Expander data.\r\n");
                }
            } else {
                task_console_printf("Invalid IO Expander command.\r\n");
            }
        }

        // Added for Homework 06 (only for debugging)
        else if (strcasecmp(buf_token1, "EVENT_RX_IPC_GAME_CONTROL_ACK") == 0){
            xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_ACK);
        } else if (strcasecmp(buf_token1, "EVENT_RX_IPC_GAME_CONTROL_NEW_GAME") == 0){
            xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_NEW_GAME);
        } else if (strcasecmp(buf_token1, "EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY") == 0){
            xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY);
        } else if (strcasecmp(buf_token1, "TX_IPC_GAME_CONTROL_ACK") == 0){
            ipc_send_game_control(IPC_GAME_CONTROL_ACK);
        } else if (strcasecmp(buf_token1, "TX_IPC_GAME_CONTROL_NEW_GAME") == 0){
            ipc_send_game_control(IPC_GAME_CONTROL_NEW_GAME);
        } else if (strcasecmp(buf_token1, "TX_IPC_GAME_CONTROL_PLAYER_READY") == 0){
            ipc_send_game_control(IPC_GAME_CONTROL_PLAYER_READY);
        } else if (strcasecmp(buf_token1, "TX_IPC_RESULT_MISS") == 0){
            ipc_send_result(IPC_RESULT_MISS);
        } else if (strcasecmp(buf_token1, "TX_IPC_RESULT_HIT") == 0){
            ipc_send_result(IPC_RESULT_HIT);
        } else if (strcasecmp(buf_token1, "TX_IPC_RESULT_SUNK") == 0){
            ipc_send_result(IPC_RESULT_SUNK);
        } else if (strcasecmp(buf_token1, "fire") == 0){ // Usage: "fire ROW COL"
            // buf_token2 is ROW
            char *buf_token2 = strtok(NULL, " \t\r\n");
            // buf_token3 is COL
            char *buf_token3 = strtok(NULL, " \t\r\n");
            if (buf_token2 == NULL || buf_token3 == NULL){
                task_console_printf("Invalid FIRE command format.\r\n");
                continue;
            }
            // Parse row and column values
            uint8_t row = (uint8_t)strtoul(buf_token2, NULL, 10);
            uint8_t col = (uint8_t)strtoul(buf_token3, NULL, 10);
            // Send FIRE ipc packet
            ipc_send_fire(row, col);
        } else if (strcasecmp(buf_token1, "TX_IPC_GAME_CONTROL_END_GAME") == 0){
            ipc_send_game_control(IPC_GAME_CONTROL_END_GAME);
        }

        // Invalid command received
        else {
            task_console_printf("Invalid command: %s\n\r", consume_console_buffer->data);
        }

        // All other commands are ignored.
    }
}

/**
 * @brief
 * This function initializes the resources for the console Rx task.
 * @return true if resources were initialized successfully
 * @return false if resource initialization failed
 */
bool task_console_resources_init_rx(void){
    BaseType_t rslt;

    // Create the console Rx response queue
    Queue_Console_Rx_Responses = xQueueCreate(1, sizeof(uint16_t) * 3);
    if (Queue_Console_Rx_Responses == NULL) {
        return false;
    }

    // Initialize the pointers to produce and consume buffers
    produce_console_buffer = &console_buffer1;
    consume_console_buffer = &console_buffer2;
    // allocate an array of data from the heap for the console buffers
    // 一旦allocated, 不会重新free再allocated，所以会很快(than FrreeRTOS queue)
    console_buffer1.data = (char *)pvPortMalloc(CONSOLE_MAX_MESSAGE_LENGTH);
    console_buffer2.data = (char *)pvPortMalloc(CONSOLE_MAX_MESSAGE_LENGTH);
    if (console_buffer1.data == NULL || console_buffer2.data == NULL) {
        return false; // Resource allocation failed
    }
    // Set the initial lengths of buffers to 0
    produce_console_buffer->index = 0;
    consume_console_buffer->index = 0;

    // Create return queues
    Queue_IMU_Response = xQueueCreate(1, sizeof(device_response_msg_t));
    Queue_EEPROM_Response = xQueueCreate(1, sizeof(device_response_msg_t));
    Queue_LIGHT_SENSOR_Response = xQueueCreate(1, sizeof(device_response_msg_t));
    Queue_IO_Expander_Response = xQueueCreate(1, sizeof(device_response_msg_t));
    if (Queue_IMU_Response == NULL || Queue_EEPROM_Response == NULL || Queue_LIGHT_SENSOR_Response == NULL || Queue_IO_Expander_Response == NULL){
        return false;
    }

    // Create the console Rx task (bottom half task)
    rslt = xTaskCreate(
        task_console_rx,
        "task_console_rx",
        configMINIMAL_STACK_SIZE, // Stack depth in words
        NULL, // No parameters
        tskIDLE_PRIORITY + 1, // Task Priority (数字越大优先级越高)
        // The bottom-half task is typically assigned a higher priority than other FreeRTOS tasks 
        // to ensure that incoming data is processed promptly.
        &TaskHandle_Console_Rx // Task handle
    );

    return (rslt == pdPASS); // Resources initialized successfully
}
#endif