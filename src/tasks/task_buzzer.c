/**
 * @file task_buzzer.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-13
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#ifdef ECE353_FREERTOS

#include "task_buzzer.h"

/**
 * @brief 
 * Task used to control the buzzer based on button events.
 * 
 * SW1 -- Turn buzzer on
 * SW2 -- Turn buzzer off
 *
 * @param arg 
 * Unused parameter
 */
void task_buzzer(void *arg){
    (void)arg; // Unused parameter

    while (1){
        // Wait for either button SW1 or SW2 to be pressed
        EventBits_t uXBits = xEventGroupWaitBits(
            ECE353_RTOS_Events,
            EVENT_BUTTON_SW1_PRESSED | EVENT_BUTTON_SW2_PRESSED,
            pdTRUE,    // Clear bits on exit
            pdFALSE,   // Wait for any bit
            portMAX_DELAY // Wait indefinitely
        );

        if(uXBits & EVENT_BUTTON_SW1_PRESSED){ // SW1 was pressed - Enable the buzzer
            buzzer_on();
        }

        if(uXBits & EVENT_BUTTON_SW2_PRESSED){ // SW2 was pressed - Disable the buzzer
            buzzer_off();
        }
    }
}

bool task_buzzer_init(void){
    BaseType_t result;

    // Create the buzzer task
    xTaskCreate(
        task_buzzer, // pxTaskCode: function used to implement a task
        "Buzzer Task",    // pcName: descriptive name for the task
        configMINIMAL_STACK_SIZE, // usStackDepth: stack size
        NULL,               // pvParameters: parameters passed to the task
        tskIDLE_PRIORITY+1,   // uxPriority: task priority
        NULL                // pxCreatedTask: handle to the created task
    );

    if(result != pdPASS)
    {
        return false;
    }
    return true;
}

#endif