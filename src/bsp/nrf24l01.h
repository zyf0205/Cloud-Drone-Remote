/*******************************************************************
 * NRF24L01+ 无线发送端板级驱动头文件
 *
 * 与飞控端对接红线（严禁单方面修改）：
 *   RF_CH = 1、地址 {0xE1,0xE2,0xE3,0xE4,0xE5}、32 字节载荷、
 *   1Mbps / 0dBm、无自动应答（EN_AA = 0x00）、CRC16。
 ******************************************************************/
#ifndef CLOUD_DRONE_REMOTE_NRF24L01_H
#define CLOUD_DRONE_REMOTE_NRF24L01_H

#include <stdint.h>

#define NRF24L01_TX_OK 0x20u

extern uint8_t NRF24L01_Init(void);       /* 返回 0=正常，1=上电自检失败 */
extern uint8_t NRF24L01_Check(void);      /* 返回 0=在位，1=SPI/模块异常 */
extern void NRF24L01_EnterTxMode(void);
extern uint8_t NRF24L01_TxPacket(const uint8_t *txbuf);

#endif /* CLOUD_DRONE_REMOTE_NRF24L01_H */
