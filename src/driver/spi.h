/*******************************************************************
 * 软件模拟 SPI 驱动头文件（NRF24L01+ 专用）
 * 引脚：PB13 = SCK，PB14 = MISO，PB15 = MOSI（模式 0：CPOL=0, CPHA=0）
 ******************************************************************/
#ifndef CLOUD_DRONE_REMOTE_SPI_H
#define CLOUD_DRONE_REMOTE_SPI_H

#include <stdint.h>

extern void SPI_Config(void);
extern uint8_t SPI_RW(uint8_t dat);

#endif /* CLOUD_DRONE_REMOTE_SPI_H */
