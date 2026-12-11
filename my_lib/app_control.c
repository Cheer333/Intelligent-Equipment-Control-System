// app_control.c
#include "app_control.h"
#include "motor.h"
#include "esp_link.h"

SystemState_t   g_sys_state  = {0};
SemaphoreHandle_t g_state_mutex = NULL;

void AppControl_Init(void)
{
    g_state_mutex = xSemaphoreCreateMutex();
    configASSERT(g_state_mutex != NULL);

    Motor_Init();
    Relay_Init();

    /* 上电默认状态 */
    g_sys_state.relay_state = 1;
    g_sys_state.motor_speed = 0;
    g_sys_state.mode        = 0;
}

int AppControl_SetRelay(uint8_t state, ControlSource_t src)
{
    /* 模式2下，OneNet不允许控制 */
    if (g_sys_state.mode == 1 && src == CTRL_SRC_ONENET)
        return -1;

    if (xSemaphoreTake(g_state_mutex, pdMS_TO_TICKS(50)) == pdTRUE)
    {
        g_sys_state.relay_state = state;
        /* 继电器逻辑：1=开(HIGH), 0=关(LOW) */
        if (state)
            GPIO_SetBits(GPIOA, GPIO_Pin_0);
        else
            GPIO_ResetBits(GPIOA, GPIO_Pin_0);

        xSemaphoreGive(g_state_mutex);

        /* 只做一次微秒级队列写入，不阻塞调用方（可能是ModbusTCP_Task），
           真正的串口发送由独立的EspLink_Task异步完成 */
        EspLink_NotifyRelay(state);
        return 0;
    }
    return -1;
}

int AppControl_SetMotor(int8_t speed, ControlSource_t src)
{
    /* 模式2下，OneNet不允许控制 */
    if (g_sys_state.mode == 1 && src == CTRL_SRC_ONENET)
        return -1;

    if (xSemaphoreTake(g_state_mutex, pdMS_TO_TICKS(50)) == pdTRUE)
    {
        g_sys_state.motor_speed = speed;
        Motor_Control(speed);
        xSemaphoreGive(g_state_mutex);

        EspLink_NotifyMotor(speed);
        return 0;
    }
    return -1;
}

void AppControl_UpdateSensor(float temp, float hum)
{
    if (xSemaphoreTake(g_state_mutex, pdMS_TO_TICKS(50)) == pdTRUE)
    {
        g_sys_state.temperature = temp;
        g_sys_state.humidity    = hum;
        xSemaphoreGive(g_state_mutex);
    }
}