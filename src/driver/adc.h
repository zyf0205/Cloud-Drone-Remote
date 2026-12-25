/*******************************************************************
 * ADC1 + DMA1 驱动头文件（4 通道摇杆后台循环采集）
 ******************************************************************/
#ifndef CLOUD_DRONE_REMOTE_ADC_H
#define CLOUD_DRONE_REMOTE_ADC_H

#include <stdint.h>

/* ADC DMA 缓冲通道索引（与硬件引脚 PA0~PA3 一一对应） */
#define ADC_CH_YAW   0u /* PA0 -> ADC1_IN0 */
#define ADC_CH_THR   1u /* PA1 -> ADC1_IN1 */
#define ADC_CH_PITCH 2u /* PA2 -> ADC1_IN2 */
#define ADC_CH_ROLL  3u /* PA3 -> ADC1_IN3 */
#define ADC_CH_COUNT 4u

extern void ADC1_GPIO_Config(void);
extern void ADC1_Mode_Config(void);
extern void ADC1_ReadSnapshot(uint16_t out[ADC_CH_COUNT]);

#endif /* CLOUD_DRONE_REMOTE_ADC_H */
