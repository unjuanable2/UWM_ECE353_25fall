/**
 * @file buttons.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#include "buttons.h"

// Function to initialize the buttons
cy_rslt_t buttons_init_gpio(void)
{
    cy_rslt_t rst;

    // Initialize SW1
    rst = cyhal_gpio_init(PIN_BUTTON_SW1, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW1 failed\r\n");
        return rst;
    }

    // Initialize SW2
    rst = cyhal_gpio_init(PIN_BUTTON_SW2, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW2 failed\r\n");
        return rst;
    }

    // Initialize SW3
    rst = cyhal_gpio_init(PIN_BUTTON_SW3, CYHAL_GPIO_DIR_INPUT, CYHAL_GPIO_DRIVE_PULLUP, true);
    if (rst != CY_RSLT_SUCCESS)
    {
        printf("Error: cyhal_gpio_init PIN_BUTTON_SW3 failed\r\n");
        return rst;
    }

    return CY_RSLT_SUCCESS;
}

static cyhal_timer_t button_timer; // Timer object for button debouncing
static cyhal_timer_cfg_t button_timer_cfg; // Timer configuration for button debouncing
// static global: Only func in this file can access these two variables
// not directly read/written both by ISR and main user code. So no need for volatile

// Timer interrupt handler for button debouncing
// This function can be used to handle timer events if needed
static void button_timer_handler(void *arg, cyhal_timer_event_t event){
    static uint8_t button_counts[3]={0,0,0}; // Array to hold counts for each button
    // keep track of the previous state of an IO pin inside of the timer interrupt handler without using a global variable
    // static 变量在函数的多次调用之间保持其值
    
    uint8_t sw1 = PORT_BUTTON_SW1->IN & MASK_BUTTON_PIN_SW1; // =0 pressed, =1 not pressed
    uint8_t sw2 = PORT_BUTTON_SW2->IN & MASK_BUTTON_PIN_SW2;
    uint8_t sw3 = PORT_BUTTON_SW3->IN & MASK_BUTTON_PIN_SW3;

    if(sw1 ==0){ // SW1 pressed
        button_counts[0]++;

        if(button_counts[0]==5){ // Debounce threshold
            // The ISR shall indicate a button press using the custom data type ece353_events_t
            ECE353_Events.sw1 = 1; // Set event flag for SW1 press
        }
    } else { // SW1 not pressed
        button_counts[0]=0; // Reset count if not pressed
    }

    if(sw2 ==0){ // SW2 pressed
        button_counts[1]++;

        if(button_counts[1]==5){ // Debounce threshold
            ECE353_Events.sw2 = 1; // Set event flag for SW2 press
        }
    } else { // SW2 not pressed
        button_counts[1]=0; // Reset count if not pressed
    }

    if(sw3 ==0){ // SW3 pressed
        button_counts[2]++;

        if(button_counts[2]==5){ // Debounce threshold
            ECE353_Events.sw3 = 1; // Set event flag for SW3 press
        }
    } else { // SW3 not pressed
        button_counts[2]=0; // Reset count if not pressed
    }
}

// Function to initialize the timer for button debouncing
cy_rslt_t buttons_init_timer(void){
    // Initialize the timer for button debouncing for a period of 5ms
    int ticks = 500000; // Number of ticks for 100us at 100MHz
    // timer period = ticks / frequency = 5e-3 s
    // timer frequency = 100MHz = e8 Hz

    return timer_init(&button_timer, &button_timer_cfg, ticks, button_timer_handler);
    // 用 定时器timer 中断interrupt, 每隔5ms采样一次按键。
    // 在 中断服务例程/interrupt service routine/ISR 中，ISR 可以通过维护一个计数器来跟踪按钮保持稳定状态的时间:
    // - 如果按钮正在弹跳（逻辑值在1和0之间交替）：计数器将重置为 0
    // - 如果状态连续几次相同（按钮状态保持不变并持续足够数量的样本）：更新全局标志或变量，以指示发生了有效的按钮按下/释放。

    // 如果把两个global variable放在这里:
    // 函数返回后，button_timer 和 button_timer_cfg 占用的栈内存就被释放。
    // 但是定时器硬件和 HAL 驱动仍然以为这些数据存在，下次中断还会去用这些“已经没了的内存”。
    // - 定时器不是“一次性函数调用”，而是 长期后台运行的外设
    // - HAL 驱动需要在整个生命周期中反复查 button_timer 的控制块（结构体），才能正确地启停、响应中断。
}


// Function to read the state of a specific button
// ece353_button_t button: Which button is being read using the enum you defined
// button_state_t state: defined by looking at the current logic level and the logic level detected the previous time the function was called. 
//  Write this function to optimize for speed
ece353_button_state_t buttons_get_state(ece353_button_t button)
{ 
    static bool prev_state[3] = {true, true, true}; // Assume all (active-low) buttons are not pressed at the start 
    bool current_state;
    ece353_button_state_t state;

    // Read the current state of the specified button
    switch (button){
        case BUTTON_SW1:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW1);
            break;
        case BUTTON_SW2:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW2);
            break;
        case BUTTON_SW3:
            current_state = cyhal_gpio_read(PIN_BUTTON_SW3);
            break;
        default: // Invalid button, return a default state for safety
            return BUTTON_STATE_HIGH; 
    }

    // Determine the button state based on current and previous states
    if (prev_state[button] && !current_state){
        state = BUTTON_STATE_FALLING_EDGE; // Button pressed: 1->0, prev = 1, current = 0
    } else if (!prev_state[button] && current_state){
        state = BUTTON_STATE_RISING_EDGE; // Button released: 0->1, prev = 0, current = 1
    } else if (!current_state){
        state = BUTTON_STATE_LOW; // Button is being held down: current = 0 (prev = 0)
    } else{
        state = BUTTON_STATE_HIGH; // Button is not pressed: current = 1 (prev = 1)
    }

    // Update the previous state for the next call
    prev_state[button] = current_state;

    return state;
}
