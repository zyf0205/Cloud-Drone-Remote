/* 单线程回归，模拟 ADC、EEPROM 与按键初始化。 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "remote.h"
#include "eeprom.h"
#include "delay.h"
#include "key.h"

volatile uint8_t g_boot_fault;
static int failures, waits;

void Key_Init(void) {}
void delay_ms(uint16_t ms) { assert(ms == EEPROM_WRITE_WAIT_MS); waits++; }
uint8_t EEPROM_ReadI16(uint8_t addr, int16_t *value)
{
    *value = addr == ROLL_ADDR_OFFSET ? -25 : 5;
    if (addr == PITCH_ADDR_OFFSET && failures > 0)
    {
        failures--;
        return 1;
    }
    return 0;
}

int main(void)
{
    rc_trim_t trim;
    uint16_t adc[4] = {2000,0,2000,2000};
    uint8_t bytes[32], check = 0;
    const uint8_t expected[] = {
        0xAA,0xAF,3,27, 0x05,0xC3, 0x05,0xE1, 0x03,0xE8, 0x05,0xDC,
        0x03,0xE8, 0x03,0xE8, 0x07,0xD0, 0x03,0xE8
    };

    failures = 3;
    RC_INIT();
    RC_GetTrimSnapshot(&trim);
    assert(g_boot_fault == FAULT_EEPROM && !trim.roll && !trim.pitch);
    g_boot_fault = 0; waits = 0; failures = 2;
    RC_INIT();
    RC_GetTrimSnapshot(&trim);
    assert(!g_boot_fault && waits == 2 && trim.roll == -25 && trim.pitch == 5);
    puts("PASS EEPROM failure, paired reset and retry");

    assert(RC_ToggleAux(RC_AUX_IDX_3) == 2000);
    memset(bytes, 0x55, sizeof(bytes));
    RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(!memcmp(bytes, expected, sizeof(expected)));
    for (int i = 20; i <= 30; i++) assert(!bytes[i]);
    for (int i = 0; i < 31; i++) check += bytes[i];
    assert(bytes[31] == check);
    assert(RC_ToggleAux(RC_AUX_IDX_3) == 1000);
    puts("PASS ADC mapping, trims, AUX, endian order, padding and checksum");

    adc[1] = 4095;
    RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr == 1204);
    for (int i = 0; i < 50; i++) RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr > 1800 && Remote.thr <= 1819);
    adc[1] = 3950;
    for (int i = 0; i < 50; i++) RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr > 1780); /* 略低于 ADC 满量程时，仍能达到飞控解锁阈值。 */
    assert(!RC_TrimIsValid(-1) && !RC_TrimIsValid(255) && RC_TrimIsValid(-250));
    for (int i = 0; i < 60; i++) RC_AdjustTrim(1, 5, &trim);
    assert(trim.pitch == 250 && !RC_AdjustTrim(1, 5, &trim));
    puts("PASS filtering, throttle range and trim limits");
    /* A fresh power-up starts from the measured stick, even after a high sample. */
    adc[1] = 0;
    for (int i = 0; i < 50; ++i) RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr == 1000 && bytes[8] == 0x03 && bytes[9] == 0xE8);
    adc[1] = 4095;
    RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr == 1204);
    g_boot_fault = 0;
    RC_INIT();
    adc[1] = 0;
    RC_UpdateSticksAndBuildFrame(adc, bytes);
    assert(Remote.thr == 1000 && bytes[8] == 0x03 && bytes[9] == 0xE8);
    puts("PASS throttle returns to minimum and reboot clears filter history");
    return 0;
}
