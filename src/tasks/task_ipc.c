/**
 * @file task_ipc.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-03
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "task_ipc.h"
#include "cy_result.h"
#include "cyhal_hw_types.h"
#include "cyhal_uart.h"
#include "main.h"
#include "task_console.h"

#if defined(ECE353_FREERTOS)

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
cyhal_uart_t IPC_Uart_Obj;
cyhal_uart_cfg_t IPC_Uart_Config ={
    // start bit + data bits + parity + stop bits
    .data_bits = 8,
    .stop_bits = 1,
    .parity = CYHAL_UART_PARITY_NONE,
    .rx_buffer = NULL,
    .rx_buffer_size = 0
};

uint32_t IPC_Actual_Baud;

/**
 * @brief Simple checksum calculation function. 
 * Take the XOR of all bytes except the start and checksum bytes.
 * 
 * @param packet 
 * @return __inline 
 */
static __inline uint8_t calculate_checksum(ipc_packet_t *packet){
    // packet 是一个 指向结构体 的指针。
    // packet[i] 第 i 个结构体(ipc_packet_t) 
    // ((uint8_t*)packet)[i] 第 i 个字节

    uint8_t checksum = 0;
    for(int i = 1; i < sizeof(ipc_packet_t) - 1; i++){ // i=1,2,3
        // sizeof(ipc_packet_t) = 5 bytes
        checksum ^= ((uint8_t*)packet)[i];  // XOR all bytes except start, checksum, and end 
    }
    return checksum;
}   

/**
 * @brief Validates the given IPC packet by checking the start byte and checksum
 * 
 * @param packet 
 * @return __inline 
 */
bool validate_packet(ipc_packet_t *packet){
    bool packet_valid = false;

    if(packet->start_byte == IPC_PACKET_START){
        uint8_t calculated_checksum = calculate_checksum(packet);
        if(calculated_checksum == packet->checksum){
            packet_valid = true;
        }
    }

    return packet_valid;
}

/**
 * @brief Send a "fire" command to the opponent via 
 * @param row 
 * @param col 
 * @return true 
 * @return false 
 */
bool ipc_send_fire(uint8_t row, uint8_t col){
    ipc_packet_t packet = {0}; // Initialize all fields to zero

    packet.start_byte = IPC_PACKET_START; // 0xAA, defined in task_ipc.h
    packet.cmd = IPC_CMD_FIRE;
    packet.fire.row = row;
    packet.fire.col = col;
    packet.checksum = calculate_checksum(&packet);

    // Transmit the packet via queue addressed by IPC UART tx task
    if(xQueueSend(Queue_IPC_Tx, &packet, pdMS_TO_TICKS(100)) != pdTRUE) {
        return false; // Failed to send the packet
    }
    return true;
}


/**
 * @brief Send a "result" command to the opponent
 * @param result 
 * @return true 
 * @return false 
 */
bool ipc_send_result(ipc_result_t result){
   ipc_packet_t packet = {0};

   packet.start_byte = IPC_PACKET_START;
   packet.cmd = IPC_CMD_RESULT;
   packet.result = result;
   packet.checksum = calculate_checksum(&packet);

    // Transmit the packet via queue addressed by IPC UART tx task
    if(xQueueSend(Queue_IPC_Tx, &packet, pdMS_TO_TICKS(100)) != pdTRUE) {
        return false; // Failed to send the packet
    }
    return true;
}

/**
 * @brief 
 * This function is used to send a "game control" command to the opponent
 * @param control 
 * @return true 
 * @return false 
 */
bool ipc_send_game_control(ipc_game_control_t control){
    ipc_packet_t packet = {0};

    packet.start_byte = IPC_PACKET_START;
    packet.cmd = IPC_CMD_GAME_CONTROL;
    packet.game_control = control;
    packet.checksum = calculate_checksum(&packet);

    // Transmit the packet via queue addressed by IPC UART tx task
    if(xQueueSend(Queue_IPC_Tx, &packet, pdMS_TO_TICKS(100)) != pdTRUE) {
        return false; // Failed to send the packet
    }
    return true;
}

/**
 * @brief 
 * This function is used to send an "error" command to the opponent
 * @param error 
 * @return true 
 * @return false 
 */
bool ipc_send_error(ipc_error_t error){
    ipc_packet_t packet = {0};

    packet.start_byte = IPC_PACKET_START;
    packet.cmd = IPC_CMD_ERROR;
    packet.error = error;
    packet.checksum = calculate_checksum(&packet);

    // Transmit the packet via queue addressed by IPC UART tx task
    if(xQueueSend(Queue_IPC_Tx, &packet, pdMS_TO_TICKS(100)) != pdTRUE) {
        return false; // Failed to send the packet
    }
    return true;
}

/**
 * @brief
 * Interrupt handler for the IPC UART. This function handles both RX and TX interrupts.
 * 
 * Why need rx interrupt?
 * 
 *
 * @param handler_arg Pointer to handler arguments (not used).
 * @param event The UART event that triggered the interrupt.
 */
void ipc_event_handler(void *handler_arg, cyhal_uart_event_t event){
    (void)handler_arg;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    static uint8_t raw_data[sizeof(ipc_packet_t)] = {0};
    static uint8_t raw_data_index = 0;
    static bool start_receiving_packet = false;

    if ((event & CYHAL_UART_IRQ_RX_NOT_EMPTY) == CYHAL_UART_IRQ_RX_NOT_EMPTY){
        uint8_t received_char;
        if(cyhal_uart_getc(&IPC_Uart_Obj, &received_char, 1) != CY_RSLT_SUCCESS){
            return; // Failed to read character
        }
        
        // Look for the start byte
        if(!start_receiving_packet){
            if(received_char == IPC_PACKET_START){
                start_receiving_packet = true;
                raw_data_index = 0; // Reset index for new packet
            } else { // Ignore bytes until we find the start byte
                return;
            }
        }
        
        // Store the received character into the raw_data buffer
        raw_data[raw_data_index] = received_char;
        raw_data_index++;

        // Check if we have received a full packet
        if(raw_data_index >= sizeof(ipc_packet_t)){
            // Copy the raw data into the produce buffer
            memcpy((void *)IPC_Rx_Produce_Buffer, raw_data, sizeof(ipc_packet_t));

            // Swap the produce and consume buffers
            volatile ipc_packet_t* volatile tmp = IPC_Rx_Consume_Buffer;
            IPC_Rx_Consume_Buffer = IPC_Rx_Produce_Buffer;
            IPC_Rx_Produce_Buffer = tmp;

            // Notify the IPC Rx Task that a new packet is available
            vTaskNotifyGiveFromISR(TaskHandle_IPC_Rx, &xHigherPriorityTaskWoken);
            
            // Reset for the next packet
            raw_data_index = 0;
            start_receiving_packet = false;

            // Perform a context switch if needed
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
        
    }

    if ((event & CYHAL_UART_IRQ_TX_EMPTY) == CYHAL_UART_IRQ_TX_EMPTY){
        if(circular_buffer_empty(circular_buffer_ipc_tx)){
            // Disable TX_EMPTY interrupt to prevent unnecessary interrupts
            cyhal_uart_enable_event(
                &IPC_Uart_Obj,
                CYHAL_UART_IRQ_TX_EMPTY,
                INT_PRIORITY_IPC,
                false
            );
        } else { // If the circular buffer is not empty, transmit: 
                 // send the next char/byte from the circular buffer to the UART
            char ch;
            circular_buffer_remove(circular_buffer_ipc_tx, &ch);
            cyhal_uart_putc(&IPC_Uart_Obj, ch);
        }
    }
}

bool task_ipc_init(void){
    cy_rslt_t rslt;

    // Configure IPC UART for 115200, 8N1, no flow control
   rslt = cyhal_uart_init(
        &IPC_Uart_Obj, 
        // 把那两个具体的芯片引脚 (PIN_IPC_TX / PIN_IPC_RX) 复用成 UART 功能
        PIN_UART_EXT_TX, // defined in ece353-pins.h
        PIN_UART_EXT_RX, // defined in ece353-pins.h
        NC, // RTS
        NC, // CTS
        NULL, // clock source, NULL means use default
        &IPC_Uart_Config
    );
    if (rslt != CY_RSLT_SUCCESS){
        printf("IPC UART initialization failed!\n\r");
        return false; // Initialization failed
    }
    // Set baud rate to 115200
    rslt = cyhal_uart_set_baud(&IPC_Uart_Obj, 115200, &IPC_Actual_Baud);
    if (rslt != CY_RSLT_SUCCESS){
        printf("IPC UART set baud rate failed!\n\r");
        return false; // Initialization failed
    }
    // Clear any existing data in the UART buffers
    cyhal_uart_clear(&IPC_Uart_Obj);

    // Register the UART handler 把你中断/事件回调函数 ipc_event_handler 绑到这个 UART 对象上
    cyhal_uart_register_callback(
        &IPC_Uart_Obj, 
        ipc_event_handler, 
        NULL
    );

    // Initialize IPC Rx resources
    if(task_ipc_resources_init_rx() == false){ // defined in task_ipc_rx.c
        printf("IPC Rx resources initialization failed!\n\r");
        return false; // Initialization failed
    } else {
        // Enable Rx Interrupts
        cyhal_uart_enable_event(
            &IPC_Uart_Obj,
            CYHAL_UART_IRQ_RX_NOT_EMPTY,
            INT_PRIORITY_IPC,
            true
        );
    }

    // Initialize IPC Tx resources
    if(task_ipc_resources_init_tx() == false){ // defined in task_ipc_tx.c
        printf("IPC Tx resources initialization failed!\n\r");
        return false; // Initialization failed
    }

    return true; // Initialization successful
}

const char* ipc_result_to_string(ipc_result_t result){
    switch(result){
        case IPC_RESULT_MISS: return "IPC_RESULT_MISS";
        case IPC_RESULT_HIT:  return "IPC_RESULT_HIT";
        case IPC_RESULT_SUNK: return "IPC_RESULT_SUNK";
        default:              return "UNKNOWN_RESULT";
    }
}

/*****************************************************************************
 * IPC String Conversion
 *****************************************************************************/
const char* ipc_game_control_to_string(ipc_game_control_t control){
    switch(control){
        case IPC_GAME_CONTROL_NEW_GAME:      return "IPC_GAME_CONTROL_NEW_GAME";
        case IPC_GAME_CONTROL_PLAYER_READY:  return "IPC_GAME_CONTROL_PLAYER_READY";
        case IPC_GAME_CONTROL_PLAYER_ALIVE:  return "IPC_GAME_CONTROL_PLAYER_ALIVE";
        case IPC_GAME_CONTROL_PASS_TURN:     return "IPC_GAME_CONTROL_PASS_TURN";
        case IPC_GAME_CONTROL_ACK:           return "IPC_GAME_CONTROL_ACK";
        case IPC_GAME_CONTROL_END_GAME:      return "IPC_GAME_CONTROL_END_GAME";
        default:                             return "UNKNOWN_GAME_CONTROL";
    }
}

const char* ipc_error_to_string(ipc_error_t error){
    switch(error){
        case IPC_ERROR_CHECKSUM:          return "IPC_ERROR_CHECKSUM";
        case IPC_ERROR_COORD_INVALID:     return "IPC_ERROR_COORD_INVALID";
        case IPC_ERROR_COORD_OCCUPIED:    return "IPC_ERROR_COORD_OCCUPIED";
        case IPC_ERROR_SYSTEM_FAILURE:    return "IPC_ERROR_SYSTEM_FAILURE";
        default:                          return "UNKNOWN_ERROR";
    }
}

#endif  