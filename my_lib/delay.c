#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* us 级延迟仍然需要独立的硬件计数器 */
/* 这里借用 DWT（Data Watchpoint Trace）计数器，不占用 SysTick */

static uint8_t delay_initialized_flag = 0;

void Delay_Init(void)
{
    if (!delay_initialized_flag)
    {
        delay_initialized_flag = 1;
        /* 启用 DWT 计数器用于 us 延迟 */
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0;
        DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    }
}

/* ms 延迟：调度器启动前用忙等，启动后用 vTaskDelay */
void Delay(uint32_t ms)
{
    Delay_Init();
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
    else
    {
        /* 调度器未启动时忙等（只在初始化阶段使用）*/
        uint32_t start = DWT->CYCCNT;
        uint32_t ticks = ms * (SystemCoreClock / 1000);
        while ((DWT->CYCCNT - start) < ticks);
    }
}

/* 获取毫秒时间戳 */
uint32_t GetTick(void)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        return (uint32_t)xTaskGetTickCount();
    }
    /* 调度器未启动时返回 0 */
    return 0;
}

/* us 级时间戳，基于 DWT */
uint64_t GetUs(void)
{
    Delay_Init();
    return (uint64_t)DWT->CYCCNT / (SystemCoreClock / 1000000UL);
}

/* us 延迟，基于 DWT，不依赖 FreeRTOS */
void DelayUs(uint32_t us)
{
    Delay_Init();
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((DWT->CYCCNT - start) < ticks);
}


