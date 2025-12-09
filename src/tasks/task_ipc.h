/**
 * @file task_console.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-15
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#ifndef __TASK_IPC_H__
#define __TASK_IPC_H__

#include "main.h"

#if defined(ECE353_FREERTOS)
#include <sys/types.h>
#include "cyhal_uart.h"
#include <stdint.h>
#include <stdarg.h>
#include "drivers.h"
#include "portmacro.h"
#include "rtos_events.h"
#include "battleship.h"

// IPC 任务的堆栈大小、优先级
// 用于 两个 FreeRTOS task：一个 TX 发送任务，一个 RX 处理任务
#define IPC_STACK_SIZE (5*configMINIMAL_STACK_SIZE)
#define IPC_PRIORITY (tskIDLE_PRIORITY + 1)

// TX 会用一个环形缓冲区 circular buffer 装待发字节
#define IPC_TX_CIRCULAR_BUFFER_SIZE 128
// 还有一个消息队列，长度是 10，可能是“最多缓存 10 个待发的包”
#define IPC_TX_QUEUE_LENGTH 10

// 跟中断优先级有关（UART 中断可能用这个）
#define INT_PRIORITY_IPC 5 // Priority for IPC tasks and events

#define IPC_PACKET_START 0xAA

typedef enum{
    IPC_CMD_FIRE, // User fired at opponent
    IPC_CMD_RESULT, // Result reported by opponent
    IPC_CMD_GAME_CONTROL, // Game control command (e.g., new game, player ready, etc.) 
    IPC_CMD_ERROR, // Error message
} ipc_cmd_t;
// Data(开火坐标) sent when firing, 2bytes
typedef struct {
    uint8_t row;
    uint8_t col;
} ipc_fire_payload_t;
// define the type of result命中结果, 1byte
typedef enum{
    IPC_RESULT_MISS = 0xB0, 
    IPC_RESULT_HIT = 0xB1,
    IPC_RESULT_SUNK = 0xB2,
} ipc_result_t;
// define the type of game control command, 1byte
typedef enum{ 
    IPC_GAME_CONTROL_NEW_GAME       = 0xC0,
    IPC_GAME_CONTROL_PLAYER_READY   = 0xC1,
    IPC_GAME_CONTROL_PLAYER_ALIVE   = 0xC2,
    IPC_GAME_CONTROL_PASS_TURN      = 0xC3,
    IPC_GAME_CONTROL_ACK            = 0xC4, // 收到/确认
    IPC_GAME_CONTROL_END_GAME       = 0xC5,
} ipc_game_control_t;
// define the type of errors, 1byte
typedef enum{
    IPC_ERROR_CHECKSUM = 0xE0,
    IPC_ERROR_COORD_INVALID = 0xE1, // 发了非法坐标
    IPC_ERROR_COORD_OCCUPIED = 0xE2, // 已经打过这个格子了/重复射击
    IPC_ERROR_SYSTEM_FAILURE = 0xE3,
} ipc_error_t;
// packet structure (fixed length)
typedef struct{
    // 1byte, [0]
    uint8_t start_byte; // Should be IPC_PACKET_START (0xAA)
    // 1byte, [1]
    ipc_cmd_t cmd;
    // 2bytes, [2:3]
    union {
        ipc_fire_payload_t fire;
        ipc_result_t result;
        ipc_game_control_t game_control;
        ipc_error_t error;
    };
    // 1byte, [4]. The checksum is transmitted along with the data
    uint8_t checksum;
    // When the data is received, the same checksum algorithm is run on the data by the receiver
    // The calculated checksum is compared to the received checksum
    // If they match, the packet is valid. If not, the packet is invalid
} ipc_packet_t; // Total size = 5 bytes

///////////////////////////////////////////////////////////////////
// defined in task_ipc.c                                         //
///////////////////////////////////////////////////////////////////
// IPC UART Globals
extern cyhal_uart_t IPC_Uart_Obj; 
extern cyhal_uart_cfg_t IPC_Uart_Config;
//extern uint32_t IPC_Actual_Baud;

bool validate_packet(ipc_packet_t* packet);

// Package a packet, and send it via TX queue (Queue_IPC_Tx) to the IPC Tx Task
bool ipc_send_fire(uint8_t row, uint8_t col);
bool ipc_send_result(ipc_result_t result);
bool ipc_send_game_control(ipc_game_control_t control);
bool ipc_send_error(ipc_error_t error);

bool task_ipc_init(void); 

// IPC String Conversion
const char* ipc_result_to_string(ipc_result_t result);
const char* ipc_game_control_to_string(ipc_game_control_t control);
const char* ipc_error_to_string(ipc_error_t error);

///////////////////////////////////////////////////////////////////
// defined in task_ipc_tx.c                                      //
///////////////////////////////////////////////////////////////////
// Globals used for transmitting data
extern QueueHandle_t Queue_IPC_Tx;
extern TaskHandle_t TaskHandle_IPC_Tx;
extern circular_buffer_t *circular_buffer_ipc_tx;

bool task_ipc_resources_init_tx(void); 

///////////////////////////////////////////////////////////////////
// defined in task_ipc_rx.c                                      //
///////////////////////////////////////////////////////////////////
// Globals used for receiving data
extern volatile ipc_packet_t* volatile IPC_Rx_Produce_Buffer;
extern volatile ipc_packet_t* volatile IPC_Rx_Consume_Buffer;
extern TaskHandle_t TaskHandle_IPC_Rx;

bool task_ipc_resources_init_rx(void); 


#endif /* ECE353_FREERTOS */

#endif /* __TASK_IPC_H__ */