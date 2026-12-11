
	
#ifndef _USART_H_
#define _USART_H_

#include "stm32f10x.h"



extern volatile uint8_t modbus_rxbuf[256];
extern volatile uint16_t rx_counter;
extern volatile uint32_t modbus_last_receive_time;


extern volatile uint8_t  usart3_rxbuf[];
extern volatile uint16_t usart3_rx_counter;
extern volatile uint8_t  usart3_cmd_ready;


void usart2_init(void);
void usart3_init(void);
void usart_send_data(USART_TypeDef *usartx,uint16_t data);
void usart_sendstring(USART_TypeDef *usartx,char *str);

#endif

