#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* ========== 基础配置 ========== */
#define configUSE_PREEMPTION                    1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCPU_CLOCK_HZ                      ( 72000000UL )  /* STM32F103 72MHz */
#define configTICK_RATE_HZ                      ( 1000 )        /* 1ms tick */
#define configMAX_PRIORITIES                    ( 5 )           /* 只用5个优先级，省RAM */
#define configMINIMAL_STACK_SIZE                ( 128 )         /* 最小任务栈，单位word=4字节，共512字节 */
#define configTOTAL_HEAP_SIZE                   ( 12 * 1024 )    /* FreeRTOS堆8KB，STM32F103C8T6共20KB RAM */
#define configMAX_TASK_NAME_LEN                 ( 8 )           /* 任务名最大8字节，省RAM */
#define configUSE_TRACE_FACILITY                0
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_MUTEXES                       1
#define configQUEUE_REGISTRY_SIZE               0               /* 不用调试注册表，省RAM */
#define configCHECK_FOR_STACK_OVERFLOW          2               /* 开启栈溢出检测，调试用 */
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_MALLOC_FAILED_HOOK            1               /* 开启内存分配失败钩子 */
#define configUSE_APPLICATION_TASK_TAG          0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_QUEUE_SETS                    0
#define configUSE_TIME_SLICING                  1
#define configUSE_NEWLIB_REENTRANT              0
#define configENABLE_BACKWARD_COMPATIBILITY     0


#define vPortSVCHandler     SVC_Handler
#define xPortPendSVHandler  PendSV_Handler
#define xPortSysTickHandler SysTick_Handler

/* ========== 软件定时器（暂时关闭，省RAM） ========== */
#define configUSE_TIMERS                        0

/* ========== 协程（不用） ========== */
#define configUSE_CO_ROUTINES                   0

/* ========== API 开关（只开需要的，省代码空间） ========== */
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetCurrentTaskHandle       0
#define INCLUDE_xTaskGetIdleTaskHandle          0
#define INCLUDE_uxTaskGetStackHighWaterMark     1   /* 调试栈用量时开 */
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xQueueGetMutexHolder            0
#define INCLUDE_xTimerPendFunctionCall          0

/* ========== 中断优先级配置（极其重要！！！） ========== */
/*
 * STM32F103 使用 4 位优先级，NVIC_PriorityGroup_2 下：
 * 抢占优先级 2 位（0-3），子优先级 2 位（0-3）
 *
 * FreeRTOS 要求：所有调用 FreeRTOS API 的中断，其优先级数值
 * 必须 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY
 * （数值越大，优先级越低）
 *
 * 配置为 5（十进制），对应 NVIC 寄存器值 0x50
 */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5

/* 不要改这两行，FreeRTOS 内部使用 */
#define configKERNEL_INTERRUPT_PRIORITY     ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - 4) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - 4) )

/* ========== 断言（调试期间开启） ========== */
#define configASSERT( x ) if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for(;;); }

#endif /* FREERTOS_CONFIG_H */


