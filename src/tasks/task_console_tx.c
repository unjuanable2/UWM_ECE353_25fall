/**
 * @file task_console.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-15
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
 * This file contains the implementation of the console transmit (Tx) task.
 * The task is responsible for sending characters to the UART.
 * 
 * Tasks can print messages by sending the string to task_console_tx() using
 * a FreeRTOS queue.
 *
 * task_console_tx() will add the characters to a circular buffer that is
 * accessed by the UART interrupt service routine (ISR).
 */

/* ADD CODE*/

/* Global Variables */
QueueHandle_t xQueue_Console_Tx; // allocate space for the transmit queue
console_buffer_t *tx_circular_buffer; // allocate space for the circular buffer
TaskHandle_t TaskHandle_Console_Tx;

/**
 * @brief 
 * This function initializes the resources for the console Tx task. 
 * @return true  if initialization is successful
 * @return false if initialization fails
 * @return false 
 */
bool task_console_resources_init_tx(void)
{
    BaseType_t rslt;

    // Init the circular buffer
    tx_circular_buffer = circular_buffer_init(CONSOLE_MAX_MESSAGE_LENGTH);
    if (tx_circular_buffer == NULL){
        return false;
    }

    // Init the queue
    xQueue_Console_Tx = xQueueCreate(CONSOLE_QUEUE_LENGTH, sizeof(console_buffer_t));
    if (xQueue_Console_Tx == NULL){
        return false;
    }

    // Create the task
    rslt = xTaskCreate(
        task_console_tx, // Task function
        "Console_Tx", // Name of the task (for debugging)
        configMINIMAL_STACK_SIZE, // Stack depth in words
        NULL, // No parameters
        tskIDLE_PRIORITY + 1, // Priority (数字越小优先级越高)
        &TaskHandle_Console_Tx // Task handle
    );

    return true; // Resources initialized successfully
}

/**
 * @brief 
 * This task is used to transmit characters to the UART
 * @param param 
 */
void task_console_tx(void *param)
{
    (void)param; // Unused parameter
    console_buffer_t tx_msg;

    while (1){
        // Wait for console_buffer_t message from the queue
        if (xQueueReceive(xQueue_Console_Tx, &tx_msg, portMAX_DELAY) == pdTRUE){
            // Successfully received a message from the queue

            /* ADD CODE */
            /* Send the message to the circular buffer */

            // Free the data that was sent from console_buffer_t
            vPortFree(tx_msg.data);
        }

        // (A for loop) examine each character in the string

            // If the circular buffer is full, wait until there is space: vTaskDelay(5);
        
            // Add each byte into the circular buffer

            // Enable the UART Tx interrupt

        // Free the data that was sent from console_buffer_t
    }
}



/**
 * @brief
 * This function sends formatted messages to task_console_tx. It acts as a wrapper around the FreeRTOS queue
 * to send messages so other tasks can use it easily.
 *
 * Example usage: 
 * task_console_printf("Send Message");
 * task_console_printf("Formatted number: %d", 42);
 *
 * @param str_ptr Pointer to the format string.
 * @param ...     Additional arguments for formatting.
 */
void task_console_printf(char *str_ptr, ...)
{
    console_buffer_t console_buffer;
    char *message_buffer;
    char *task_name;
    uint32_t length = 0;
    va_list args;

    /* ADD CODE */
    /* Allocate the message buffer */

    if (message_buffer)
    {
        va_start(args, str_ptr);
        task_name = pcTaskGetName(xTaskGetCurrentTaskHandle());
        length = snprintf(message_buffer, CONSOLE_MAX_MESSAGE_LENGTH, "%-16s : ",
                              task_name);

        vsnprintf((message_buffer + length), (CONSOLE_MAX_MESSAGE_LENGTH - length),
                  str_ptr, args);

        va_end(args);

        /* ADD CODE */
        /* Initialize the console buffer */

        /* ADD CODE */
        /* The receiver task is responsible to free the memory from here on */

    }
    else
    {
        /* pvPortMalloc failed. Handle error */
        CY_ASSERT(0); // Halt the processor
    }
}
#endif