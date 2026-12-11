// esp_link.c
#include "esp_link.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include <stdio.h>
#include <string.h>

#define ESP_LINE_MAXLEN   32
#define ESP_QUEUE_LEN      8   /* 心跳4条+事件通知，留有余量，不会阻塞生产者 */

static QueueHandle_t s_esp_queue = NULL;

void EspLink_Init(void)
{
    s_esp_queue = xQueueCreate(ESP_QUEUE_LEN, ESP_LINE_MAXLEN);
    configASSERT(s_esp_queue != NULL);
}

/* 通用入队：0等待时间，队列满则直接丢弃本条（宁可丢一条心跳/重复通知，
 * 也绝不能阻塞调用方，调用方可能是ModbusTCP_Task这种时序敏感任务） */
static void EnqueueLine(const char *line)
{
    if (s_esp_queue == NULL) return;
    char buf[ESP_LINE_MAXLEN];
    strncpy(buf, line, ESP_LINE_MAXLEN - 1);
    buf[ESP_LINE_MAXLEN - 1] = '\0';
    xQueueSend(s_esp_queue, buf, 0);
}

void EspLink_NotifyMode(uint8_t mode)
{
    char buf[ESP_LINE_MAXLEN];
    snprintf(buf, sizeof(buf), "M:%d\r\n", mode ? 1 : 0);
    EnqueueLine(buf);
}

void EspLink_NotifyRelay(uint8_t state)
{
    char buf[ESP_LINE_MAXLEN];
    snprintf(buf, sizeof(buf), "RC:%d\r\n", state ? 1 : 0);
    EnqueueLine(buf);
}

void EspLink_NotifyMotor(int8_t speed)
{
    char buf[ESP_LINE_MAXLEN];
    snprintf(buf, sizeof(buf), "RS:%d\r\n", (int)speed);
    EnqueueLine(buf);
}

void EspLink_NotifySensor(float temp, float hum)
{
    char buf[ESP_LINE_MAXLEN];
    snprintf(buf, sizeof(buf), "T:%.1f,H:%.1f\r\n", temp, hum);
    EnqueueLine(buf);
}

/* 独立发送任务：唯一真正调用忙等式 usart_sendstring 的地方。
 * 优先级设得比ModbusTCP_Task低，且发送动作只会阻塞自己，
 * 不占用ModbusTCP_Task/Task_SensorCollect的时间片，
 * 彻底消除"发串口"和"W5500 SPI时序"之间的间接耦合。 */
void EspLink_Task(void *pv)
{
    (void)pv;
    char line[ESP_LINE_MAXLEN];

    for (;;)
    {
        if (xQueueReceive(s_esp_queue, line, portMAX_DELAY) == pdTRUE)
        {
            usart_sendstring(USART3, line);
        }
    }
}