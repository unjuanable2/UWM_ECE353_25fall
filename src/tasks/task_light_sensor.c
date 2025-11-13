/**
 * @file task_light_sensor.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-18
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "main.h"

#if defined(ECE353_FREERTOS)
#include "drivers.h"
#include "task_light_sensor.h"
#include "task_console.h"

#define TASK_LIGHT_SENSOR_STACK_SIZE (configMINIMAL_STACK_SIZE)
#define TASK_LIGHT_SENSOR_PRIORITY   (tskIDLE_PRIORITY + 1)

/******************************************************************************/
/* Function Declarations                                                      */
/******************************************************************************/

/******************************************************************************/
/* Global Variables                                                           */
/******************************************************************************/
/* I2C Object Handle */
static cyhal_i2c_t *I2C_Obj;

/* I2C Semaphore */
static SemaphoreHandle_t *I2C_Semaphore = NULL;

/* Queue used to send commands used to light sensor */
QueueHandle_t Queue_Light_Sensor_Requests; // defined in task_light_sensor.h


/******************************************************************************/
/* Static Function Definitions                                                */
/******************************************************************************/
/**
 * @brief Set ALS MODE to Active and initiate a software reset
 */
static void ltr_light_sensor_start(void){
    cy_rslt_t rslt;

    // Software Reset
    rslt = i2c_write_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_CONTR, LTR_REG_CONTR_SW_RESET);
    cyhal_system_delay_ms(100);   // Wait 100ms
    if(rslt != CY_RSLT_SUCCESS){
        task_console_printf("Light Sensor Reset Failed!\r\n");
        return;
    }
    // Start the ALS Mode to Active
    rslt = i2c_write_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_CONTR, LTR_REG_CONTR_ALS_MODE);
    cyhal_system_delay_ms(10);   // Wait 10ms
    if(rslt != CY_RSLT_SUCCESS){
        task_console_printf("Light Sensor Start Failed!\r\n");
        return;
    }
}

/**
 * @brief Get the control register value
 * 
 * @return uint8_t 
 */
static uint8_t ltr_light_get_contr(void){
    uint8_t value = 0;
    cy_rslt_t rslt;

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_CONTR, &value);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    return value;
}

/**
 * @brief Reads the status of the LTR-559ALS
 * 
 * @return uint8_t 
 */
static uint8_t ltr_light_sensor_status(void){
    uint8_t value = 0;
    cy_rslt_t rslt;

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_ALS_STATUS, &value);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    return value;
}

/**
 * @brief Returns the part ID of the LTR_329ALS-01
 * @return uint8_t
 */
static uint8_t ltr_light_sensor_part_id(void){
    uint8_t value = 0;
    cy_rslt_t rslt;

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_PART_ID, &value);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    return value;
}

/**
 * @brief Reads the manufacturer ID of the LTR-559ALS
 * 
 * @return uint8_t 
 */
static uint8_t ltr_light_sensor_manufac_id(void){
    uint8_t value = 0;
    cy_rslt_t rslt;	

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_MANUFAC_ID, &value);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    return value;
}

static uint16_t ltr_light_sensor_get_ch0(void){
    uint8_t msbyte;
    uint8_t lsbyte;
    uint16_t value = 0;
    cy_rslt_t rslt;

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_ALS_DATA_CH0_0, &lsbyte);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_ALS_DATA_CH0_1, &msbyte);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    value = ((uint16_t)msbyte << 8) | (uint16_t)lsbyte;
    return value;
}

static uint16_t ltr_light_sensor_get_ch1(void){
    uint8_t msbyte;
    uint8_t lsbyte;
    uint16_t value = 0;
    cy_rslt_t rslt;

    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_ALS_DATA_CH1_0, &lsbyte);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    rslt = i2c_read_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_ALS_DATA_CH1_1, &msbyte);
    if(rslt != CY_RSLT_SUCCESS){
        return 0;
    }
    value = ((uint16_t)msbyte << 8) | (uint16_t)lsbyte;
    return value;
}

/**
 * @brief Get the light sensor readings
 * 
 * @param ch1 
 * @param ch0 
 */
static void ltr_light_sensor_get_readings(uint16_t *ch1, uint16_t *ch0){
    uint8_t status = 0;
    
    status = ltr_light_sensor_status();
    while((status & LTR_REG_STATUS_NEW_DATA) != LTR_REG_STATUS_NEW_DATA){
        // Wait
        vTaskDelay(pdMS_TO_TICKS(500));
        status = ltr_light_sensor_status();
    }

    *ch1 = ltr_light_sensor_get_ch1();
    *ch0 = ltr_light_sensor_get_ch0();
}

/******************************************************************************/
/* Public Function Definitions                                                */
/******************************************************************************/
/**
* @brief 
* This is a helper function that is called by tasks other than the light sensor task
* when they want to read the ambient light from the sensor.
*/
bool system_sensors_get_light(QueueHandle_t return_queue, uint16_t *ambient_light){
    bool status = true;
    device_request_msg_t request_packet;
    device_response_msg_t response_packet;

    if(return_queue == NULL || ambient_light == NULL){
        return false;
    }

    /* Send the request to the light sensor task */
    request_packet.device = DEVICE_LIGHT;
    request_packet.operation = DEVICE_OP_READ;
    request_packet.response_queue = return_queue;
    xQueueSend(Queue_Light_Sensor_Requests, &request_packet, portMAX_DELAY);
   
    /* Wait for the response from the light sensor task */
    if(xQueueReceive(return_queue, &response_packet, pdMS_TO_TICKS(500)) == pdTRUE){
        //task_console_printf("Light Sensor Response Received\r\n");
        //printf("Light Sensor Response Received\r\n");
    } else {
        task_console_printf("Light Sensor Response Timed Out!\r\n");
        //printf("Light Sensor Response Timed Out!\r\n");
        return false;
    }
    if(response_packet.status == DEVICE_OPERATION_STATUS_READ_SUCCESS){
        *ambient_light = response_packet.payload.light_sensor;
        // status = true;
    } else {
        status = false;
    }
    return status;
}


/**
 * @brief
 * Task used to monitor the reception of command packets sent the light sensor
 * @param param Unused
 */
void task_light_sensor(void *param) {
    device_request_msg_t request_packet;
    device_response_msg_t response_packet;
    uint16_t ch0 = 0;
    uint16_t ch1 = 0;

	task_console_printf("Starting Light Sensor Task\r\n");
    //printf("Starting Light Sensor Task\r\n");

    // Take the semaphore to configure the light sensor
    xSemaphoreTake(*I2C_Semaphore, portMAX_DELAY);
    // Verify that the light sensor is connected by reading the manufacturer ID
	uint8_t manufac_id = ltr_light_sensor_manufac_id(); // defined in task_light_sensor.c
    if(manufac_id != 0x05){
        task_console_printf("Light Sensor Manufacturer ID Invalid: 0x%02X\r\n", manufac_id);
        //printf("Light Sensor Manufacturer ID Invalid: 0x%02X\r\n", manufac_id);
        vTaskDelay(pdMS_TO_TICKS(1000));
		// Give UART console some time to print the message
		CY_ASSERT(0);
    } else {
        task_console_printf("Light Sensor Manufacturer ID Valid: 0x%02X\r\n", manufac_id);
        //printf("Light Sensor Manufacturer ID Valid: 0x%02X\r\n", manufac_id);
    }
    // release the semaphore after accessing the bus
    xSemaphoreGive(*I2C_Semaphore);

	// grab the semaphore to access the bus
	xSemaphoreTake(*I2C_Semaphore, portMAX_DELAY);
    // Reset and start the light sensor
	ltr_light_sensor_start();
    //i2c_write_u8(I2C_Obj, LTR_SUBORDINATE_ADDR, LTR_REG_MEAS_RATE, 0x01); // Set measurement rate to 100ms
	// release the semaphore after accessing the bus
	xSemaphoreGive(*I2C_Semaphore);

	while (1) {
        // Wait for a message
        if(xQueueReceive(Queue_Light_Sensor_Requests, &request_packet, portMAX_DELAY) == pdTRUE){
            //task_console_printf("Light Sensor Request Received\r\n");
            //printf("Light Sensor Task: Request Received\r\n");
        } else {
            task_console_printf("Light Sensor Request Receive Failed!\r\n");
            //printf("Light Sensor Task: Request Receive Failed!\r\n");
            continue;
        }

        // Process the message
        // Grab the I2C semaphore
        xSemaphoreTake(*I2C_Semaphore, portMAX_DELAY);
        // Read the raw sensor values from channels CH0 and CH1
        ltr_light_sensor_get_readings(&ch1, &ch0);
        // give the semaphore back
        xSemaphoreGive(*I2C_Semaphore);

        // Send the response back to the requesting task
        response_packet.device = DEVICE_LIGHT;
		response_packet.status = DEVICE_OPERATION_STATUS_READ_SUCCESS;
		response_packet.payload.light_sensor = ch0;
		xQueueSend(request_packet.response_queue, &response_packet, portMAX_DELAY);
    }
}


/**
 * @brief
 * Initializes software resources related to the operation of the Light Sensor.  
 * This function expects that the I2C bus had already
 * been initialized prior to the start of FreeRTOS.
 */
bool task_light_sensor_resources_init(SemaphoreHandle_t *i2c_semaphore, cyhal_i2c_t *i2c_obj){
    /* Save the I2C object and semaphore */
	I2C_Obj = i2c_obj;
	I2C_Semaphore = i2c_semaphore;
	if (I2C_Semaphore == NULL || I2C_Obj == NULL){
		return false;
	}

	/* Create the Queue used to receive requests from other tasks */
	Queue_Light_Sensor_Requests = xQueueCreate(1, sizeof(device_request_msg_t));
	if (Queue_Light_Sensor_Requests == NULL){
		return false;
	}
	
	/* Create the task that will control the status LED */
	if(xTaskCreate(
		task_light_sensor,
		"Light Sensor",
		TASK_LIGHT_SENSOR_STACK_SIZE,
		i2c_semaphore,
		TASK_LIGHT_SENSOR_PRIORITY,
		NULL) != pdPASS)
	{
		return false;
	} else {
		return true;
	}	
}	
#endif