// main.c - 完整重写
#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "delay.h"
#include "usart.h"
#include "modbus.h"
#include "motor.h"
#include "app_control.h"
#include "app_mode.h"
#include "modbus_tcp.h"
#include "esp_link.h" 

#include "oled.h"    
#include <stdio.h>  
/* ---- 外部温湿度变量（modbus.c中定义） ---- */
extern float temp_raw;
extern float wet_raw;

/* =========================================================
 * 任务句柄
 * ========================================================= */
static TaskHandle_t h_sensor    = NULL;
static TaskHandle_t h_esp_parse = NULL;
static TaskHandle_t h_oled      = NULL;
static TaskHandle_t h_modbus_tcp= NULL;
static TaskHandle_t h_btn       = NULL;
static TaskHandle_t h_esp_link  = NULL;   // ← 新增任务句柄
/* =========================================================
 * 任务：温湿度采集（Modbus RTU，每2秒一次）
 * 同时承担"心跳同步"角色：每2s把 模式/继电器/电机 状态也重发一次，
 * 作为事件驱动上报（AppControl_SetRelay/SetMotor、AppMode_Scan内）的
 * 补充兜底，防止个别串口字节丢失导致云端影子长期滞后。
 * ESP8266侧对RC:/RS:做了"值未变化则不重复上报"处理，不会产生云端刷屏。
 * ========================================================= */
static void Task_SensorCollect(void *pv)
{
    (void)pv;
    for (;;)
    {
        modbus_get_data(2000);
        AppControl_UpdateSensor(temp_raw, wet_raw);

        /* 温湿度上报：入队即返回，不再忙等阻塞本任务 */
        EspLink_NotifySensor(g_sys_state.temperature, g_sys_state.humidity);

        /* 心跳同步：模式/继电器/电机，同样只是入队 */
        EspLink_NotifyMode(g_sys_state.mode);
        EspLink_NotifyRelay(g_sys_state.relay_state);
        EspLink_NotifyMotor(g_sys_state.motor_speed);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

/* =========================================================
 * 任务：解析ESP8266下发的指令（OneNet控制）
 * ========================================================= */
static void Task_ESP8266Parse(void *pv)
{
    (void)pv;
    for (;;)
    {
        if (usart3_cmd_ready)
        {
            /* usart3_rxbuf格式:
             * "C:0\n" 或 "C:1\n" -> 继电器
             * "S:-50\n" 到 "S:100\n" -> 电机转速  */
            char *cmd = (char *)usart3_rxbuf;

            if (cmd[0] == 'C' && cmd[1] == ':')
            {
                uint8_t val = (uint8_t)(cmd[2] - '0') & 0x01;
                /* 模式2下此调用会返回-1，静默忽略（ESP8266网关侧
                   已经优先拦截了这类命令，这里是第二道防线） */
                AppControl_SetRelay(val, CTRL_SRC_ONENET);
            }
            else if (cmd[0] == 'S' && cmd[1] == ':')
            {
                int8_t spd = (int8_t)atoi(cmd + 2);
                AppControl_SetMotor(spd, CTRL_SRC_ONENET);
            }

            /* 清空接收缓冲 */
            usart3_rx_counter = 0;
            usart3_cmd_ready  = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

/* =========================================================
 * 任务：OLED显示（每500ms刷新）
 * ========================================================= */
static void Task_OLED(void *pv)
{
    (void)pv;
    /* 假设已有 OLED_ShowString / OLED_ShowFloat 等接口 */
    

    OLED_Init();

    char line[20];
    for (;;)
    {
        OLED_Clear();

				snprintf(line, sizeof(line), "Mode:%d", (int)g_sys_state.mode + 1);
				OLED_ShowString(0, 0,  line, OLED_8X16);

				snprintf(line, sizeof(line), "T:%.1f H:%.1f",
								 g_sys_state.temperature, g_sys_state.humidity);
				OLED_ShowString(0, 16, line, OLED_8X16);

				snprintf(line, sizeof(line), "Relay:%s",
								 g_sys_state.relay_state ? "ON" : "OFF");
				OLED_ShowString(0, 32, line, OLED_8X16);

				snprintf(line, sizeof(line), "Motor:%d", (int)g_sys_state.motor_speed);
				OLED_ShowString(0, 48, line, OLED_8X16);

				OLED_Update();
				vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/* =========================================================
 * 任务：按键扫描（模式切换）
 * ========================================================= */
static void Task_Button(void *pv)
{
    (void)pv;
    AppMode_Init();

    for (;;)
    {
        AppMode_Scan();
        vTaskDelay(pdMS_TO_TICKS(20));  /* 20ms扫描间隔 */
    }
}

/* =========================================================
 * 系统时钟及外设初始化（保持原有RCC/NVIC配置）
 * ========================================================= */
static void System_Init(void)
{
    RCC_APB2PeriphClockCmd(
        RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
        RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2 |
                            RCC_APB1Periph_USART3 |
                            RCC_APB1Periph_TIM3,   ENABLE);

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    Delay_Init();
    usart2_init();
    usart3_init();
    EspLink_Init();      // ← 新增：创建队列，必须在AppControl_Init/AppMode_Init之前，
                          //   因为它们成功后会立刻调用EspLink_Notify*
    AppControl_Init();
    ModbusTCP_Init();
}

/* =========================================================
 * main
 * ========================================================= */
int main(void)
{
    System_Init();

    xTaskCreate(Task_SensorCollect, "Sensor", 256, NULL, 3, &h_sensor);
    xTaskCreate(Task_ESP8266Parse,  "ESP",    256, NULL, 3, &h_esp_parse);
    xTaskCreate(Task_OLED,          "OLED",   512, NULL, 2, &h_oled);
    xTaskCreate(Task_Button,        "Btn",    128, NULL, 4, &h_btn);
    xTaskCreate(ModbusTCP_Task,     "MBTCP",  512, NULL, 3, &h_modbus_tcp);
    /* 优先级设为1（低于ModbusTCP_Task/Sensor/ESP的3），
       它只负责把队列里的行忙等发出去，不需要抢占关键任务的CPU时间片 */
    xTaskCreate(EspLink_Task,       "EspTx",  256, NULL, 1, &h_esp_link);

    vTaskStartScheduler();

    for (;;);
}

/* FreeRTOS Hooks */
void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;);
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask; (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    for (;;);
}