/**
 * @file ex03.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-06-30
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "buzzer.h"
#include "main.h"
#include "drivers.h"
#include "task_console.h"
#include "task_imu.h"

#if defined(EX12)

char APP_DESCRIPTION[] = "ECE353: Example 12 - FreeRTOS IMU";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
SemaphoreHandle_t Spi_Semaphore = NULL;
cyhal_spi_t *SPI_Obj;

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/

/**
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 */
void app_init_hw(void)
{
    cy_rslt_t rslt;

    console_init();
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    // Initialize the SPI interface
    SPI_Obj = spi_init(PIN_SPI_MOSI, PIN_SPI_MISO, PIN_SPI_SCLK); // define in ece353-pins.h
    if (SPI_Obj == NULL){
        printf("ERROR: SPI Initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Initialize the IMU Chip Select Pin
    rslt = cyhal_gpio_init(PIN_SPI_IMU_CS, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, true);
    // set PIN_SPI_IMU_CS high to deselect the IMU initially
    if (rslt != CY_RSLT_SUCCESS){
        printf("ERROR: IMU CS Pin Initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Why use printf instead of task_console_printf?
    // Because the FreeRTOS scheduler has not started yet, 
    // and task_console_printf relies on the FreeRTOS features (e.g. mutexes).
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void){
    if(!task_console_init()){
        printf("Console initialization failed!\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Why use printf instead of task_console_printf?
    // Because the FreeRTOS scheduler has not started yet.

    // Create the SPI semaphore
    Spi_Semaphore = xSemaphoreCreateBinary();
    if(Spi_Semaphore == NULL){
        printf("ERROR: Could not create SPI semaphore.\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    // Give the semaphore for the first time
    xSemaphoreGive(Spi_Semaphore);

    // Initialize IMU Task resources, including creating the IMU task
    if(!task_imu_resources_init((void *)&Spi_Semaphore, SPI_Obj, PIN_SPI_IMU_CS)){
        printf("ERROR: Could not initialize IMU task resources.\n\r");
        for(int i = 0; i < 10000; i++);
        CY_ASSERT(0);
    }

    /* Start the scheduler*/
    vTaskStartScheduler();

    /* Will never reach this loop once the scheduler starts */
    while (1)
    {
    }
}
#endif