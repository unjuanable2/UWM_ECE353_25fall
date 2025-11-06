/**
 * @file task_ipc_tx.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-03
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "circular_buffer.h"
#include "main.h"

#if defined(ECE353_FREERTOS)
#include "task_ipc.h"

// Global Variables
TaskHandle_t TaskHandle_IPC_Tx = NULL;
// FreeRTOS Queue used to send packets to the IPC Tx Task
QueueHandle_t Queue_IPC_Tx; 
// Circular buffer used to store outgoing bytes
circular_buffer_t *circular_buffer_ipc_tx;


/**
 * @brief Process outgoing IPC packets.
 * @param param
 * Unused parameter
 */
void task_ipc_tx(void *param){
    ipc_packet_t packet;

    while(1){
        if(xQueueReceive(Queue_IPC_Tx, &packet, portMAX_DELAY) == pdTRUE){
            for(int i = 0; i < sizeof(ipc_packet_t); i++){
                // Wait until there is space in the circular buffer
                while(circular_buffer_full(circular_buffer_ipc_tx)){
                    vTaskDelay(pdMS_TO_TICKS(5));
                }
                // Add byte[i] into the circular buffer
                taskENTER_CRITICAL(); // Make sure adding each character is completed without interruption
                circular_buffer_add(circular_buffer_ipc_tx, ((uint8_t*)&packet)[i]);
                taskEXIT_CRITICAL();
                // Enable TX_EMPTY interrupt
                cyhal_uart_enable_event(&IPC_Uart_Obj, CYHAL_UART_IRQ_TX_EMPTY, INT_PRIORITY_IPC, true);
            }
        }
    }
}

bool task_ipc_resources_init_tx(void){
    /* Initialize the circular buffer used for transmitting data */
    circular_buffer_ipc_tx = circular_buffer_init(IPC_TX_CIRCULAR_BUFFER_SIZE);
    // circular_buffer_init(): defined in circular_buffer.c
    // IPC_TX_CIRCULAR_BUFFER_SIZE: defined in task_ipc.h
    if(circular_buffer_ipc_tx == NULL){
        return false;
    }

    /* Create the FreeRTOS Queue */
    Queue_IPC_Tx = xQueueCreate(IPC_TX_QUEUE_LENGTH, sizeof(ipc_packet_t));
    if(Queue_IPC_Tx == NULL){
        return false;
    }

    /* Start the IPC Tx Task */
    BaseType_t task_ipc_tx_status = xTaskCreate(
        task_ipc_tx, // Function that implements the task.
        "IPC Tx Task", // Text name for the task.
        IPC_STACK_SIZE, // Stack size in words, not bytes.
        NULL, // Parameter passed into the task.
        IPC_PRIORITY, // Priority at which the task is created.
        &TaskHandle_IPC_Tx // Used to pass out the created task's handle.
    );
    if(task_ipc_tx_status != pdPASS){
        return false;
    } 
    
    return true; // Resources initialized successfully
}

#endif