
#include "usart.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"

volatile uint8_t  usart3_rxbuf[64];
volatile uint16_t usart3_rx_counter = 0;
volatile uint8_t  usart3_cmd_ready  = 0;


void usart2_init(){
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);
	GPIO_InitTypeDef ug;
	ug.GPIO_Pin = GPIO_Pin_2;
	ug.GPIO_Mode = GPIO_Mode_AF_PP;
	ug.GPIO_Speed = GPIO_Speed_10MHz;
	GPIO_Init(GPIOA,&ug);
	
	ug.GPIO_Pin = GPIO_Pin_3;
	ug.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_Init(GPIOA,&ug);
	
	
	ug.GPIO_Mode = GPIO_Mode_Out_PP;
	ug.GPIO_Pin = GPIO_Pin_1;
	ug.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&ug);
	
	
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2,ENABLE);
	USART_InitTypeDef u;
	u.USART_BaudRate = 9600;
	u.USART_Mode = USART_Mode_Rx|USART_Mode_Tx;
	u.USART_WordLength = USART_WordLength_8b;
	u.USART_Parity = USART_Parity_No;
	u.USART_StopBits = USART_StopBits_1;
	u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_Init(USART2,&u);
	USART_Cmd(USART2,ENABLE);
	USART_ITConfig(USART2,USART_IT_RXNE,ENABLE);
	
	NVIC_InitTypeDef n;
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);
	n.NVIC_IRQChannelCmd = ENABLE;
	n.NVIC_IRQChannelPreemptionPriority = 6;
	n.NVIC_IRQChannelSubPriority = 0;
	n.NVIC_IRQChannel = USART2_IRQn;
	NVIC_Init(&n);
	
}

void usart3_init()
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
    
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    
    USART_InitStructure.USART_BaudRate = 115200; // 与ESP8266保持一致
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx; // 保留Rx使能，以防未来需要
    USART_Init(USART3, &USART_InitStructure);
		
		
		NVIC_InitTypeDef n3;
    n3.NVIC_IRQChannel = USART3_IRQn;
    n3.NVIC_IRQChannelCmd = ENABLE;
    n3.NVIC_IRQChannelPreemptionPriority = 6;
    n3.NVIC_IRQChannelSubPriority = 0;
    NVIC_Init(&n3);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART3, ENABLE);
    

}






void usart_send_data(USART_TypeDef *usartx,uint16_t data){

	USART_SendData(usartx,data);
	while(USART_GetFlagStatus(usartx,USART_FLAG_TXE)==RESET);
}


void usart_sendstring(USART_TypeDef *usartx,char *str){
	unsigned int k = 0;
	do{
		USART_SendData(usartx,*(str+k));
		k++;
		while(USART_GetFlagStatus(usartx,USART_FLAG_TXE)==RESET);
	}
	while(*(str+k)!='\0');

}

void usart_receive_data(USART_TypeDef *usartx){
	while(USART_GetFlagStatus(usartx,USART_FLAG_RXNE) == RESET);
	uint16_t data = USART_ReceiveData(usartx);
	usart_send_data(usartx,data);

}

/* 在 USART2_IRQHandler 里只做数据存储，GetTick() 在中断里调用
   xTaskGetTickCount() 是安全的（它是中断安全版本） */
   
void USART2_IRQHandler(void)
{
    if (USART_GetITStatus(USART2, USART_IT_RXNE) == SET)
    {
        if (rx_counter < sizeof(modbus_rxbuf))
					modbus_rxbuf[rx_counter++] = USART_ReceiveData(USART2);
				else
					(void)USART_ReceiveData(USART2);  // 丢弃，但必须读走清除RXNE标志
				modbus_last_receive_time = (uint32_t)xTaskGetTickCountFromISR();
    }
}



int fputc(int ch, FILE *f) {
		while ((USART3->SR & 0x40) == 0);
		USART3->DR = (uint8_t)ch;
		return ch;
}


void USART3_IRQHandler(void)
{
    // 1. 优先处理串口错误（ORE溢出、FE帧错误、NE噪声错误）
    if (USART_GetFlagStatus(USART3, USART_FLAG_ORE) != RESET || USART_GetFlagStatus(USART3, USART_FLAG_FE) != RESET || USART_GetFlagStatus(USART3, USART_FLAG_NE) != RESET) {
        USART_ReceiveData(USART3); // 清除错误标志位
        return;
    }

    // 2. 正常接收处理
    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET) {
        uint8_t data = USART_ReceiveData(USART3);

        if (!usart3_cmd_ready) {
            
            // 修改这里：允许接收 'C' 或 'S' 开头的数据
            if (usart3_rx_counter == 0 && data != 'C' && data != 'S') {
                return; 
            }

            if (usart3_rx_counter < sizeof(usart3_rxbuf) - 1) {
                usart3_rxbuf[usart3_rx_counter++] = data;
                if (data == '\n') {
                    usart3_cmd_ready = 1; 
                    usart3_rxbuf[usart3_rx_counter] = '\0'; 
                }
            } else {
                // 缓冲区溢出，强制清零
                usart3_rx_counter = 0; 
            }
        }
    }
}


