/*
 * tim.c —— TIM3 硬件毫秒时钟驱动（1kHz 更新中断）
 *
 * TIM3CLK = 2 × PCLK1 = 48MHz，PSC = 47 得 1MHz 计数，ARR = 999 得 1kHz（1ms）。
 * 中断优先级 6，不调用 FreeRTOS API；SysTick 留给 FreeRTOS 作为 1ms 系统节拍。
 */
#include "stm32f10x.h"
#include "tim.h"

#define TIM3_PRESCALER_1MHZ 47u  /* 48MHz / (47 + 1) = 1MHz */
#define TIM3_PERIOD_1KHZ    999u /* 1MHz / (999 + 1) = 1kHz */

void TIM3_Config(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE); /* APB1 分频后定时器时钟自动 ×2 */

    NVIC_InitStructure.NVIC_IRQChannel                   = TIM3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    TIM_TimeBaseStructure.TIM_Period            = TIM3_PERIOD_1KHZ;
    TIM_TimeBaseStructure.TIM_Prescaler         = TIM3_PRESCALER_1MHZ;
    TIM_TimeBaseStructure.TIM_ClockDivision     = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode       = TIM_CounterMode_Up;
    TIM_TimeBaseStructure.TIM_RepetitionCounter = 0u;
    TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure);

    TIM_ClearFlag(TIM3, TIM_FLAG_Update);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);
    TIM_Cmd(TIM3, ENABLE);
}
