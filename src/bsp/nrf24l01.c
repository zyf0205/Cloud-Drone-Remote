/*******************************************************************
 * NRF24L01+ 无线模块板级驱动（遥控器发送端，单向 TX 模式）
 *
 * 引脚分配：
 *   控制脚：CE = PA11，CSN = PB12，IRQ = PA8（低电平有效）
 *   软件SPI：PB13 = SCK，PB14 = MISO，PB15 = MOSI
 *
 * 与飞控端对接参数（必须两端严格一致，详见 docs/01_硬件与引脚.md）：
 *   RF_CH = 1、地址 {0xE1,0xE2,0xE3,0xE4,0xE5}、32B 载荷、无 ACK、1Mbps / 0dBm
 *
 * 所有权说明：
 *   调度器启动后仅由 Task_RC_Tx 独占访问，无需额外总线锁。
 ******************************************************************/
#include "stm32f10x.h"
#include "nrf24l01.h"
#include "spi.h"
#include "delay.h"

#define NRF_ADDR_WIDTH   5u
#define NRF_PAYLOAD_WIDTH 32u

#define NRF_CMD_WRITE_REG 0x20u
#define NRF_CMD_WRITE_TX  0xA0u
#define NRF_CMD_FLUSH_TX  0xE1u

#define NRF_REG_CONFIG    0x00u
#define NRF_REG_EN_AA     0x01u
#define NRF_REG_EN_RXADDR 0x02u
#define NRF_REG_SETUP_RETR 0x04u
#define NRF_REG_RF_CH     0x05u
#define NRF_REG_RF_SETUP  0x06u
#define NRF_REG_STATUS    0x07u
#define NRF_REG_RX_ADDR_P0 0x0Au
#define NRF_REG_TX_ADDR   0x10u

#define NRF_STATUS_MAX_RT 0x10u
#define NRF_TX_TIMEOUT    0xFEu
#define NRF_TX_ERROR      0xFFu

/* 等待单帧发送完成（IRQ 拉低）的软件超时上限 */
#define NRF_TX_TIMEOUT_MS 5u
/* 上电在位检测重试次数与间隔（20 × 50ms = 1s 窗口，兼容电源爬坡较慢的模块） */
#define NRF_INIT_RETRY_MAX   20u
#define NRF_INIT_RETRY_MS    50u

/* 射频地址（与飞控端 RX_ADDR_P0 严格一致） */
static const uint8_t s_tx_address[NRF_ADDR_WIDTH] = {0xE1, 0xE2, 0xE3, 0xE4, 0xE5};
static const uint8_t s_rx_address[NRF_ADDR_WIDTH] = {0xE1, 0xE2, 0xE3, 0xE4, 0xE5};

#define Set_NRF24L01_CSN  (GPIOB->BSRR = GPIO_Pin_12)
#define Clr_NRF24L01_CSN  (GPIOB->BRR = GPIO_Pin_12)
#define Set_NRF24L01_CE   (GPIOA->BSRR = GPIO_Pin_11)
#define Clr_NRF24L01_CE   (GPIOA->BRR = GPIO_Pin_11)
#define READ_NRF24L01_IRQ (GPIOA->IDR & GPIO_Pin_8)

/* 初始化 NRF 控制引脚与底层软件 SPI */
static void nrf24l01_configure_pins(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

    /* CE (PA11) 推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* CSN (PB12) 推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* IRQ (PA8) 上拉输入（发送完成时模块将其拉低） */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_8;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    GPIO_SetBits(GPIOA, GPIO_Pin_8);

    SPI_Config();
    Clr_NRF24L01_CE;
    Set_NRF24L01_CSN;
}

/* 写单个寄存器，返回当前 STATUS */
static uint8_t nrf24l01_write_reg(uint8_t regaddr, uint8_t data)
{
    uint8_t status;

    Clr_NRF24L01_CSN;
    status = SPI_RW(regaddr);
    SPI_RW(data);
    Set_NRF24L01_CSN;
    return status;
}

/* 读单个寄存器 */
static uint8_t nrf24l01_read_reg(uint8_t regaddr)
{
    uint8_t reg_val;

    Clr_NRF24L01_CSN;
    SPI_RW(regaddr);
    reg_val = SPI_RW(0xFFu);
    Set_NRF24L01_CSN;
    return reg_val;
}

/* 连续读取寄存器/FIFO 定长数据 */
static uint8_t nrf24l01_read_buf(uint8_t regaddr, uint8_t *pBuf, uint8_t datalen)
{
    uint8_t status;
    uint8_t i;

    Clr_NRF24L01_CSN;
    status = SPI_RW(regaddr);
    for (i = 0; i < datalen; i++)
    {
        pBuf[i] = SPI_RW(0xFFu);
    }
    Set_NRF24L01_CSN;
    return status;
}

/* 连续写入寄存器/FIFO 定长数据 */
static uint8_t nrf24l01_write_buf(uint8_t regaddr, const uint8_t *pBuf, uint8_t datalen)
{
    uint8_t status;
    uint8_t i;

    Clr_NRF24L01_CSN;
    status = SPI_RW(regaddr);
    for (i = 0; i < datalen; i++)
    {
        SPI_RW(pBuf[i]);
    }
    Set_NRF24L01_CSN;
    return status;
}

/* 检测 NRF24L01+ 是否在位：向 TX_ADDR 写 5 字节 0xA5 并读回比对 */
uint8_t NRF24L01_Check(void)
{
    static const uint8_t pattern[NRF_ADDR_WIDTH] = {0xA5u, 0xA5u, 0xA5u, 0xA5u, 0xA5u};
    uint8_t readback[NRF_ADDR_WIDTH];
    uint8_t i;

    nrf24l01_write_buf(NRF_CMD_WRITE_REG + NRF_REG_TX_ADDR, pattern, NRF_ADDR_WIDTH);
    nrf24l01_read_buf(NRF_REG_TX_ADDR, readback, NRF_ADDR_WIDTH);
    for (i = 0; i < NRF_ADDR_WIDTH; i++)
    {
        if (readback[i] != 0xA5u)
            return 1u; /* 不在位或 SPI 异常 */
    }
    return 0u; /* 在位正常 */
}

/* 配置为单向 TX 模式（1Mbps / 0dBm / RF_CH=1 / 无自动应答 / CRC16） */
void NRF24L01_EnterTxMode(void)
{
    Clr_NRF24L01_CE;
    nrf24l01_write_buf(NRF_CMD_WRITE_REG + NRF_REG_TX_ADDR, s_tx_address, NRF_ADDR_WIDTH);
    nrf24l01_write_buf(NRF_CMD_WRITE_REG + NRF_REG_RX_ADDR_P0, s_rx_address, NRF_ADDR_WIDTH);

    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_EN_AA, 0x00u);      /* 禁止自动应答（单向链路） */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_EN_RXADDR, 0x01u);  /* 使能通道 0 */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_SETUP_RETR, 0x1Au); /* 保留原配置 */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_RF_CH, 1u);         /* RF 频道 1 */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_RF_SETUP, 0x07u);   /* 1Mbps, 0dBm */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_CONFIG, 0x0Eu);     /* PWR_UP, CRC16, PRIM_TX */
    nrf24l01_write_reg(NRF_CMD_FLUSH_TX, 0xFFu);                       /* 清空残留 TX FIFO */
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_STATUS, 0x70u);     /* 清除挂起中断位 */
    Set_NRF24L01_CE;
}

/*
 * 发送一帧 32 字节数据（带软件超时保护）：
 *   写 TX FIFO → 拉高 CE 触发发射 → 等待 IRQ 拉低（最多 NRF_TX_TIMEOUT_MS）
 *   超时时自动拉低 CE、清空 TX FIFO 并清除状态位，防止任务死等卡死。
 */
uint8_t NRF24L01_TxPacket(const uint8_t *txbuf)
{
    uint8_t state;
    uint32_t start_ms;

    Clr_NRF24L01_CE;
    nrf24l01_write_buf(NRF_CMD_WRITE_TX, txbuf, NRF_PAYLOAD_WIDTH);
    Set_NRF24L01_CE;

    start_ms = get_ms_tick();
    while (READ_NRF24L01_IRQ != 0u)
    {
        if ((uint32_t)(get_ms_tick() - start_ms) >= NRF_TX_TIMEOUT_MS)
        {
            Clr_NRF24L01_CE;
            nrf24l01_write_reg(NRF_CMD_FLUSH_TX, 0xFFu);
            nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_STATUS, 0x70u);
            return NRF_TX_TIMEOUT;
        }
    }

    Clr_NRF24L01_CE;
    state = nrf24l01_read_reg(NRF_REG_STATUS);
    nrf24l01_write_reg(NRF_CMD_WRITE_REG + NRF_REG_STATUS, state); /* 清除 TX_DS / MAX_RT */

    if (state & NRF_STATUS_MAX_RT)
    {
        nrf24l01_write_reg(NRF_CMD_FLUSH_TX, 0xFFu);
        return NRF_STATUS_MAX_RT;
    }
    if (state & NRF24L01_TX_OK)
    {
        return NRF24L01_TX_OK;
    }
    return NRF_TX_ERROR;
}

/* 上电初始化：IO → 带超时重试的在位检测 → 配置 TX 模式（0=正常，1=失败） */
uint8_t NRF24L01_Init(void)
{
    uint8_t retry = NRF_INIT_RETRY_MAX;

    nrf24l01_configure_pins();
    while (retry > 0u)
    {
        if (NRF24L01_Check() == 0u)
            break;
        retry--;
        delay_ms(NRF_INIT_RETRY_MS);
    }

    if (retry == 0u)
        return 1u;

    NRF24L01_EnterTxMode();
    return 0u;
}
