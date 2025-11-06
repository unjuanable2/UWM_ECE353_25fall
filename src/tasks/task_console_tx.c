/**
 * @file task_console.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief This file contains the implementation of the console transmit (Tx) gatekeeper task (task_console_tx()),
 * which is responsible for dequeuing and transmitting messages via UART.
 * 具体来说：add the characters to a circular buffer that is accessed by the UART interrupt service routine (ISR).
 * 
 * Any task that needs to print a message to the console must enqueue the message into a
 * FreeRTOS queue (QueueHandle_t xQueue_Console_Tx) monitored by this gatekeeper task.
 *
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

/* Global Variables */
circular_buffer_t *circular_buffer_tx; // allocate space for the circular buffer
QueueHandle_t xQueue_Console_Tx; // allocate space for the transmit queue
TaskHandle_t TaskHandle_Console_Tx;

/**
 * @brief 
 * This function initializes the resources for the console Tx task. 
 * @return true  if initialization is successful
 * @return false if initialization fails
 * @return false 
 */
bool task_console_resources_init_tx(void){
    BaseType_t rslt;

    // Init the circular buffer
    circular_buffer_tx = circular_buffer_init(CONSOLE_MAX_MESSAGE_LENGTH);
    // circular_buffer_init(): defined in circular_buffer.c
    // CONSOLE_MAX_MESSAGE_LENGTH: defined in task_console.h
    if (circular_buffer_tx == NULL){
        return false;
    }

    // Init a FreeRTOS Queue used to maintain message order
    xQueue_Console_Tx = xQueueCreate(CONSOLE_QUEUE_LENGTH, sizeof(console_buffer_t *));
    // CONSOLE_QUEUE_LENGTH: defined in task_console.h
    // console_buffer_t: defined in task_console.h
    if (xQueue_Console_Tx == NULL){
        return false;
    }

    // Create the task
    rslt = xTaskCreate(
        task_console_tx, // Task function
        "Console_Tx", // Name of the task (for debugging)
        configMINIMAL_STACK_SIZE, // Stack depth in words
        NULL, // No parameters
        tskIDLE_PRIORITY + 1, // Task Priority (数字越大优先级越高)
        &TaskHandle_Console_Tx // Task handle
    );
    if (rslt != pdPASS){
        return false;
    }

    return true; // Resources initialized successfully
}

/**
 * @brief 
 * This task is used to transmit characters to the UART
 * @param param 
 */
void task_console_tx(void *param){
    (void)param; // Unused parameter
    console_buffer_t *tx_msg;

    while (1){
        // Wait for console_buffer_t message from the queue
        if (xQueueReceive(xQueue_Console_Tx, &tx_msg, portMAX_DELAY) == pdTRUE){
            // Successfully received a message (stored in tx_msg of type console_buffer_t) from the queue

            // Character-by-Character, copy the message into the circular buffer
            for (uint32_t i = 0; i < tx_msg->index; i++) {
                // If the Circular Buffer is full, sleep for 5mS
                while (circular_buffer_full(circular_buffer_tx)) {
                    vTaskDelay(pdMS_TO_TICKS(5));
                }
                // Add each byte into the circular buffer
                taskENTER_CRITICAL(); // Make sure adding each character is completed without interruption
                circular_buffer_add(circular_buffer_tx, tx_msg->data[i]);
                taskEXIT_CRITICAL();
                // Enable Tx Empty Interrupts
                cyhal_uart_enable_event(
                    &cy_retarget_io_uart_obj, // UART object
                    CYHAL_UART_IRQ_TX_EMPTY, // Event
                    INT_PRIORITY_CONSOLE, // Interrupt priority = 5, defined in task_console.h
                    true // Enable
                );
            }

            // Free the data that was sent from [console_buffer_t tx_msg] to the heap
            vPortFree(tx_msg->data);
            // Free the console_buffer_t structure itself
            vPortFree(tx_msg);
        }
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
 * 
 * Fixed a bug in 11/6: 
 * When:
 * having many (10+) calls to task_console_printf() in a single task
 * Reasons：
 * Each time you call task_console_printf(), it allocates space from the heap (pvPortMalloc) for the message that is going to be printed to the console.
 * If enough memory allocations take place before the console UART can transmit the data and then free the memory back to the heap, it is possible that the malloc command fails because the heap has been exhausted.  
 * The default behavior of FreeRTOS is to halt the system when a call to pvPortMalloc fails. 
 * Solution:
 * - The better approach is to configure FreeRTOS to simply return a NULL pointer and let the application decide what to do.
 *   You can change this behavior by setting configUSE_MALLOC_FAILED_HOOK to 0 in FreeRTOSConfig.h
 * - Modify how our task_console_printf() handles the situation where the heap has no space left.
 */
void task_console_printf(char *str_ptr, ...){
    // Allocate a console buffer
    console_buffer_t *console_buffer = pvPortMalloc(sizeof(console_buffer_t));
    if (console_buffer == NULL) {
        // Handle memory allocation failure
        return;
    }

    /* Allocate the message buffer
    If the allocation fails, the task will sleep for 10ms (place the calling task into a blocked state) and try again.
    */
    char *message_buffer;
    do{
        message_buffer = pvPortMalloc(CONSOLE_MAX_MESSAGE_LENGTH);
        vTaskDelay(pdMS_TO_TICKS(10));
    } while (message_buffer == NULL);
    // CONSOLE_MAX_MESSAGE_LENGTH: defined in task_console.h

    char *task_name;
    uint32_t length1 = 0;
    uint32_t length2 = 0;
    va_list args;
    
    if (message_buffer){
        va_start(args, str_ptr);
        task_name = pcTaskGetName(xTaskGetCurrentTaskHandle());
        // 获取当前任务的名字（字符串）
        // xTaskGetCurrentTaskHandle(): defined in task.h, returns the handle of the currently running task
        // pcTaskGetName()：根据句柄返回任务名
        length1 = snprintf(message_buffer, CONSOLE_MAX_MESSAGE_LENGTH, "%-16s : ", task_name);
        // 返回值 length1 是写入的字符数（不含终止符）
        if(length1 >= CONSOLE_MAX_MESSAGE_LENGTH){
            length1 = CONSOLE_MAX_MESSAGE_LENGTH - 1; // 确保不会越界
        }
        length2 = vsnprintf((message_buffer + length1), (CONSOLE_MAX_MESSAGE_LENGTH - length1), str_ptr, args);
        // 从 str_ptr 和 args 中取出格式字符串与参数，写入到缓冲区。
        // message_buffer + length：表示在刚才任务名前缀之后继续写。
        // (CONSOLE_MAX_MESSAGE_LENGTH - length)：防止越界，计算剩余可写空间。
        va_end(args);

        uint32_t total_length = length1 + length2;
        if (total_length >= CONSOLE_MAX_MESSAGE_LENGTH){
            total_length = CONSOLE_MAX_MESSAGE_LENGTH - 1; // Ensure null terminator fits
        }
        // Initialize the fields of the console buffer
        console_buffer->data = message_buffer;
        console_buffer->index = total_length; // +1 for null terminator

        // Send the message to the gatekeeper task using a FreeRTOS Queue
        if (xQueueSend(xQueue_Console_Tx, &console_buffer, portMAX_DELAY) != pdTRUE) {
            // Handle error
            vPortFree(console_buffer->data);
            vPortFree(console_buffer);
        }
    } else {
        // pvPortMalloc failed. Handle error
        CY_ASSERT(0); // Halt the processor
    }
}
#endif