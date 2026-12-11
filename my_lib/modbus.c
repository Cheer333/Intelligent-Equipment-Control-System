#include "modbus.h"
#include "stdio.h"
#include "usart.h"
#include "delay.h"


#include "FreeRTOS.h"
#include "task.h"

#define TX_EN()    GPIO_SetBits(GPIOA,GPIO_Pin_1)
#define RX_EN()    GPIO_ResetBits(GPIOA,GPIO_Pin_1)

volatile uint8_t modbus_rxbuf[256];
volatile uint16_t rx_counter = 0;
volatile uint32_t modbus_last_receive_time;

float temp_raw = 0;
float wet_raw = 0;


uint16_t Calculate_CR16(uint8_t *data, uint16_t len) {
    uint16_t crc = 0xFFFF;
    uint16_t i, j;
    for(i = 0; i < len; i++) {
        crc ^= data[i];
        for(j = 0; j < 8; j++) {
            if(crc & 0x0001) {
                crc >>= 1;
                crc ^= 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}


void modbus_send(void)
{
    uint8_t modbus_txbuf[8] = {0x01,0x03,0x00,0x01,0x00,0x02,0x00,0x00};
    uint16_t crc = Calculate_CR16(modbus_txbuf, 6);
    modbus_txbuf[6] = crc & 0xff;
    modbus_txbuf[7] = (crc >> 8) & 0xff;
    TX_EN();
    for (uint16_t i = 0; i < 8; i++) {
        while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET);
        USART_SendData(USART2, modbus_txbuf[i]);
    }
    while (USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET);
    vTaskDelay(pdMS_TO_TICKS(1));  /* ¡û ¸ÄÕâÀï */
    RX_EN();
}

		
void modbus_receive(){
		rx_counter = 0;
	  uint32_t start_time = GetTick();
		while(1){
			if((GetTick()-start_time)>100){
				break;
			}
		
			if(GetTick()-modbus_last_receive_time>5&&rx_counter>5){
			
				uint16_t cal_crc = Calculate_CR16((uint8_t *)modbus_rxbuf,rx_counter-2);
				uint16_t real_crc = (modbus_rxbuf[rx_counter-1]<<8) |modbus_rxbuf[rx_counter-2];
			  if(real_crc == cal_crc){
				  temp_raw = ((modbus_rxbuf[3]<<8) | modbus_rxbuf[4])/10.0f;
          wet_raw = ((modbus_rxbuf[5]<<8) | modbus_rxbuf[6])/10.0f;
			}
			  else{
				}
				break;
		
			}
			 vTaskDelay(pdMS_TO_TICKS(1));
}}			


uint8_t modbus_get_data(uint32_t interval){
	
	static uint32_t last_get_data_time = 0;
	if((GetTick()-last_get_data_time) > interval){
			modbus_send();
			modbus_receive();
		last_get_data_time = GetTick();	
		return 1;
		}
		return 0;
	
}
			

