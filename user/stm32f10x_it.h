#ifndef __STM32F10x_IT_H
#define __STM32F10x_IT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f10x.h"

void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
/* SVC_Handler    → 由 FreeRTOS port.c 提供 */
void DebugMon_Handler(void);
/* PendSV_Handler → 由 FreeRTOS port.c 提供 */
/* SysTick_Handler→ 由 FreeRTOS port.c 提供 */

#ifdef __cplusplus
}
#endif

#endif