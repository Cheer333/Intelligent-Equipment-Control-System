// modbus_tcp.c
#include "modbus_tcp.h"
#include "app_control.h"
#include "W5500.h"
#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>
#include "W5500.h"
/* ---- 本地网络参数（按实际部署环境修改）---- */
static const uint8_t c_GatewayIP[4]  = {10, 214, 129, 129};
static const uint8_t c_SubMask[4]    = {255, 255, 255, 128};
static const uint8_t c_PhyAddr[6]    = {0x0C, 0x29, 0xAB, 0x7C, 0x00, 0x02};
static const uint8_t c_IPAddr[4]     = {10, 214, 129, 150};

/* Modbus TCP 使用 Socket 1（Socket 0 留给其它用途） */
#define MBTP_SOCKET   1
#define MBTP_BUF_SIZE 256

static uint8_t  mbtp_rxbuf[MBTP_BUF_SIZE];
static uint8_t  mbtp_txbuf[MBTP_BUF_SIZE];

/* =========================================================
 * 链路状态标志（供主循环判断是否需要重新初始化/重建Socket）
 * ========================================================= */
static uint8_t s_link_up = 0;        /* PHY物理链路是否已连接 */
static uint8_t s_net_ready = 0;      /* 网络参数/ARP等是否已就绪，可以开始收发 */

/* 读取PHY物理链路状态：1=link up，0=link down */
static uint8_t phy_link_is_up(void)
{
    return (Read_W5500_1Byte(PHYCFGR) & LINK) ? 1 : 0;
}

/* =========================================================
 * 加快W5500的重传超时时间，缩短链路断开后SPI/TCP层面反应迟钝的时间。
 * 300ms超时 x (3+1)次重传 ≈ 1.2s即可判定失败，
 * 而不是W5500默认参数下大约31.8s才超时。
 * 这样在网线拔插、对端异常断开等场景下，能更快地检测到问题并触发重连，
 * 避免任务长时间卡在等待底层超时上，提高整体响应速度。
 * ========================================================= */
static void w5500_set_fast_timeout(void)
{
    Write_W5500_2Byte(RTR, 3000);   /* 300ms（单位100us） */
    Write_W5500_1Byte(RCR, 3);      /* 重传3次 */
}

/* =========================================================
 * 网络参数与ARP的完整重新初始化（不仅是PHY链路层面）：
 * 每次链路从down变为up都要重新加载网络参数并重新探测网关，
 * 因为W5500在网线断开重连后，之前缓存的ARP表/Socket状态可能已失效。
 * 这里重新做一次W5500_Init并主动探测网关（触发ARP解析），
 * 之后再重建Socket、进入LISTEN，才能正确接收新的连接请求。
 * ========================================================= */
static void w5500_full_reinit(void)
{
    /* 重新加载网络参数 */
    memcpy(Gateway_IP, c_GatewayIP, 4);
    memcpy(Sub_Mask,   c_SubMask,   4);
    memcpy(Phy_Addr,   c_PhyAddr,   6);
    memcpy(IP_Addr,    c_IPAddr,    4);

    /* W5500寄存器重新初始化（复位到默认状态后重新配置，清空旧的Socket/ARP缓存） */
    W5500_Init();
    w5500_set_fast_timeout();
    Detect_Gateway();   /* 主动探测网关，触发一次ARP解析 */

    s_net_ready = 1;
}

/* =========================================================
 * W5500 网络初始化（FreeRTOS环境下的开机初始化，只在任务启动时调用一次）
 * ========================================================= */
static void w5500_net_init(void)
{
    /* 复位引脚配置 PB12 */
    GPIO_InitTypeDef g;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    g.GPIO_Pin   = W5500_RST_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(W5500_RST_GPIO, &g);

    /* 硬件复位 */
    GPIO_ResetBits(W5500_RST_GPIO, W5500_RST_PIN);
    vTaskDelay(pdMS_TO_TICKS(50));
    GPIO_SetBits(W5500_RST_GPIO, W5500_RST_PIN);
    vTaskDelay(pdMS_TO_TICKS(200));

    /* 等待PHY LINK UP，最多等5秒，超时也继续往下走，
       后续由ModbusTCP_Task的主循环持续检测链路状态并在up时自动补做初始化 */
    uint32_t wait = 0;
    while (!phy_link_is_up())
    {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (++wait > 50) break;  /* 5s超时，不再等待，避免卡死在这里 */
    }
    s_link_up = phy_link_is_up();

    if (s_link_up)
    {
        w5500_full_reinit();
    }
    /* 如果此时链路仍未连接，s_net_ready保持为0，
       等ModbusTCP_Task主循环检测到link up时再补做完整初始化 */
}

/* =========================================================
 * Modbus TCP 报文解析与响应
 * ========================================================= */

/* 寄存器读取 */
static uint16_t reg_read(uint16_t addr)
{
    switch (addr)
    {
        case 0x0000: return (uint16_t)(g_sys_state.temperature * 10);
        case 0x0001: return (uint16_t)(g_sys_state.humidity    * 10);
        case 0x0002: return (uint16_t)g_sys_state.relay_state;
        case 0x0003: return (uint16_t)(int16_t)g_sys_state.motor_speed; /* 直接返回，有符号 */
        default:     return 0xFFFF;
    }
}

/* 寄存器写入 */
static void reg_write(uint16_t addr, uint16_t val)
{
    switch (addr)
    {
        case 0x0002:
            AppControl_SetRelay((uint8_t)(val & 0x01), CTRL_SRC_MODBUS_TCP);
            break;
       case 0x0003:
				{
						int16_t spd = (int16_t)val;  /* Modbus Poll 直接发有符号值，无需还原 */
						if (spd >  100) spd =  100;
						if (spd < -100) spd = -100;
						AppControl_SetMotor((int8_t)spd, CTRL_SRC_MODBUS_TCP);
						break;
				}
        default: break;
    }
}

/* 构建Modbus TCP响应 */
static uint16_t build_response(uint8_t *req, uint16_t req_len,
                                uint8_t *rsp, uint16_t rsp_max)
{
    if (req_len < 8) return 0;

    uint8_t  unit_id  = req[6];
    uint8_t  func     = req[7];
    uint16_t start    = (req[8] << 8) | req[9];
    uint16_t count    = (req[10] << 8) | req[11];
    uint16_t trans_id = (req[0] << 8) | req[1];

    /* MBAP Header: TID(2) + PID(2) + LEN(2) + UID(1) */
    rsp[0] = req[0]; rsp[1] = req[1];  /* 事务ID原样返回 */
    rsp[2] = 0x00;   rsp[3] = 0x00;   /* 协议ID */
    rsp[6] = unit_id;
    rsp[7] = func;

    (void)trans_id; (void)rsp_max;

    if (func == 0x03)  /* 读保持寄存器 */
    {
        if (count > 4 || (start + count) > 4)
        {
            /* 异常响应 */
            rsp[7]  = func | 0x80;
            rsp[8]  = 0x02;  /* 非法数据地址 */
            rsp[4]  = 0x00; rsp[5] = 0x03;
            return 9;
        }
        uint8_t byte_cnt = count * 2;
        rsp[8] = byte_cnt;
        for (uint16_t i = 0; i < count; i++)
        {
            uint16_t val = reg_read(start + i);
            rsp[9  + i*2] = (val >> 8) & 0xFF;
            rsp[10 + i*2] = val & 0xFF;
        }
        uint16_t pdu_len = 2 + byte_cnt;  /* func(1) + byte_cnt(1) + data */
        rsp[4] = 0x00;
        rsp[5] = (uint8_t)(pdu_len + 1);  /* +1 for unit_id */
        return (uint16_t)(6 + 1 + pdu_len);
    }
    else if (func == 0x06)  /* 写单个寄存器 */
    {
        if (start < 2 || start > 3)  /* 温湿度只读 */
        {
            rsp[7] = func | 0x80;
            rsp[8] = 0x02;
            rsp[4] = 0x00; rsp[5] = 0x03;
            return 9;
        }
        uint16_t val = (req[10] << 8) | req[11];
        reg_write(start, val);
        /* 写单寄存器回显原请求 */
        memcpy(rsp + 8, req + 8, 4);
        rsp[4] = 0x00; rsp[5] = 0x06;
        return 12;
    }
    else if (func == 0x10)  /* 写多个寄存器 */
    {
        if (req_len < 13) return 0;
        for (uint16_t i = 0; i < count; i++)
        {
            uint16_t val = (req[13 + i*2] << 8) | req[14 + i*2];
            reg_write(start + i, val);
        }
        memcpy(rsp + 8, req + 8, 4);
        rsp[4] = 0x00; rsp[5] = 0x06;
        return 12;
    }

    /* 不支持的功能码 */
    rsp[7] = func | 0x80;
    rsp[8] = 0x01;
    rsp[4] = 0x00; rsp[5] = 0x03;
    return 9;
}

/* =========================================================
 * Modbus TCP Server Socket 管理（TCP Server on Socket 1）
 * ========================================================= */
static uint8_t s_sock_state = 0;  /* 0=未初始化 */


static void mbtp_socket_close(void)
{
    Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_CR, CLOSE);
    uint8_t w = 0;
    while (Read_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_SR) != SOCK_CLOSED) {
        vTaskDelay(pdMS_TO_TICKS(5));
        if (++w > 20) break;
    }
    s_sock_state = 0;
}
static void mbtp_socket_setup(void)
{
	
	
	  mbtp_socket_close();
    /* 设置Socket 1的端口号为502 */
    Write_W5500_SOCK_2Byte(MBTP_SOCKET, Sn_PORT, MODBUS_TCP_PORT);
    Write_W5500_SOCK_2Byte(MBTP_SOCKET, Sn_MSSR, 1460);

    /* 设置TCP Server模式并监听 */
    Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_MR, MR_TCP);
    Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_CR, OPEN);
    vTaskDelay(pdMS_TO_TICKS(10));

    if (Read_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_SR) != SOCK_INIT)
    {
        Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_CR, CLOSE);
        return;
    }
    Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_CR, LISTEN);
    vTaskDelay(pdMS_TO_TICKS(5));
    s_sock_state = 1;
}

static void mbtp_process(void)
{
    uint8_t sr = Read_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_SR);

    if (sr == SOCK_ESTABLISHED)
    {
        /* ① 用 NiRen 驱动读取——它自动处理 wrap-around */
        uint16_t rx_size = Read_SOCK_Data_Buffer(MBTP_SOCKET, mbtp_rxbuf);

        if (rx_size > 0)
        {
            uint16_t rsp_len = build_response(mbtp_rxbuf, rx_size,
                                               mbtp_txbuf, MBTP_BUF_SIZE);
            if (rsp_len > 0)
            {
                /* ② 用 NiRen 驱动发送——同样处理 wrap-around */
                Write_SOCK_Data_Buffer(MBTP_SOCKET, mbtp_txbuf, rsp_len);
            }
        }
    }
    else if (sr == SOCK_CLOSE_WAIT || sr == SOCK_CLOSED  ||
             sr == SOCK_FIN_WAI   || sr == SOCK_CLOSING ||
             sr == SOCK_TIME_WAIT)
    {
        Write_W5500_SOCK_1Byte(MBTP_SOCKET, Sn_CR, CLOSE);
        vTaskDelay(pdMS_TO_TICKS(10));
        s_sock_state = 0;
    }
}

/* =========================================================
 * FreeRTOS 任务入口
 * ========================================================= */
void ModbusTCP_Task(void *pvParameters)
{
    (void)pvParameters;

    vTaskDelay(pdMS_TO_TICKS(1000));

    w5500_net_init();

    for (;;)
    {
        uint8_t link_now = phy_link_is_up();

        if (link_now && !s_link_up)
        {
            w5500_full_reinit();

            if (g_sys_state.mode == 1)
            {
                mbtp_socket_setup();
            }
        }
        else if (!link_now && s_link_up)
        {
            
            s_net_ready = 0;
            if (s_sock_state != 0)
            {
                mbtp_socket_close();
            }
        }
        s_link_up = link_now;

        if (g_sys_state.mode == 1)
        {
            if (!s_link_up || !s_net_ready)
            {
                /* 链路未就绪，不做任何Socket操作，只是短暂等待，
                   避免在链路无效状态下反复尝试建立连接；
                   等下一次检测到down->up跳变时会重新走完整初始化流程 */
                vTaskDelay(pdMS_TO_TICKS(50));
            }
            else if (s_sock_state == 0)
            {
                mbtp_socket_setup();
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            else
            {
                mbtp_process();
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
        else
        {
            if (s_sock_state != 0)
                mbtp_socket_close();

            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void ModbusTCP_Init(void)
{
    SPI_Configuration();   /* SPI1 初始化（w5500.c中已有） */
}