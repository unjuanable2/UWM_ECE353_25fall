/**
 * @file rtos_events.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-13
 * 
 * @copyright Copyright (c) 2025
 * 
 */

 #ifndef __RTOS_EVENTS_H__
 #define __RTOS_EVENTS_H__
 #include "main.h"
 
#ifdef ECE353_FREERTOS

/*******************************************************************************
* Event Group for system events.
 ******************************************************************************/
extern EventGroupHandle_t ECE353_RTOS_Events;

/*******************************************************************************
* Macros used to define the system events
******************************************************************************/
#define EVENT_BUTTON_SW1_PRESSED (1<<0)
#define EVENT_BUTTON_SW2_PRESSED (1<<1)
#define EVENT_BUTTON_SW3_PRESSED (1<<2)

// ipc_game_control_t 相关事件
#define EVENT_RX_IPC_GAME_CONTROL_NEW_GAME (1<<3)
#define EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY (1<<4)
#define EVENT_RX_IPC_GAME_CONTROL_ACK (1<<5)
#define EVENT_RX_IPC_GAME_CONTROL_END_GAME (1<<9)
#define EVENT_RX_IPC_GAME_CONTROL_PLAYER_ALIVE (1<<11)
#define EVENT_RX_IPC_GAME_CONTROL_PASS_TURN (1<<12)

// ipc_result_t 相关事件
#define EVENT_RX_IPC_RESULT_MISS (1<<6)
#define EVENT_RX_IPC_RESULT_HIT (1<<7)
#define EVENT_RX_IPC_RESULT_SUNK (1<<8)

// ipc_fire_payload_t 相关事件
#define EVENT_RX_IPC_FIRE (1<<10)


#endif // ECE353_FREERTOS

#endif // __RTOS_EVENTS_H__