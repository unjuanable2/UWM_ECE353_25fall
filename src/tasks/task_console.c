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
#include "task_console.h"

#ifdef ECE353_FREERTOS  
/**
 * @brief 
 * This function is the event handler for the console UART.
 *
 * The ISR will receive characters from the UART and store them in a console buffer
 * until the user presses the ENTER key.  At that point, the ISR will send a task
 * notification to the console task to process the received string.
 *
 * The ISR will also echo the received character back to the console.
 *
 * @param handler_arg 
 * @param event 
 */
void console_event_handler(void *handler_arg, cyhal_uart_event_t event){
    (void)handler_arg;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    uint8_t c;

    if ((event & CYHAL_UART_IRQ_RX_NOT_EMPTY) == CYHAL_UART_IRQ_RX_NOT_EMPTY){
        // Read in the character
        cyhal_uart_getc(&cy_retarget_io_uart_obj, &c, 1);
        // &cy_retarget_io_uart_obj: Pointer to the UART object
        // &c：Pointer to a variable where the received character will be stored
        // 1：Timeout in milliseconds to wait for a character to be received。 
            // 如果在 1 ms 内没有收到字符，这个函数会返回超时（不会卡死在那等）

        // Echo the character to hardware FIFO UART：把刚刚接收到的字符 c 再原样通过 UART 发出去
        cyhal_uart_putc(&cy_retarget_io_uart_obj, c);

        // If the current character is equal to backspace or delete, remove the last character from the array
        if ( c== '\b' || c == 0x7F ) {
            if (produce_console_buffer->index > 0) {
                produce_console_buffer->index--;
            } // else do nothing if index is already at 0
        } 
        // If the current character is equal to carriage return '\n' or '\r', then we are done receiving the string
        else if ( c == '\n' || c == '\r' ) {
            // Null terminate the string
            produce_console_buffer->data[produce_console_buffer->index] = '\0';

            // Switch the produced and consume buffers
            console_buffer_t *temp = produce_console_buffer;
            produce_console_buffer = consume_console_buffer;
            consume_console_buffer = temp;

            // Reset the index for the next time
            produce_console_buffer->index = 0;

            // Send a task notification to the console task, move TaskHandle_Console_Rx from Blocked state to Ready state
            vTaskNotifyGiveFromISR(TaskHandle_Console_Rx, &xHigherPriorityTaskWoken);
            // TaskHandle_Console_Rx：the handle of the task to be woken up, returned by xTaskCreate() when the task was created
            // If the woken task (TaskHandle_Console_Rx) has a higher priority than the currently running task, FreeRTOS will set xHigherPriorityTaskWoken to pdTRUE
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
            // If xHigherPriorityTaskWoken == pdTRUE, it means that an ISR has woken up a higher priority task,
            // which will trigger a context switch and switch to that higher priority task when the ISR exits.
            // If it is pdFALSE, do nothing and continue with the current task
        }
        // Otherwise, add the character to the buffer and increment the index
        else {
            // Only add the character if there is space in the buffer
            if (produce_console_buffer->index < (CONSOLE_MAX_MESSAGE_LENGTH - 1)) {
                produce_console_buffer->data[produce_console_buffer->index] = c;
                produce_console_buffer->index++;
            } // else do nothing if the buffer is full
        }
    }

    if ((event & CYHAL_UART_IRQ_TX_EMPTY) == CYHAL_UART_IRQ_TX_EMPTY) {
        // If the circular buffer is empty, disable the UART Tx interrupt to prevent unnecessary interrupts
        if (circular_buffer_empty(circular_buffer_tx)) {
            cyhal_uart_enable_event(
                &cy_retarget_io_uart_obj, // UART object
                CYHAL_UART_IRQ_TX_EMPTY, // Event
                INT_PRIORITY_CONSOLE, // Interrupt priority = 5, defined in task_console.h
                false // Disable
            );
        } else { // If the circular buffer is not empty, transmit: send the next char/byte from the circular buffer to the UART
            char ch;
            circular_buffer_remove(circular_buffer_tx, &ch);
            cyhal_uart_putc(&cy_retarget_io_uart_obj, ch);
        }
    } else {
    }

}

/**
 * @brief
 * This function initializes the console tasks and resources.
 * @return true
 * @return false
 */
bool task_console_init(void){
    /* Register a function for the UART ISR */
    cyhal_uart_register_callback(
        &cy_retarget_io_uart_obj, // UART object
        console_event_handler, // Event handler: the function to call when an interrupt occurs
        NULL // Handler argument
    );

    /* Initialize UART Rx Resources */
    if (!task_console_resources_init_rx()){
        return false; // Initialization failed
    } else {
        // Enable UART Rx Interrupts
        cyhal_uart_enable_event(
            &cy_retarget_io_uart_obj, // UART object
            CYHAL_UART_IRQ_RX_NOT_EMPTY, // Event
            INT_PRIORITY_CONSOLE, // = 5, defined in task_console.h, 数值越小优先级越高
            true // Enable
        );
    }

    /* Initialize UART Tx Resources */
    if (!task_console_resources_init_tx()){
        return false; // Initialization failed
    } else {
    }
    
    return true; // Initialization successful
}
#endif  