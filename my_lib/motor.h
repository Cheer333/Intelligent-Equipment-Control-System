#ifndef _MOTOR_H_
#define _MOTOR_H_

#include "stm32f10x.h"


void Motor_Init(void);
void Relay_Init(void);
void Motor_SetSpeed(uint8_t speed);
void Motor_SetDirection(uint8_t dir);
void Motor_Control(int8_t speed);
#endif
