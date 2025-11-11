/**
 * @file task_imu.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-16
 * 
 * @copyright Copyright (c) 2025
 * 
 */

 #include "task_imu.h"

 #if defined(ECE353_FREERTOS)
#include "imu.h"
#include "task_console.h"

// Only used within this file
static SemaphoreHandle_t *SPI_Semaphore = NULL;
static cyhal_spi_t *imu_spi_obj = NULL;
static cyhal_gpio_t imu_cs_pin = NC;

/**
* @brief This function will create the IMU task for reading data from the IMU sensor.
* It assumes that you have already created a semaphore for SPI access and initialized the SPI peripheral.
*
* This function does NOT initialize the SPI peripheral OR CS Pin
* because the SPI peripheral is shared between multiple tasks (e.g. IMU, EEPROM, etc.).
* @param spi_semaphore
* @return true if successful, false otherwise
*/
bool task_imu_resources_init(void *spi_semaphore, cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin){
  SPI_Semaphore = (SemaphoreHandle_t *)spi_semaphore;
  imu_spi_obj = spi_obj;
  imu_cs_pin = cs_pin;
  
  // Create the IMU task
  BaseType_t result = xTaskCreate(
      task_imu,
      "IMU Task",
      TASK_IMU_STACK_SIZE,
      NULL,
      TASK_IMU_PRIORITY,
      NULL
  );
  if(result != pdPASS){
      printf("ERROR: Could not create IMU task.\n\r");
      return false;
  }
  return true;
}

/**
 * @brief Task function for the IMU sensor.
 * 
 * @param arg 
 * @return 
 */
void task_imu(void *arg){
  (void) arg;

  // Array to hold raw accelerometer data from IMU
  int16_t accel_data[3];

  // Initialize the IMU:
  // The only time that our SPI peripheral can actually be used is
  // when we are in a task that's executing and have taken the SPI semaphore.
  xSemaphoreTake(*SPI_Semaphore, portMAX_DELAY);
  if(!imu_init(imu_spi_obj, imu_cs_pin)){
      task_console_printf("ERROR: IMU initialization failed!\r\n");
      vTaskSuspend(NULL); // Suspend this task
      // NULL: Suspend self
  } else {
      task_console_printf("IMU initialized successfully.\r\n");
  }
  // IMU 是可配置外设：上电默认通常是待机/低功耗或非目标量程与采样率。
  // 要想得到期望的数据率、量程、滤波、轴使能/中断，就必须写配置寄存器（ODR、FS、滤波、启用陀螺/加计等）
  xSemaphoreGive(*SPI_Semaphore);
  
  while(1){
      // Add code here
      vTaskDelay(pdMS_TO_TICKS(250));

      // Take the SPI semaphore to gain access to the SPI peripheral
      xSemaphoreTake(*SPI_Semaphore, portMAX_DELAY);

      // Read from IMU
      imu_read_registers(imu_spi_obj, imu_cs_pin, IMU_REG_OUTX_L_XL, (uint8_t *)accel_data, 6);

      // Give the SPI semaphore back
      xSemaphoreGive(*SPI_Semaphore);

      // Print the accelerometer data to the console
      task_console_printf("Accelerometer X: %d, Y: %d, Z: %d\r\n", accel_data[0], accel_data[1], accel_data[2]);
  }
}

#endif /* ECE353_FREERTOS */