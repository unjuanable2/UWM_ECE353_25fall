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
#include <stdbool.h>

#if defined(ECE353_FREERTOS)
#include "task_ipc.h"
#include "task_console.h"

/* Globals */
TaskHandle_t TaskHandle_IPC_Rx = NULL;

/* Use a double buffering strategy for IPC packets */
static volatile ipc_packet_t IPC_Rx_Buffer0;
static volatile ipc_packet_t IPC_Rx_Buffer1;
volatile ipc_packet_t* volatile IPC_Rx_Produce_Buffer = &IPC_Rx_Buffer0;
volatile ipc_packet_t* volatile IPC_Rx_Consume_Buffer = &IPC_Rx_Buffer1;

uint8_t g_last_fire_row_from_opponent;
uint8_t g_last_fire_col_from_opponent;

/**
 * @brief This task is used to process received IPC packets.  
 * The task will block on a FreeRTOS Task Notification. 
 * When a notification is received, the task will process the IPC packet stored in the consume buffer.
 *
 * For validation purposes, the task will print out the contents of the received IPC packet to the console.
 * 
 * @param arg
 * Unused parameter
 */
void task_ipc_rx(void *param){
    while(1){
        // Wait for a FreeRTOS Task Notification
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Process the IPC Packet stored in the consume buffer
        ipc_packet_t packet = *IPC_Rx_Consume_Buffer;
        // Validate the packet
        if(!validate_packet(&packet)){
            task_console_printf("Received INVALID packet!\n\r");
            ipc_send_error(IPC_ERROR_CHECKSUM);
            continue;
        }

        // Print out a message to the console indicating what type of packet and any
        // useful information contained in the packet.
        switch(packet.cmd){
            case IPC_CMD_FIRE:
                task_console_printf("FIRE: Row=%d, Col=%d\n\r", packet.fire.row, packet.fire.col);

                // Store the last received fire coordinates globally, so that hw6.c can access them
                g_last_fire_row_from_opponent = packet.fire.row;
                g_last_fire_col_from_opponent = packet.fire.col;

                // Set event to notify hw6.c of incoming fire
                xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_FIRE);
                break;
            case IPC_CMD_RESULT:
                task_console_printf("RESULT: %s\n\r", ipc_result_to_string(packet.result));

                // Set event to notify hw6.c of incoming result
                if(packet.result == IPC_RESULT_MISS) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_RESULT_MISS);
                } else if(packet.result == IPC_RESULT_HIT) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_RESULT_HIT);
                } else if(packet.result == IPC_RESULT_SUNK) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_RESULT_SUNK);
                }
                break;
            case IPC_CMD_GAME_CONTROL:
                task_console_printf("GAME CONTROL: %s\n\r", ipc_game_control_to_string(packet.game_control));

                // Set event to notify hw6.c of incoming game control command
                if (packet.game_control == IPC_GAME_CONTROL_NEW_GAME) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_NEW_GAME);
                } else if (packet.game_control == IPC_GAME_CONTROL_PLAYER_READY) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY);
                } else if (packet.game_control == IPC_GAME_CONTROL_ACK) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_ACK);
                } else if (packet.game_control == IPC_GAME_CONTROL_END_GAME) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_END_GAME);
                } else if (packet.game_control == IPC_GAME_CONTROL_PLAYER_ALIVE) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_PLAYER_ALIVE);
                } else if (packet.game_control == IPC_GAME_CONTROL_PASS_TURN) {
                    xEventGroupSetBits(ECE353_RTOS_Events, EVENT_RX_IPC_GAME_CONTROL_PASS_TURN);
                }
                break;
            case IPC_CMD_ERROR:
                task_console_printf("ERROR: %s\n\r", ipc_error_to_string(packet.error));
                break;
            default:
                task_console_printf("Received UNKNOWN packet type: 0x%02X\n\r", packet.cmd);
                break;
        }
    }
}

bool task_ipc_resources_init_rx(void){
    // Create the IPC Rx Task
    BaseType_t task_ipc_rx_status = xTaskCreate(
        task_ipc_rx,                 // Function that implements the task.
        "IPC Rx Task",               // Text name for the task.
        IPC_STACK_SIZE,    // Stack size in words, not bytes.
        NULL,                       // Parameter passed into the task.
        IPC_PRIORITY,       // Priority at which the task is created.
        &TaskHandle_IPC_Rx          // Used to pass out the created task's handle.
    );

    if(task_ipc_rx_status != pdPASS)
    {
        return false;
    }

    return true;    
}

#endif