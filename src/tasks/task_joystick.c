/**
 * @file task_joystick.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-14
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#include "main.h"

#ifdef ECE353_FREERTOS  
#include "drivers.h"
#include "task_joystick.h"
#include "joystick.h"

/* Queue used to send the position of the joystick. */
QueueHandle_t Queue_Joystick = NULL;

/* Message lookup table for joystick positions */
const char * const joystick_pos_names[] = {
    "Center",
    "Left",
    "Right",
    "Up",
    "Down",
    "Upper Left",
    "Upper Right",
    "Lower Left",
    "Lower Right"
};

/**
* @brief Task used to monitor the joystick
* @param arg 
*/
void task_joystick(void *arg){
    (void)arg; // Unused parameter

    // uint16_t x_value, y_value;
    joystick_position_t prev_position = joystick_get_pos();
    BaseType_t status;

    while(1){
        // Delay for 500ms
        vTaskDelay(pdMS_TO_TICKS(500));

        /* 
        // Read the X and Y positions of the joystick 
        x_value = joystick_read_x();
        y_value = joystick_read_y();
        // convert ADC values to a voltage
        float x_voltage = (x_value / 65535.0) * 3.30;
        float y_voltage = (y_value / 65535.0) * 3.30;
        printf("Joystick X: %.2f V, Y: %.2f V\r\n", x_voltage, y_voltage);
        */

        // detect the direction the joystick is currently in.
        joystick_position_t curr_position = joystick_get_pos();
        // printf("Joystick Position: %s\r\n", joystick_pos_names[curr_position]);
        // If the current position is not equal to the previous position, 
        if(curr_position != prev_position){
            // add the new position to the joystick queue.
            status = xQueueSend(Queue_Joystick, &curr_position, pdMS_TO_TICKS(100));
            if(status != pdTRUE){
                printf("Failed to send joystick position to queue\r\n");
            }
            // Update the previous position
            prev_position = curr_position;
        }
    }
}

bool task_joystick_init(void){
    /* Create the Queue used to send Joystick Positions*/
    Queue_Joystick = xQueueCreate(1, sizeof(joystick_position_t));
    if(Queue_Joystick == NULL){
        printf("Failed to create Queue_Joystick\r\n");
        cyhal_system_delay_ms(1000);
        return false;
    }

    /* Create the joystick task/ Register task_joystick() with FreeRTOS */
    xTaskCreate(task_joystick, 
        "Joystick Task", 
        5*configMINIMAL_STACK_SIZE, 
        NULL, 
        tskIDLE_PRIORITY + 1, 
        NULL
    );    

    return true;
}
#endif