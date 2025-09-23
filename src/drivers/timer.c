/**
 * @file timer.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2024-08-14
 * 
 * @copyright Copyright (c) 2024
 * 
 */
#include "timer.h"
#include <complex.h>

cy_rslt_t timer_init(cyhal_timer_t *timer_obj, cyhal_timer_cfg_t *timer_cfg, uint32_t ticks, void *Handler)
{
    cy_rslt_t rslt;

    // set timer_configuration values
    timer_cfg->period = ticks;
    timer_cfg->direction = CYHAL_TIMER_DIR_UP;
    timer_cfg->is_compare = false;
    timer_cfg->is_continuous = true;
    timer_cfg->value = 0;
    /* e.g.
    timer_cfg ={
        .compare_value = 0,                  // Timer compare value, not used
        .period        = 9999,               // Defines the timer period/ RELOAD value
        .direction     = CYHAL_TIMER_DIR_UP, // Timer counts up
        .is_compare    = false,              // Don't use compare mode
        .is_continuous = true,               // Run the timer indefinitely无限期地
        .value         = 0                   // Initial value of counter
    };
    */

    // Initialize the timer object. 
    // - Does not use pin output ('pin' is NC) 
    // - Does not use a pre-configured clock source ('clk' is NULL).
    rslt = cyhal_timer_init(timer_obj, NC, NULL);
    if (CY_RSLT_SUCCESS != rslt){
        return rslt; // Return if initialization failed
    }

    // Apply timer configuration such as period, count direction, run mode, etc.
    rslt = cyhal_timer_configure(timer_obj, timer_cfg);
    // cy_rslt_t cyhal_timer_configure (cyhal_timer_t *obj, const cyhal_timer_cfg_t *cfg){}
    // Updates the configuration and counter value of the timer/counter object.
    // - obj: The timer/counter object to configure.
    // - cfg: The configuration to apply to the timer/counter object.
    if (CY_RSLT_SUCCESS != rslt) {
        return rslt; // Return if configuration failed
    }   
    
    // 给定时器分配一个时钟源，并设定它的工作频率 set the timer frequency to 100MHz
    rslt = cyhal_timer_set_frequency(timer_obj, TIMER_FREQUENCY);
    // timer frequency = 每秒钟数 100000000 = 100 MHz, 一个时钟的周期 = 数1 tick的时间 = 1/100000000 = e-8 s
    // ticks = 计数器需要数多少次
    // timer 一个周期的时间 = ticks / frequency
    if (CY_RSLT_SUCCESS != rslt) {
        return rslt; // Return if setting frequency failed
    }

    // Register the interrupt handler (callback) function：告诉 HAL，在哪个定时器产生中断时要去执行哪个函数
    cyhal_timer_register_callback(timer_obj, Handler, NULL);
    // - &timer_obj: The timer object to register the callback with.
    // - Handler: ISR 回调函数，The function to call when the timer interrupt occurs.
    //            void Handler(void *callback_arg, cyhal_timer_event_t event);
    // - NULL: Optional argument to pass to the callback function. Not used here.
    //         HAL 会原样传递给你的 ISR 第一个参数 callback_arg

    // Enable the timer interrupt“打开中断开关，并设定触发条件”：指定什么时候触发中断，以及设置优先级
    cyhal_timer_enable_event(timer_obj, CYHAL_TIMER_IRQ_TERMINAL_COUNT, 3, true);
    // - CYHAL_TIMER_IRQ_TERMINAL_COUNT 表示 计数到达终点（period） 时触发中断。
    // - 3 是优先级（数值越小优先级越高）(0~7)。
    // - true 表示启用该事件。

    // Start the timer: 让定时器真正工作
    // 没有这一行，定时器只会停在初始化状态，不会运行
    rslt = cyhal_timer_start(timer_obj);
    if (CY_RSLT_SUCCESS != rslt) {
        return rslt; // Return if starting the timer failed
    }

    // 当定时器跑到终点数值时，就会自动触发中断，CPU 会跳到你写的 isr_timer 回调里执行

    // Overall, if we reach this point, everything went well
    return rslt; // Return the result of the initialization
}