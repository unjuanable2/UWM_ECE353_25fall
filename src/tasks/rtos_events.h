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
#define EVENT_RX_IPC_GAME_CONTROL_NEW_GAME (1<<3)
#define EVENT_RX_IPC_GAME_CONTROL_PLAYER_READY (1<<4)
#define EVENT_RX_IPC_GAME_CONTROL_ACK (1<<5)

#endif // ECE353_FREERTOS

#endif // __RTOS_EVENTS_H__