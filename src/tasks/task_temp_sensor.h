/**
 * @file task_temp_sensor.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-18
 * 
 * @copyright Copyright (c) 2025
 * 
 */
 #ifndef __TASK_TEMP_SENSOR_H__
#define __TASK_TEMP_SENSOR_H__

#include "main.h"

#if defined (ECE353_FREERTOS)
#include "drivers.h"
#include "devices.h"

#define LM75_SUBORDINATE_ADDR 0x4f
// 7bit:100_1111

// Temperature Register
// pointer address: 0x0000_0000 = 0x00
// value: 
// - [15:7]: Temperature Data, 2's complement word with an LSB of 0.5°C
// - [6:0]: undefined value
#define LM75_TEMP_REG 0x00

// PRODID/Product ID Register：
// pointer address： 0x0000_0111 = 0x07
#define LM75_PRODID_ID_REG 0x07
// value: 0x1010_0001 = 0xA1
#define LM75_PRODUCT_ID 0xA1

extern QueueHandle_t Queue_Temp_Sensor_Requests;

/* Functions used to interact with the Temp Sensor */
bool system_sensors_get_temp(QueueHandle_t return_queue, float *temperature);

/* Function used to initialize resources for the Temp Sensor task */
bool task_temp_sensor_resources_init(cyhal_i2c_t *i2c_obj, SemaphoreHandle_t *i2c_semaphore);

#endif

#endif
