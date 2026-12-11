#include "stm32f10x_it.h"
#include "FreeRTOS.h"
#include "task.h"

void NMI_Handler(void) {}
void HardFault_Handler(void) { while(1){} }
void MemManage_Handler(void) { while(1){} }
void BusFault_Handler(void)  { while(1){} }
void UsageFault_Handler(void){ while(1){} }
void DebugMon_Handler(void)  {}

/* ↓↓↓ 删除原来的 SVC_Handler、PendSV_Handler、SysTick_Handler ↓↓↓
   FreeRTOS 的 port.c 已经实现了这三个，不能重复定义！             */

/* 不要写 SVC_Handler    —— port.c 里有 vPortSVCHandler    */
/* 不要写 PendSV_Handler —— port.c 里有 xPortPendSVHandler */
/* 不要写 SysTick_Handler —— port.c 里有 xPortSysTickHandler */