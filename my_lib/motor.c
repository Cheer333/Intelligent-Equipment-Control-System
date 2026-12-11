#include "motor.h"

void Relay_Init(void) { 
    GPIO_InitTypeDef GPIO_InitStructure; 
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); 
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0; 
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; 
    GPIO_Init(GPIOA, &GPIO_InitStructure); 
    GPIO_SetBits(GPIOA, GPIO_Pin_0); // 默认 HIGH = 开 
}  
void Motor_Init(void){
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    // 配置引脚
    GPIO_InitTypeDef GPIO_InitStruct;
    
    // PA9(AIN1), PA10(AIN2) 配置为普通推挽输出
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);
    
    // PB0(PWMA) 配置为复用推挽输出 (TIM3 CH3 在 PB0)
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStruct);

    // 配置定时器输出PWM (固定10kHz)
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStruct;
    TIM_TimeBaseStruct.TIM_Period = 1000 - 1;       // ARR
    TIM_TimeBaseStruct.TIM_Prescaler = 72 - 1;      // PSC
    TIM_TimeBaseStruct.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStruct.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStruct);

    TIM_OCInitTypeDef TIM_OCInitStruct;
    TIM_OCInitStruct.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStruct.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStruct.TIM_Pulse = 0;                 // 初始占空比为0（电机不转）
    TIM_OCInitStruct.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC3Init(TIM3, &TIM_OCInitStruct);
    
    TIM_Cmd(TIM3, ENABLE);
		
    // 初始方向设定
    GPIO_ResetBits(GPIOA, GPIO_Pin_9);  // AIN1 = 0
    GPIO_SetBits(GPIOA, GPIO_Pin_10);   // AIN2 = 1
}

void Motor_SetSpeed(uint8_t speed){
    if(speed > 100) speed = 100; // 限制最大占空比
    if (speed == 0) {
    TIM_SetCompare3(TIM3, 0);
	} else {
    TIM_SetCompare3(TIM3, speed * 8 + 200);
}
}

void Motor_SetDirection(uint8_t dir){
    if(dir == 0){
        // 正转
        GPIO_SetBits(GPIOA, GPIO_Pin_9);    // AIN1 = 1
        GPIO_ResetBits(GPIOA, GPIO_Pin_10); // AIN2 = 0
    } else {
        // 反转
        GPIO_ResetBits(GPIOA, GPIO_Pin_9);  // AIN1 = 0
        GPIO_SetBits(GPIOA, GPIO_Pin_10);   // AIN2 = 1
    }
}

void Motor_Control(int8_t speed){
    if(speed > 0){
        Motor_SetDirection(0); // 正转
        Motor_SetSpeed((uint8_t)speed);
    }
    else if(speed < 0){
        Motor_SetDirection(1); // 反转
        Motor_SetSpeed((uint8_t)(-speed)); // 转为正数
    }
    else{
        Motor_SetSpeed(0); // 停止
    }
}
