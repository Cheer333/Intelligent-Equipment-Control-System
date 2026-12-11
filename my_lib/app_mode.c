// app_mode.c
#include "app_mode.h"
#include "app_control.h"
#include "esp_link.h"
#include "FreeRTOS.h"
#include "task.h"

void AppMode_Init(void)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    GPIO_InitTypeDef g;
    g.GPIO_Pin   = MODE_BTN_PIN;
    g.GPIO_Mode  = GPIO_Mode_IPU;  /* 内部上拉 */
    g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(MODE_BTN_PORT, &g);
}

uint8_t AppMode_Scan(void)
{
    static uint8_t last_state = 1;  /* 未按下为高 */
    static uint32_t debounce_tick = 0;

    uint8_t cur = GPIO_ReadInputDataBit(MODE_BTN_PORT, MODE_BTN_PIN);

    if (cur == 0 && last_state == 1)  /* 下降沿 */
    {
        uint32_t now = (uint32_t)xTaskGetTickCount();
        if ((now - debounce_tick) > pdMS_TO_TICKS(300))  /* 消抖300ms */
        {
            debounce_tick = now;
            last_state    = 0;

            uint8_t new_mode = g_sys_state.mode;
            if (xSemaphoreTake(g_state_mutex, pdMS_TO_TICKS(50)) == pdTRUE)
            {
                g_sys_state.mode ^= 1;
                new_mode = g_sys_state.mode;
                xSemaphoreGive(g_state_mutex);
            }

            EspLink_NotifyMode(new_mode);

            return 1;
        }
    }
    else if (cur == 1)
    {
        last_state = 1;
    }
    return 0;
}