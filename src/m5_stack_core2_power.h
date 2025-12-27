// copyright (c) 2025 by honey the codewitch
// derived from M5Stack code:
/*
MIT License

Copyright (c) 2020 M5Stack

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
#ifndef M5_STACK_CORE2_POWER_H
#define M5_STACK_CORE2_POWER_H
#ifdef ESP_PLATFORM
#include <stdbool.h>
#include <stdint.h>
#else
  #error "This driver requires an M5Stack Core2"
#endif

#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    CURRENT_100MA = 0,
    CURRENT_190MA,
    CURRENT_280MA,
    CURRENT_360MA,
    CURRENT_450MA,
    CURRENT_550MA,
    CURRENT_630MA,
    CURRENT_700MA,
    CURRENT_780MA,
    CURRENT_880MA,
    CURRENT_960MA,
    CURRENT_1000MA,
    CURRENT_1080MA,
    CURRENT_1160MA,
    CURRENT_1240MA,
    CURRENT_1320MA,
} m5_stack_core2_power_charge_current_t;

void m5_stack_core2_power_init(bool init_i2c);
void m5_stack_core2_power_lcd_dim(float brightness);
bool m5_stack_core2_power_battery_state();
void m5_stack_core2_power_coulomb_counter_enable(bool value);
void m5_stack_core2_power_coulomb_counter_stop(void);
void m5_stack_core2_power_coulomb_counter_clear(void);
uint32_t m5_stack_core2_power_coulomb_charge(void);
uint32_t m5_stack_core2_power_coulomb_discharge(void);
float m5_stack_core2_power_coulomb(void);
float m5_stack_core2_power_battery_level(void);
void m5_stack_core2_power_power_off(void);
void m5_stack_core2_power_adc_enable(bool state);
void m5_stack_core2_power_prepare_sleep(void);
void m5_stack_core2_power_restore_from_light_sleep(void);
void m5_stack_core2_power_deep_sleep(uint64_t time_in_us);
void m5_stack_core2_power_light_sleep(uint64_t time_in_us);
uint8_t m5_stack_core2_power_warning_level_raw(void);
float m5_stack_core2_power_battery_voltage();
float m5_stack_core2_power_battery_current();
float m5_stack_core2_power_vin_voltage();
float m5_stack_core2_power_vin_current();
float m5_stack_core2_power_vbus_voltage();
float m5_stack_core2_power_vbus_current();
float m5_stack_core2_power_temperature();
float m5_stack_core2_power_battery_power();
float m5_stack_core2_power_battery_charge_current();
float m5_stack_core2_power_aps_voltage();
float m5_stack_core2_power_battery_coulomb_input();
float m5_stack_core2_power_battery_coulomb_output();
uint8_t m5_stack_core2_power_warning_level(void);
void m5_stack_core2_power_set_coulomb_clear();
void m5_stack_core2_power_ldo2_enable(bool State);
void m5_stack_core2_power_dcd3_enable(bool State);
uint8_t m5_stack_core2_power_state();
bool m5_stack_core2_power_ac_in();
bool m5_stack_core2_power_charging();
bool m5_stack_core2_power_vbus();
void m5_stack_core2_power_ldo_voltage(uint8_t number, float voltage);
void m5_stack_core2_power_dc_voltage(uint8_t number, float voltage);
void m5_stack_core2_power_mcu_voltage(float voltage);
void m5_stack_core2_power_lcd_voltage(float voltage);
void m5_stack_core2_power_ldo_enable(uint8_t number, bool value);
void m5_stack_core2_power_lcd_reset_enable(bool value);
void m5_stack_core2_power_bus_external_power_enable(bool value);
void m5_stack_core2_power_power_led_enable(bool value);
void m5_stack_core2_power_speaker_enable(bool value);
void m5_stack_core2_power_charge_current(m5_stack_core2_power_charge_current_t value);
void m5_stack_core2_power_set_peripheral_power(bool value);
#ifdef __cplusplus
}
#endif

#endif // M5_STACK_CORE2_POWER