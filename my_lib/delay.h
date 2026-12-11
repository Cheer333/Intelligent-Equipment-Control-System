#ifndef _DELAY_H_
#define _DELAY_H_

#include "stm32f10x.h"

/* 在 FreeRTOS 环境下，ms 延迟改用 vTaskDelay */
/* DelayUs 仍然用硬件 SysTick 实现，不依赖 FreeRTOS tick */

void  Delay_Init(void);
void  Delay(uint32_t ms);      /* 任务中使用时内部调用 vTaskDelay */
uint32_t GetTick(void);        /* 返回毫秒计数，来自 FreeRTOS xTaskGetTickCount */
uint64_t GetUs(void);
void  DelayUs(uint32_t us);

#endif
