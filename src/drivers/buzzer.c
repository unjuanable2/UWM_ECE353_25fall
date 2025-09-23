/**
 * @file buzzer.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-10
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "timer.h"
#include "buzzer.h"

static cyhal_timer_t buzzer_pwm_obj;
cy_rslt_t buzzer_init(float duty_cycle, uint32_t frequency){
    cy_rslt_t rslt;

    // Initialize PWM on buzzer pin and assign a new clock
    rslt = cyhal_pwm_init(&buzzer_pwm_obj, PIN_BUZZER, NULL);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buzzer PWM\n");
        CY_ASSERT(0);
    }

    // Set duty cycle and frequency
    rslt = cyhal_pwm_set_duty_cycle(&buzzer_pwm_obj, duty_cycle, frequency);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to set buzzer PWM parameters\n");
        CY_ASSERT(0);
    }

    // Stop the PWM output initially
    rslt = cyhal_pwm_stop(&buzzer_pwm_obj);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to stop buzzer PWM initially\n");
        CY_ASSERT(0);
    }

    return CY_RSLT_SUCCESS;
}

void buzzer_on(void){
    cyhal_pwm_start(&buzzer_pwm_obj);
}

void buzzer_off(void){
    cyhal_pwm_stop(&buzzer_pwm_obj);
}

/*
static cyhal_timer_t buzzer_timer_obj;
static cyhal_timer_cfg_t buzzer_timer_cfg;

void buzzer_handler(void *handler_arg, cyhal_timer_event_t event){
    PORT_BUZZER->OUT_INV = MASK_BUZZER;
}

// frequency: Desired buzzer frequency in Hz
cy_rslt_t buzzer_init(float duty_cycle, uint32_t frequency){
    cy_rslt_t rslt;
    // Initialize buzzer: Configure the gpio pin connected to buzzer as an output pin
    rslt = cyhal_gpio_init(PIN_BUZZER, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, 0);
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buzzer GPIO\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);
    }
    // Initialize the timer for buzzer
    rslt = timer_init(&buzzer_timer_obj, &buzzer_timer_cfg, TIMER_FREQUENCY/frequency*duty_cycle, buzzer_handler);
    // buzzer tick count = (1 / Desired Frequency of PWM signal) * duty_cycle / (1 / Timer Frequency) 
    // =  Timer Frequency / Desired Frequency * duty_cycle
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buzzer timer\n");
        for(int i = 0; i < 1000000; i++); // Delay for a while
        CY_ASSERT(0);
    }
    // turn off the buzzer initially
    cyhal_timer_stop(&buzzer_timer_obj);
}
*/