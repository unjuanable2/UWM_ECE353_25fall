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
#include "main.h"

#if defined(EX04)
#include "drivers.h"

char APP_DESCRIPTION[] = "ECE353: Example 04 - PWM with Interrupts";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/
#define TIMER_FREQUENCY 100000000       // Timer frequency in Hz
#define BUZZER_FREQUENCY_1000KHZ 1000  // Desired buzzer frequency in Hz
#define BUZZER_FREQUENCY_1500KHZ 1500  // Desired buzzer frequency in Hz
#define BUZZER_FREQUENCY_2000KHZ 2000  // Desired buzzer frequency in Hz
#define BUZZER_FREQUENCY_2500KHZ 2500  // Desired buzzer frequency in Hz
#define BUZZER_FREQUENCY_3000KHZ 3000  // Desired buzzer frequency in Hz

// The general formula for calculating the number of ticks for a given frequency is:
// Tick Count = (1 / Desired Frequency of PWM signal) / (1 / Timer Frequency) 
// = Timer Frequency / Desired Frequency
//
// For a 1000 Hz frequency with a 100 MHz timer, the calculation is:
// Tick Count = 100000000 / 1000 = 100000 ticks

// Because we need to toggle the buzzer on and off, we need to set the timer to 
// half the frequency, so we divide the tick count by 2. 
#define BUZZER_TICK_COUNT_1000KHZ (TIMER_FREQUENCY / BUZZER_FREQUENCY_1000KHZ) / 2
#define BUZZER_TICK_COUNT_1500KHZ (TIMER_FREQUENCY / BUZZER_FREQUENCY_1500KHZ) / 2
#define BUZZER_TICK_COUNT_2000KHZ (TIMER_FREQUENCY / BUZZER_FREQUENCY_2000KHZ) / 2
#define BUZZER_TICK_COUNT_2500KHZ (TIMER_FREQUENCY / BUZZER_FREQUENCY_2500KHZ) / 2
#define BUZZER_TICK_COUNT_3000KHZ (TIMER_FREQUENCY / BUZZER_FREQUENCY_3000KHZ) / 2

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
cyhal_timer_t buzzer_timer_obj;
cyhal_timer_cfg_t buzzer_timer_cfg;

typedef enum {
    BUZZER_OFF_index = 0,
    BUZZER_FREQUENCY_1000KHZ_index, //1
    BUZZER_FREQUENCY_1500KHZ_index, //2
    BUZZER_FREQUENCY_2000KHZ_index, //3
    BUZZER_FREQUENCY_2500KHZ_index, //4
    BUZZER_FREQUENCY_3000KHZ_index, //5 
} buzzer_frequency_index_t;

uint32_t Buzzer_Tick_Counts[] = {
    0,
    BUZZER_TICK_COUNT_1000KHZ,
    BUZZER_TICK_COUNT_1500KHZ,
    BUZZER_TICK_COUNT_2000KHZ,
    BUZZER_TICK_COUNT_2500KHZ,
    BUZZER_TICK_COUNT_3000KHZ
};

char Buzzer_Messages[][20] = { // PWM signal frequency
    "Buzzer Off",
    "Buzzer 1.0 KHz",
    "Buzzer 1.5 KHz",
    "Buzzer 2.0 KHz",
    "Buzzer 2.5 KHz",
    "Buzzer 3.0 KHz"
};

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
void buzzer_handler(void *handler_arg, cyhal_timer_event_t event){
    PORT_BUZZER->OUT_INV = MASK_BUZZER;
}


/**
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 */
void app_init_hw(void)
{
    cy_rslt_t rslt;

    console_init();
    printf("\x1b[2J\x1b[;H");
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    /* Configure the gpio pin connected to buzzer as an output pin*/
    rslt = cyhal_gpio_init(PIN_BUZZER, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 0);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buzzer GPIO\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);
    }

    /* Initialize the buttons */
    rslt = buttons_init_gpio();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buttons GPIO\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);   
    }
    /* Initialize the timer for button debouncing */
    rslt = buttons_init_timer();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error initializing button timer\n\r");
        for(int i = 0; i < 100000; i++);
        CY_ASSERT(0);
    }

    /* Initialize buzzer */
    cyhal_gpio_init(PIN_BUZZER, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, false);
    /* Initialize the timer for buzzer */
    rslt = timer_init(&buzzer_timer_obj, &buzzer_timer_cfg, Buzzer_Tick_Counts[BUZZER_FREQUENCY_1000KHZ_index], buzzer_handler);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buzzer timer\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);
    }
    // turn off the buzzer initially
    cyhal_timer_stop(&buzzer_timer_obj);
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void){
    buzzer_frequency_index_t buzzer_frequency_index = BUZZER_OFF_index;
    while (1){
        if(ECE353_Events.sw1){
            // clear the event
            ECE353_Events.sw1 = 0;

            buzzer_frequency_index++;
            if(buzzer_frequency_index >= sizeof(Buzzer_Tick_Counts)/sizeof(Buzzer_Tick_Counts[0])){
                // 数组总大小/数组一个元素的大小 = 数组元素个数
                buzzer_frequency_index = BUZZER_OFF_index;
            }

            // 先 stop the timer
            cyhal_timer_stop(&buzzer_timer_obj);
            // 再 turn on the timer, only when we have a ticks count > 0
            if(Buzzer_Tick_Counts[buzzer_frequency_index] > 0){
                buzzer_timer_cfg.period = Buzzer_Tick_Counts[buzzer_frequency_index];
                cyhal_timer_configure(&buzzer_timer_obj, &buzzer_timer_cfg);
                cyhal_timer_start(&buzzer_timer_obj);
            }
            printf("%s\n\r", Buzzer_Messages[buzzer_frequency_index]);
        }
    }
}
#endif
