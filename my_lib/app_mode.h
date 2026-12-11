// app_mode.h
#ifndef _APP_MODE_H_
#define _APP_MODE_H_

#include "stm32f10x.h"

/* PB1：模式切换按键（接GND，低电平有效） */
#define MODE_BTN_PIN    GPIO_Pin_1
#define MODE_BTN_PORT   GPIOB

void AppMode_Init(void);
/* 在按键扫描任务中调用，返回1表示模式发生切换 */
uint8_t AppMode_Scan(void);

#endif
