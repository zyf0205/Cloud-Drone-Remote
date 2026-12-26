/*
 * init.c —— 系统时钟配置与板级外设总初始化（调度器启动前执行）
 *
 * 系统时钟：HSI 8MHz / 2 × 12 = 48MHz，板级无外部晶振。
 */
#include "stm32f10x.h"
#include "init.h"
#include "remote_types.h"
#include "adc.h"
#include "buzzer.h"
#include "delay.h"
#include "i2c.h"
#include "nrf24l01.h"
#include "remote.h"

volatile uint32_t g_hw_ms_tick = 0u; /* 系统毫秒计数器，由 TIM3 中断累加 */
volatile uint8_t g_boot_fault = 0u;  /* 启动/运行故障标志，按位表示 */

#define BOOT_BEEP_MS 200u /* 蜂鸣器开机持续时间 */

/* 配置系统时钟为内部 HSI PLL 48MHz 并使能基础总线外设时钟 */
void RCC_Configuration(void)
{
    /* 恢复 RCC 复位默认值：系统时钟回到 HSI 8MHz，清掉可能残留的分频和 PLL 设置 */
    RCC_DeInit();

    /* 开启内部 8MHz HSI 并等待起振稳定（板级无外部晶振，HSI 是唯一时钟源） */
    RCC_HSICmd(ENABLE);
    while (RCC_GetFlagStatus(RCC_FLAG_HSIRDY) == RESET)
    {
    }

    /* Flash 读取等待 2 个周期并开预取缓冲：48MHz 下 Flash 跟不上 CPU，
     * 必须在升频前设好，否则取指会出错 */
    FLASH_PrefetchBufferCmd(FLASH_PrefetchBuffer_Enable);
    FLASH_SetLatency(FLASH_Latency_2);

    /* 总线分频：APB1 上限 36MHz 故二分频；APB1 分频后定时器时钟自动 ×2 */
    RCC_HCLKConfig(RCC_SYSCLK_Div1); /* HCLK  = 48MHz */
    RCC_PCLK1Config(RCC_HCLK_Div2);  /* PCLK1 = 24MHz（TIM2/3/4 实际输入 48MHz） */
    RCC_PCLK2Config(RCC_HCLK_Div1);  /* PCLK2 = 48MHz */

    /* PLL 输入取 HSI/2 = 4MHz，×12 得 48MHz；启动后等待 PLL 锁定 */
    RCC_PLLConfig(RCC_PLLSource_HSI_Div2, RCC_PLLMul_12); /* 4MHz × 12 = 48MHz */
    RCC_PLLCmd(ENABLE);
    while (RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == RESET)
    {
    }

    /* 系统时钟切到 PLL，等待 SWS = 10（0x08）确认切换完成 */
    RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);
    while (RCC_GetSYSCLKSource() != 0x08u)
    {
    }

    /* 打开 APB2 外设时钟：GPIOA/B/C、ADC1、AFIO（引脚重映射与 EXTI 需要） */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC | RCC_APB2Periph_ADC1 | RCC_APB2Periph_AFIO,
                           ENABLE);
    /* 打开 TIM3 时钟：提供 1kHz 硬件毫秒时基 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
}

/*
 * 全部硬件上电初始化（调度器启动前完成，此时 TIM3 已工作，delay_ms 精确可用）：
 *   1. 蜂鸣器上电短鸣 200ms；
 *   2. 软件 I2C 初始化；
 *   3. NRF24L01+ 初始化与在位检测（带 20 次重试上界，失败置 FAULT_NRF）；
 *   4. ADC1 + DMA1 4 通道循环采集启动；
 *   5. 遥控状态中心（加载合法微调值）与 8 路按键初始化。
 */
void ALL_Init(void)
{
    /* 1. 蜂鸣器初始化并输出 200ms 上电提示音 */
    Buzzer_Init();
    Buzzer_On();
    delay_ms(BOOT_BEEP_MS);
    Buzzer_Off();

    /* 2. 软件 I2C 初始化 */
    IIC_Init();

    /* 3. NRF24L01+ 上电检测与 TX 模式配置 */
    if (NRF24L01_Init() != 0u)
    {
        g_boot_fault |= FAULT_NRF;
    }

    /* 4. 4 路摇杆 ADC + DMA 后台循环采集 */
    ADC1_GPIO_Config();
    ADC1_Mode_Config();

    /* 5. 加载已存微调（带合法性校验）并初始化 8 路按键 */
    RC_INIT();
}
