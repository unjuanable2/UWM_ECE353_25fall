/**
 * @file task_eeprom.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief
 * 
 * @version 0.1
 * @date 2025-09-17
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "eeprom.h"
#include "main.h"

#if defined(ECE353_FREERTOS)
 #include "task_console.h"
 #include "task_eeprom.h"

 #define TASK_EEPROM_STACK_SIZE (configMINIMAL_STACK_SIZE * 10)
 #define TASK_EEPROM_PRIORITY   (tskIDLE_PRIORITY + 1)

 /* Global Variables */
QueueHandle_t Queue_EEPROM_Requests;

/* Static Variables */
static SemaphoreHandle_t *SPI_Semaphore = NULL;
static cyhal_spi_t *eeprom_spi_obj = NULL;
static cyhal_gpio_t eeprom_cs_pin = NC;

/**
 * @brief 
 *  This function acts as the published interface to write data to the EEPROM.
 *  It will format the device request message and send it to the EEPROM task.
 *
 *  If the user provides a valid return queue, this function will wait for
 *  the response from the EEPROM task before returning.  If the user provides
 *  a NULL return queue, this function will return immediately after sending
 *  the request.
 * 
 * @param return_queue 
 * @param address 
 * @param data 
 * @param length 
 * @return true 
 * @return false 
 */
bool system_sensors_eeprom_write(QueueHandle_t return_queue, uint16_t address, uint8_t data){
    bool status = false;
    device_request_msg_t request_packet;
    device_response_msg_t response_packet;

    // Format the request packet
    request_packet.device = DEVICE_EEPROM;
    request_packet.operation = DEVICE_OP_WRITE;
    request_packet.address = address;
    request_packet.value = data;
    request_packet.response_queue = return_queue;

    // Send the request packet to task_eeprom via the Queue_EEPROM_Requests queue
    if (xQueueSend(Queue_EEPROM_Requests, &request_packet, portMAX_DELAY) == pdTRUE){
        status = true;

        // If the user provided a return queue, wait for the response
        if (return_queue != NULL){
            // Wait for the response from the EEPROM task
            if (xQueueReceive(return_queue, &response_packet, portMAX_DELAY) == pdTRUE){
                // Check the status of the write operation
                if (response_packet.status == DEVICE_OPERATION_STATUS_WRITE_SUCCESS){
                    status = true;
                } else {
                    status = false;
                }
            } else { // Failed to receive response
                status = false; 
            }
        } // else: No return queue provided, return immediately
    }

    return status;
}   

/**
 * @brief 
 * This function is the published interface to read data from the EEPROM.
 * It will format the device request message and send it to the EEPROM task.
 *
 * The value read from the EEPROM will be returned via the data pointer
 *
 * @param return_queue 
 * @param address 
 * @param data 
 * @return true 
 * @return false 
 */
bool system_sensors_eeprom_read(QueueHandle_t return_queue, uint16_t address, uint8_t *data){
    bool status = false;
    device_request_msg_t request_packet;
    device_response_msg_t response_packet;

    // Format the request packet
    request_packet.device = DEVICE_EEPROM;
    request_packet.operation = DEVICE_OP_READ;
    request_packet.address = address;
    request_packet.response_queue = return_queue;

    // Send the request packet to task_eeprom via the Queue_EEPROM_Requests queue
    if (xQueueSend(Queue_EEPROM_Requests, &request_packet, portMAX_DELAY) == pdTRUE){
        status = true;

        // Wait for the response from the EEPROM task
        if (xQueueReceive(return_queue, &response_packet, portMAX_DELAY) == pdTRUE){
            // Check the status of the read operation
            if (response_packet.status == DEVICE_OPERATION_STATUS_READ_SUCCESS){
                // Return the data read from the EEPROM
                *data = response_packet.payload.eeprom;
                status = true;
            } else {
                status = false;
            }
        } else { // Failed to receive response
            status = false; 
        }
    }

    return status;
}

/**
 * @brief 
 * Task 
 * This task is the gatekeeper task for the EEPROM device,
 * and will monitor the reception of command packets sent via queue to the EEPROM device.
 * 
 * Only this task can use functions defined in eeprom.c to communicate with the EEPROM.
 * 
 * Any other tasks that want to communicate with the EEPROM will send requests to the queue (Queue_EEPROM_Requests).
 * 
 * @param arg 
 */
void task_eeprom(void *arg){
    (void) arg;
    device_request_msg_t request_packet;
    device_response_msg_t response_packet;

    task_console_printf("Starting EEPROM Task\r\n");

    // SPI-EEPROM 是协议型存储器：上电后就处于“可读（Read）/可写（需先写使能）”的固定命令集工作状态，
    // 没有需要长期保持的运行时配置
    // 所以没有spi_init(defined in eeprom.c)之类的初始化操作

    while(1){
        // Wait for a request message from another task
        if (xQueueReceive(Queue_EEPROM_Requests, &request_packet, portMAX_DELAY) == pdTRUE) {
            // Check if the request is for the EEPROM device
            if(request_packet.device != DEVICE_EEPROM){
                task_console_printf("ERROR - Received request for unknown device!\r\n");
                continue; // Ignore this request
            }

            // Take the SPI semaphore before accessing the SPI peripheral
            xSemaphoreTake(*SPI_Semaphore, portMAX_DELAY);
                
            // Got a request message - process it
            if (request_packet.operation == DEVICE_OP_WRITE){
                // Write operation, defined in eeprom.c
                eeprom_write_enable(eeprom_spi_obj, eeprom_cs_pin);
                eeprom_write_byte(eeprom_spi_obj, eeprom_cs_pin,
                    request_packet.address, request_packet.value);
                eeprom_wait_for_write(eeprom_spi_obj, eeprom_cs_pin);
                eeprom_write_disable(eeprom_spi_obj, eeprom_cs_pin);
                // If the requester provided a return queue, send a response
                if(request_packet.response_queue != NULL){
                    // Format the response packet
                    response_packet.device = DEVICE_EEPROM;
                    response_packet.status = DEVICE_OPERATION_STATUS_WRITE_SUCCESS;
                    // and send the response back to the requester
                    xQueueSend(request_packet.response_queue, &response_packet, portMAX_DELAY);
                }     
            } else if (request_packet.operation == DEVICE_OP_READ){
                // Read operation, defined in eeprom.c
                response_packet.payload.eeprom = eeprom_read_byte( 
                    eeprom_spi_obj, eeprom_cs_pin, request_packet.address);
                // If the requester provided a return queue, send a response
                if(request_packet.response_queue != NULL){
                    // Format the response packet
                    response_packet.device = DEVICE_EEPROM;
                    response_packet.status = DEVICE_OPERATION_STATUS_READ_SUCCESS;
                    // and send the response back to the requester
                    xQueueSend(request_packet.response_queue, &response_packet, portMAX_DELAY);
                }
            } else { // Unknown operation
                task_console_printf("ERROR - Unknown operation requested!\r\n");
            }

            // Release the SPI semaphore
            xSemaphoreGive(*SPI_Semaphore);
        }
    }
}


/**
 * @brief 
 * Function used to initialize resources for the EEPROM task
 * @param spi_semaphore 
 * @param spi_obj 
 * @param cs_pin 
 * @return true 
 * @return false 
 */
bool task_eeprom_resources_init(SemaphoreHandle_t *spi_semaphore, cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin)
 {
    if(spi_semaphore == NULL || spi_obj == NULL || cs_pin == NC)
    {
        return false;
    }

    // Save handles for access to the SPI peripheral and semaphore
    SPI_Semaphore = spi_semaphore;
    eeprom_spi_obj = spi_obj;
    eeprom_cs_pin = cs_pin;

    /*Create the EEPROM Requests Queue */
    Queue_EEPROM_Requests = xQueueCreate(1, sizeof(device_request_msg_t ));

    /* Create the FreeRTOS task for the EEPROM */
    if (xTaskCreate(
        task_eeprom, 
        "EEPROM", 
        TASK_EEPROM_STACK_SIZE, // define in task_eeprom.h
        spi_semaphore, 
        TASK_EEPROM_PRIORITY, // define in task_eeprom.h
        NULL) != pdPASS)
    {
        return false;
    }
    return true;
 }

#endif /* ECE353_FREERTOS */    