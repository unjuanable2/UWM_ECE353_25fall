/**
 * @file ece353-events.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-08
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#ifndef __ECE353_EVENTS_H__  
 #define  __ECE353_EVENTS_H__

// 用一个很小的结构体来存放多个事件标志位
 typedef struct ece353_events_t
{
    unsigned int sw1 : 1;               /* Falling edge of SW1 detected */
                                        // 只分配了 1 位来存放布尔状态
    unsigned int sw2 : 1;               /* Falling edge of SW2 detected */
    unsigned int sw3 : 1;               /* Falling edge of SW3 detected */
    unsigned int tmr_msec_0100 : 1;     /* Timer 100mS has occurred */
} ece353_events_t;

extern volatile ece353_events_t ECE353_Events;

 #endif