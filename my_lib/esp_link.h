#ifndef _ESP_LINK_H_
#define _ESP_LINK_H_

#include "stm32f10x.h"

// ESP8266通知链路：把"产生通知"和"实际串口发送"解耦。


void EspLink_Init(void);                 /* 创建队列和发送任务，System_Init阶段调用 */
void EspLink_Task(void *pv);             /* FreeRTOS任务函数，由main.c创建 */

void EspLink_NotifyMode(uint8_t mode);
void EspLink_NotifyRelay(uint8_t state);
void EspLink_NotifyMotor(int8_t speed);
void EspLink_NotifySensor(float temp, float hum); 

#endif