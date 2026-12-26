/*
 * key.h —— 遥控器 8 路按键驱动接口
 *
 * 引脚（输入上拉，未按为高电平，按下为低电平）：
 *   AUX1 = PA15（循环切换模式）  AUX2 = PB11（预留）
 *   AUX3 = PC14（陀螺校准）      AUX4 = PC15（预留）
 *   左微调 = PA6（Roll -5）      右微调 = PA7（Roll +5）
 *   前微调 = PB0（Pitch -5）     后微调 = PB1（Pitch +5）
 */
#ifndef CLOUD_DRONE_REMOTE_KEY_H
#define CLOUD_DRONE_REMOTE_KEY_H

#include <stdint.h>

/* 按键去抖后输出的边沿事件（单次触发，松手后解锁下一次） */
typedef enum
{
    KEY_EVT_NONE = 0,
    KEY_EVT_AUX1,
    KEY_EVT_AUX2,
    KEY_EVT_AUX3,
    KEY_EVT_AUX4,
    KEY_EVT_TRIM_LEFT,
    KEY_EVT_TRIM_RIGHT,
    KEY_EVT_TRIM_FRONT,
    KEY_EVT_TRIM_BACK
} key_event_t;

extern void Key_Init(void);
extern key_event_t Key_Scan(void);

#endif /* CLOUD_DRONE_REMOTE_KEY_H */
