/*
 * 蜂鸣器板级驱动（PA12 推挽输出）
 *
 * 高电平导通 NMOS 发声，低电平停止。
 */
#include "stm32f10x.h"
#include "buzzer.h"

/* 置位 BSRR 输出高电平，置位 BRR 输出低电平。 */
#define BUZZER_ON()  (GPIOA->BSRR = GPIO_Pin_12)
#define BUZZER_OFF() (GPIOA->BRR = GPIO_Pin_12)

void Buzzer_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_12;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    Buzzer_Off();
}

void Buzzer_On(void)
{
    BUZZER_ON();
}

void Buzzer_Off(void)
{
    BUZZER_OFF();
}
