/**
 * @file hw01.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-11
 * 
 * @copyright Copyright (c) 2025
 * 
 */

 #include "hw01.h"

#if defined(HW01)

char APP_DESCRIPTION[] = "ECE353 F25 HW01 -- Alarm Clock";

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
static cyhal_timer_t alarm_timer; // Timer object for alarm clock
static cyhal_timer_cfg_t alarm_timer_cfg; // Timer configuration for alarm clock

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/

/**
 * @brief Handler for the alarm timer.
 * @param arg 
 * @param event 
 */
void handler_alarm_timer(void *arg, cyhal_timer_event_t event){
    static uint8_t alarm_100ms = 0;
    alarm_100ms++;
    // triggered every 100ms
    ECE353_Events.tmr_msec_0100 = 1;
}

/**
 * @brief Implement the state used for setting the time.
 * @param state 
 * @param events 
 */
void hw01_state_set_time(alarm_clock_info_t *alarm_info, volatile ece353_events_t *events){
    // FSM.ST-002: Display a grey speaker icon.
    draw_speaker(LCD_COLOR_GREEN); // defined in hw01-images.c

    // FSM.ST-003: Display the current time with white font.
    lcd_draw_time(alarm_info->time_hours, alarm_info->time_minutes);

    // FSM.ST-001: Display a yellow alarm clock icon.
    static bool alarm_icon_blink_on = false;
    // FSM.ST-004: The alarm clock icon shall blink on/off every 500mS.
    static bool state_entry = true;
    static uint8_t alarm_icon_blink_counts = 0;
    if(state_entry){
        alarm_icon_blink_counts = 0;
        state_entry = false;
        alarm_icon_blink_on = false;
    }
    if(events->tmr_msec_0100 == 1){
        // clear the event
        events->tmr_msec_0100 = 0;
        alarm_icon_blink_counts++;
        if(alarm_icon_blink_counts >= 5){ // 5*100ms = 500ms
            alarm_icon_blink_counts = 0;
            // If the icon is visible, erase it; otherwise, draw it
            if(alarm_icon_blink_on){
                erase_alarm_clock(); // defined in hw01-images.c
                alarm_icon_blink_on = false;
            } else {
                draw_alarm_clock(LCD_COLOR_YELLOW); // defined in hw01-images.c
                alarm_icon_blink_on = true;
            }
        }
    }

    // FSM.ST-005: The maximum allowable value for hours shall be 23 (24-hour format).
    // FSM.ST-006: The maximum allowable value for minutes shall be 59.
    // FSM.ST-007: SW1 shall be used to increment the Hours.
    if(events->sw1 == 1){
        // clear the event
        events->sw1 = 0;
        // increment hours
        alarm_info->time_hours++;
    }
    // FSM.ST-008: SW2 shall be used to increment the Minutes.
    if(events->sw2 == 1){
        // clear the event
        events->sw2 = 0;
        // increment minutes
        alarm_info->time_minutes++;
    }
    // FSM.ST-009: A value that is incremented while at its maximum value shall wraparound to 00
    if(alarm_info->time_hours > 23){
        alarm_info->time_hours = 0;
    }
    if(alarm_info->time_minutes > 59){
        alarm_info->time_minutes = 0;
    }

    // FSM.ST-010: Pressing SW3 shall immediately transition the system into state_SetAlarm.
    if(events->sw3 == 1){
        // clear the event
        events->sw3 = 0;
        // transition to next state
        alarm_info->next_state = STATE_HW01_SET_ALARM;
        state_entry = true;
    }
}


/*************************************************
 * @brief 
 * 
 * @param alarm_info 
 * @param events 
 ************************************************/
void hw01_state_set_alarm(alarm_clock_info_t *alarm_info, volatile ece353_events_t *events){
    // FSM.SA-001: Display a green alarm clock icon.
    draw_alarm_clock(LCD_COLOR_GREEN); // defined in hw01-images.c

    // FSM.SA-003: Display the current time with white font.
    lcd_draw_time(alarm_info->alarm_hours, alarm_info->alarm_minutes);  // defined in lcd-fonts.c

    // FSM.SA-002: Display a yellow speaker icon.
    static bool alarm_icon_blink_on = false;
    // FSM.SA-004: The speaker icon shall blink on/off every 500mS.
    static bool state_entry = true;
    static uint8_t alarm_icon_blink_counts = 0;
    if(state_entry){
        alarm_icon_blink_counts = 0;
        state_entry = false;
        alarm_icon_blink_on = false;
    }
    if(events->tmr_msec_0100 == 1){
        // clear the event
        events->tmr_msec_0100 = 0;
        alarm_icon_blink_counts++;
        if(alarm_icon_blink_counts >= 5){ // 5*100ms = 500ms
            alarm_icon_blink_counts = 0;
            // If the icon is visible, erase it; otherwise, draw it
            if(alarm_icon_blink_on){
                erase_speaker(); // defined in hw01-images.c
                alarm_icon_blink_on = false;
            } else {
                draw_speaker(LCD_COLOR_YELLOW); // defined in hw01-images.c
                alarm_icon_blink_on = true;
            }
        }
    }

    // FSM.SA-005: The maximum allowable value for hours shall be 23 (24-hour format).
    if(alarm_info->alarm_hours > 23){
        alarm_info->alarm_hours = 0;
    }
    // FSM.SA-006: The maximum allowable value for minutes shall be 59.
    if(alarm_info->alarm_minutes > 59){
        alarm_info->alarm_minutes = 0;
    }
    // FSM.SA-007: SW1 shall be used to increment the Hours.
    if(events->sw1 == 1){
        // clear the event
        events->sw1 = 0;
        // increment hours
        alarm_info->alarm_hours++;
    }
    // FSM.SA-008: SW2 shall be used to increment the Minutes.
    if(events->sw2 == 1){
        // clear the event
        events->sw2 = 0;
        // increment minutes
        alarm_info->alarm_minutes++;
    }
    // FSM.SA-009: A value that is incremented while at its maximum value shall wraparound to 00
    if(alarm_info->alarm_hours > 23){
        alarm_info->alarm_hours = 0;
    }
    if(alarm_info->alarm_minutes > 59){
        alarm_info->alarm_minutes = 0;
    }

    // FSM.SA-010: Pressing SW3 shall transition the system into state Running.
    if(events->sw3 == 1){
        // clear the event
        events->sw3 = 0;
        // transition to next state
        alarm_info->next_state = STATE_HW01_RUNNING;
        state_entry = true;
    } 
}

/*************************************************
 * @brief 
 * 
 * @param alarm_info 
 * @param events 
 ************************************************/
void hw01_state_running(alarm_clock_info_t *alarm_info, volatile ece353_events_t *events){
    // FSM.RUN-001: Display a green alarm clock icon.
    draw_alarm_clock(LCD_COLOR_GREEN); // defined in hw01-images.c

    // FSM.RUN-003: Display the current time with white font.
    lcd_draw_time(alarm_info->time_hours, alarm_info->time_minutes);  // defined in lcd-fonts.c

    // FSM.RUN-002: Display a grey speaker icon.
    // FSM.RUN-004: Pressing SW1 shall enable/disable the alarm.
    static bool alarm_enabled = false; // alarm is initially disabled
    // FSM.RUN-006: When the alarm is enabled, display a green speaker icon.
    // FSM.RUN-005: When the alarm is disabled, display a grey speaker icon.
    if(events->sw1 == 1){
        printf("State Running: SW1 Pressed\r\n");
        // clear the event
        events->sw1 = 0;
        // toggle the alarm state
        alarm_enabled = !alarm_enabled;
    }
    if(alarm_enabled){
        // enable the alarm: display a green speaker icon.
        draw_speaker(LCD_COLOR_GREEN); // defined in hw01-images.c
    } else {
        // disable the alarm: display a grey speaker icon.
        draw_speaker(LCD_COLOR_GRAY); // defined in hw01-images.c
    }

    // FSM.RUN-007: If the alarm is enabled AND the current time is equal to the alarm time,
    // immediately transition to state Alarm Triggered.
    if( alarm_enabled && (alarm_info->time_hours == alarm_info->alarm_hours) &&
        (alarm_info->time_minutes == alarm_info->alarm_minutes) ){
        // transition to next state
        alarm_info->next_state = STATE_HW01_ALARM_TRIGGERED;
    }

    // FSM.RUN-008: Pressing SW3 shall transition the system into state Set Time.
    if(events->sw3 == 1){
        // clear the event
        events->sw3 = 0;
        // transition to next state
        alarm_info->next_state = STATE_HW01_SET_TIME;
    }

    // FSM.RUN-009: The time displayed should be updated every 100mS to aid in testing.
    if(events->tmr_msec_0100 == 1){
        // clear the event
        events->tmr_msec_0100 = 0;
        // update the time display
        alarm_info->time_minutes++;
        if(alarm_info->time_minutes > 59){
            alarm_info->time_minutes = 0;
            alarm_info->time_hours++;
            if(alarm_info->time_hours > 23){
                alarm_info->time_hours = 0;
            }
        }
        lcd_draw_time(alarm_info->time_hours, alarm_info->time_minutes);
    }
}

/*************************************************
 * @brief 
 * 
 * @param alarm_info 
 * @param events 
 ************************************************/
void hw01_state_alarm_triggered(alarm_clock_info_t *alarm_info, volatile ece353_events_t *events){
    // FSM.AT-001: Display a green alarm clock icon.
    draw_alarm_clock(LCD_COLOR_GREEN); // defined in hw01-images.c

    // FSM.AT-002: Display a red speaker icon.
    draw_speaker(LCD_COLOR_RED); // defined in hw01-images.c

    // FSM.AT-003: Display the current time with white font.
    lcd_draw_time(alarm_info->time_hours, alarm_info->time_minutes);  // defined in lcd-fonts.c

    // FSM.AT-005: The buzzer shall be enabled when entering state Alarm Triggered
    static uint8_t alarm_counter = 0;
    static bool state_entry = true;
    if(state_entry){
        alarm_counter = 0;
        state_entry = false;
        buzzer_on();
    }
    // FSM.AT-006: The buzzer shall be disabled after 5 seconds OR if the user presses SW2.
    // FSM.AT-007: Disabling the buzzer shall transition the system into state Running.
    if(events->tmr_msec_0100 == 1){
        // clear the event
        events->tmr_msec_0100 = 0;

        // update the time display
        alarm_info->time_minutes++;
        if(alarm_info->time_minutes > 59){
            alarm_info->time_minutes = 0;
            alarm_info->time_hours++;
            if(alarm_info->time_hours > 23){
                alarm_info->time_hours = 0;
            }
        }
        lcd_draw_time(alarm_info->time_hours, alarm_info->time_minutes);

        // increment the alarm counter
        alarm_counter++;
        printf("Alarm Triggered: alarm_counter = %d\r\n", alarm_counter);
        // turn off the buzzer, transition to running state
        if(alarm_counter >= 50){ // 50*100ms = 5000ms = 5s
            buzzer_off();
            printf("Alarm Triggered: 5 seconds elapsed, turning off buzzer\r\n");
            alarm_info->next_state = STATE_HW01_RUNNING;
            state_entry = true;
        }
    }
    if(events->sw2 == 1){
        // clear the event
        events->sw2 = 0;
        // turn off the buzzer, transition to running state
        buzzer_off();
        alarm_info->next_state = STATE_HW01_RUNNING;
        state_entry = true;
    }
}

/*************************************************
 * @brief 
 * 
 * @param alarm_info 
 * @param events 
 ************************************************/
void hw01_state_error(alarm_clock_info_t *alarm_info, volatile ece353_events_t *events){
    printf("State: Error \r\n");

    for(int i = 0; i < 100000; i++); // Delay
    CY_ASSERT(0);

    /* Will never reach this line*/
}

/*************************************************
 * @brief
 * This function will initialize all of the hardware resources for
 * the ICE
 ************************************************/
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

    // Initialize the buttons
    rslt = buttons_init_gpio();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Failed to initialize buttons GPIO\n");
        CY_ASSERT(0);   
    }
    // Initialize the timer for button debouncing
    rslt = buttons_init_timer();
    if (rslt != CY_RSLT_SUCCESS){
        printf("Error initializing button timer\n\r");
        CY_ASSERT(0);
    }

    // Initialize LCD
    rslt = lcd_initialize();
    if(rslt != CY_RSLT_SUCCESS){
        printf("LCD initialization failed with error\n", rslt);
        CY_ASSERT(0);
    }

    // Initialize the alarm timer (period = 100ms)
    timer_init(&alarm_timer, &alarm_timer_cfg, 500000*20, handler_alarm_timer);
    // ticks = 500000*20
    // timer period = ticks / Timer Frequency = 500000*20 / 100,000,000 = 0.1s = 100ms

    // Initialize the buzzer with a PWM signal of 3.5kHz and 50% duty cycle
    rslt = buzzer_init(50, 3500);
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void){
    static alarm_clock_info_t alarm_info = {
        .time_hours = 0,
        .time_minutes = 0,
        .alarm_hours = 0,
        .alarm_minutes = 0,
        .current_state = STATE_HW01_INIT,
        .next_state = STATE_HW01_SET_TIME
    };

    while(1){
        switch(alarm_info.current_state){
            case STATE_HW01_INIT:
                alarm_info.next_state = STATE_HW01_SET_TIME;
                break;
            case STATE_HW01_SET_TIME:
                hw01_state_set_time(&alarm_info, &ECE353_Events);
                break;
            case STATE_HW01_SET_ALARM:
                hw01_state_set_alarm(&alarm_info, &ECE353_Events);
                break;
            case STATE_HW01_RUNNING:
                hw01_state_running(&alarm_info, &ECE353_Events);
                break;
            case STATE_HW01_ALARM_TRIGGERED:
                hw01_state_alarm_triggered(&alarm_info, &ECE353_Events);
                break;
            default:
                hw01_state_error(&alarm_info, &ECE353_Events);
                break;
        }

        // 切换状态
        alarm_info.current_state = alarm_info.next_state;
    }
}
#endif