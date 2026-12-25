/*******************************************************************
 * 软件模拟 I2C 驱动头文件（挂载 AT24C02 EEPROM）
 * 引脚：PB6 = SCL，PB7 = SDA（开漏输出，外部上拉电阻）
 ******************************************************************/
#ifndef CLOUD_DRONE_REMOTE_I2C_H
#define CLOUD_DRONE_REMOTE_I2C_H

#include <stdint.h>

/* 返回值约定：0 表示成功，1 表示失败 */
extern void IIC_Init(void);
extern int8_t IIC_Write_Bytes(uint8_t addr, uint8_t reg, const uint8_t *data, uint8_t len);
extern int8_t IIC_Read_Bytes(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t len);

#endif /* CLOUD_DRONE_REMOTE_I2C_H */
