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

        // Process the data pointed by console buffer pointer/ Handle the received command
        if (strcmp(consume_console_buffer->data, "RED_ON") == 0){
            // If "RED_ON", turn on the red LED
            //printf("Turning on RED LED\n\r");
            leds_set_state(LED_RED, ON);
        } else if (strcmp(consume_console_buffer->data, "RED_OFF") == 0){
            // If "RED_OFF", turn off the red LED
            //printf("Turning off RED LED\n\r");
            leds_set_state(LED_RED, OFF);
        } else if (strcmp(consume_console_buffer->data, "IMU") == 0){ // Request to read IMU (Accelerometer) data
            uint16_t imu_data[3];
            if(system_imu_get_data(Queue_Console_Rx_Responses, imu_data) == false){
                // defined in task_imu.c
                task_console_printf("ERROR: Could not get IMU data.\r\n");
            } else {// Print the accelerometer data to the console
                task_console_printf("IMU Data: %d, Y: %d, Z: %d\r\n", imu_data[0], imu_data[1], imu_data[2]);
            }
        } else {
            // Invalid command received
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

    // Create the console Rx task (bottom half task)
    rslt = xTaskCreate(
        task_console_rx,
        "Console_Rx",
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