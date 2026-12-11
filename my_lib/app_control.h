// app_control.h
#ifndef _APP_CONTROL_H_
#define _APP_CONTROL_H_

#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "semphr.h"

/* 控制来源标识 */
typedef enum {
    CTRL_SRC_ONENET = 0,
    CTRL_SRC_MODBUS_TCP,
} ControlSource_t;

/* 共享状态结构 */
typedef struct {
    float    temperature;
    float    humidity;
    uint8_t  relay_state;   /* 0=off, 1=on */
    int8_t   motor_speed;   /* -100~100 */
    uint8_t  mode;          /* 0=模式1, 1=模式2 */
} SystemState_t;

extern SystemState_t g_sys_state;
extern SemaphoreHandle_t g_state_mutex;

void AppControl_Init(void);
/* 返回0表示成功，-1表示模式2下OneNet控制被拒绝 */
int  AppControl_SetRelay(uint8_t state, ControlSource_t src);
int  AppControl_SetMotor(int8_t speed, ControlSource_t src);
void AppControl_UpdateSensor(float temp, float hum);

#endif
