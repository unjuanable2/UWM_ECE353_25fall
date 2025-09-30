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

#if defined(EX05)

#include "drivers.h"

char APP_DESCRIPTION[] = "ECE353: Example 05 - FreeRTOS Tasks";

/*****************************************************************************/
/* Macros                                                                    */
/*****************************************************************************/

/*****************************************************************************/
/* Global Variables                                                          */
/*****************************************************************************/
volatile bool buzzer_enable = false;
// volatile: want to get the most updated value
// Task synchronization using global variables is not a good practice in real applications
// Why? Because it can lead to race conditions and unpredictable behavior if multiple tasks access the same variable simultaneously.

/*****************************************************************************/
/* Function Declarations                                                     */
/*****************************************************************************/
void task_Button_SW1(void *arg);
void task_Button_SW2(void *arg);
void task_Buzzer(void *arg);

/*****************************************************************************/
/* Function Definitions                                                      */
/*****************************************************************************/
/* Why we can't return from the task?
When the scheduler starts a task, it expects that 
When the next time SysTick timer occurs and we decide to do a context switch to this task.
当再次切回这个任务时，需要恢复它的堆栈和程序计数器。
If the task function were to return, there would be no context to switch to, leading to undefined behavior.
*/

void task_Button_SW1(void *arg){
    (void)arg; // Unused parameter

    uint32_t button_cout = 0;
    printf("Button_SW1 Task created\n\r");
    while(1){
        // check the button
        if((PORT_BUTTON_SW1->IN & MASK_BUTTON_PIN_SW1) == 0){
            button_cout++;

            if(button_cout == 2){
                printf("Button SW1 Pressed ... Enable Buzzer\n\r");
                buzzer_enable = true;
            }
        } else {
            button_cout = 0;
        }
        // delay 15ms
        vTaskDelay(pdMS_TO_TICKS(15));
    }
}

void task_Button_SW2(void *arg){
    (void)arg; // Unused parameter

    uint32_t button_cout = 0;
    printf("Button_SW2 Task created\n\r");
    while(1){
        // check the button
        if((PORT_BUTTON_SW2->IN & MASK_BUTTON_PIN_SW2) == 0){
            button_cout++;

            if(button_cout == 2){
                printf("Button SW2 Pressed ... Disable Buzzer\n\r");
                buzzer_enable = false;
            }
        } else {
            button_cout = 0;
        }
        // delay 15ms
        vTaskDelay(pdMS_TO_TICKS(15));
    }
}

void task_Buzzer(void *arg){
    (void)arg; // Unused parameter

    printf("Buzzer Task created\n\r");
    while (1){
        // delay 100ms
        vTaskDelay(pdMS_TO_TICKS(100));

        if(buzzer_enable){
            buzzer_on();
        } else{
            buzzer_off();
        }
    }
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
    printf("**************************************************\n\r");
    printf("* %s\n\r", APP_DESCRIPTION);
    printf("* Date: %s\n\r", __DATE__);
    printf("* Time: %s\n\r", __TIME__);
    printf("* Name:%s\n\r", NAME);
    printf("**************************************************\n\r");

    /* Initialize the buttons */
    buttons_init_gpio();

    /* Initialize the buzzer */
    buzzer_init(50,2000);
}

/*****************************************************************************/
/* Application Code                                                          */
/*****************************************************************************/
/**
 * @brief
 * This function implements the behavioral requirements for the ICE
 */
void app_main(void)
{
    // Register the tasks with FreeRTOS/ Create the FreeRTOS tasks
    xTaskCreate(
        task_Button_SW1, // pxTaskCode: function used to implement a task
        // 类比：工人要干的活
        "Button_SW1 Task",    // pcName: descriptive name for the task
        // 类比：工人的名字
        configMINIMAL_STACK_SIZE, // usStackDepth: stack size
        NULL,               // pvParameters: parameters passed to the task
        tskIDLE_PRIORITY+1,   // uxPriority: task priority
        // Everytime this task is ready to run, it will preempt any task
        // 在 FreeRTOS 里，数字越大，优先级越高
        NULL                // pxCreatedTask: handle to the created task
        // 如果先TaskHandle_t handleA = NULL;
        // 再把 &handleA 传进去，就可以在后面通过 handleA 来操作这个任务
        // 类比：工人的工牌
    );
    // 每次调用 xTaskCreate()，FreeRTOS 都会：
    // - 分配栈内存：为任务分配独立的栈（局部变量、返回地址等都会放这里）。
    // - 创建 TCB/Task Control Block：就像任务的档案卡，里面记录了任务函数地址、栈指针、优先级、状态等信息。
    // - 把任务挂到 就绪列表Ready List：告诉调度器“有个新工人可以干活了”。

    xTaskCreate(
        task_Button_SW2, // pxTaskCode: function used to implement a task
        "Button_SW2 Task",    // pcName: descriptive name for the task
        configMINIMAL_STACK_SIZE, // usStackDepth: stack size
        NULL,               // pvParameters: parameters passed to the task
        tskIDLE_PRIORITY+1,   // uxPriority: task priority
        NULL                // pxCreatedTask: handle to the created task
    );
    xTaskCreate(
        task_Buzzer, // pxTaskCode: function used to implement a task
        "Buzzer Task",    // pcName: descriptive name for the task
        configMINIMAL_STACK_SIZE, // usStackDepth: stack size
        NULL,               // pvParameters: parameters passed to the task
        tskIDLE_PRIORITY+1,   // uxPriority: task priority
        NULL                // pxCreatedTask: handle to the created task
    );

    // Start the scheduler
    vTaskStartScheduler();
    // 调用它以后：FreeRTOS 
    // - 初始化硬件 SysTick 定时器（用来定时触发任务切换）。
    // - 启动调度器：从就绪队列里选出最高优先级的任务，并切换过去执行。整个程序进入 多任务并发执行 状态。

    // Will never reach this loop once the scheduler starts 
    while (1){

    }
}
#endif