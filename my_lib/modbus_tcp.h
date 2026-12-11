// modbus_tcp.h
#ifndef _MODBUS_TCP_H_
#define _MODBUS_TCP_H_

#include "stm32f10x.h"

/*
 * Modbus TCP 寄存器地址映射（功能码03读/06写）
 * 40001 (addr 0x0000): 温度 × 10  (只读)
 * 40002 (addr 0x0001): 湿度 × 10  (只读)
 * 40003 (addr 0x0002): 继电器     (读写, 0/1)
 * 40004 (addr 0x0003): 电机转速   (读写, -100~100，用偏移量+100存储)
 */

#define MODBUS_TCP_PORT     502

/* W5500 引脚定义（覆盖 w5500.h 中的默认值） */
/* RST: PB12  CS: PA4  SCK: PA5  MISO: PA6  MOSI: PA7 */
#define W5500_RST_PIN    GPIO_Pin_12
#define W5500_RST_GPIO   GPIOB

void ModbusTCP_Init(void);
void ModbusTCP_Task(void *pvParameters);  /* FreeRTOS任务函数 */

#endif
