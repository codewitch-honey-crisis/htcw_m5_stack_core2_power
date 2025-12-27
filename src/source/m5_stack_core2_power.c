#include "m5_stack_core2_power.h"
#ifdef ESP_PLATFORM
#include <esp_idf_version.h>
#ifndef LEGACY_I2C
#include <driver/i2c_master.h>
#else
#include <driver/i2c.h>
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <inttypes.h>
#include <soc/gpio_sig_map.h>
#include <esp_sleep.h>
#include <stdint.h>
#include <string.h>
#endif

#define SLEEP_MSEC(us) (((uint64_t)us) * 1000L)
#define SLEEP_SEC(us) (((uint64_t)us) * 1000000L)
#define SLEEP_MIN(us) (((uint64_t)us) * 60L * 1000000L)
#define SLEEP_HR(us) (((uint64_t)us) * 60L * 60L * 1000000L)

#define AXP_ADDR 0X34

#define PowerOff(x) SetSleep(x)

static void Write1Byte(uint8_t Addr, uint8_t Data);
static uint8_t Read8bit(uint8_t Addr);
static uint16_t Read12Bit(uint8_t Addr);
static uint16_t Read13Bit(uint8_t Addr);
//static uint16_t Read16bit(uint8_t Addr);
static uint32_t Read24bit(uint8_t Addr);
static uint32_t Read32bit(uint8_t Addr);
static void ReadBuff(uint8_t Addr, uint8_t Size, uint8_t *Buff);

static uint8_t calc_voltage_data(uint16_t value, uint16_t maxv, uint16_t minv,
                                 uint16_t step) {
    uint8_t data = 0;
    if (value > maxv) value = maxv;
    if (value > minv) data = (value - minv) / step;
    return data;
}

#ifndef LEGACY_I2C
static i2c_master_bus_handle_t bus_handle = NULL;
static i2c_master_dev_handle_t dev_handle = NULL;
#else
static i2c_port_t bus_handle;
#endif


void m5_stack_core2_power_init(bool init_i2c) {
    if(init_i2c) {
#ifndef LEGACY_I2C
        if(bus_handle==NULL) {
            i2c_master_bus_config_t i2c_mst_config;
            memset(&i2c_mst_config,0,sizeof(i2c_mst_config));
            i2c_mst_config.clk_source = I2C_CLK_SRC_DEFAULT;
            i2c_mst_config.i2c_port = I2C_NUM_0;
            i2c_mst_config.scl_io_num = (gpio_num_t)22;
            i2c_mst_config.sda_io_num = (gpio_num_t)21;
            i2c_mst_config.glitch_ignore_cnt = 7;
            i2c_mst_config.flags.enable_internal_pullup = true;

            i2c_new_master_bus(&i2c_mst_config, &bus_handle);
        }
#else
        i2c_config_t cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.mode = I2C_MODE_MASTER;
        cfg.sda_io_num = (int)21;
        cfg.scl_io_num = (int)22;
        cfg.sda_pullup_en = true;
        cfg.scl_pullup_en = true;
        cfg.master.clk_speed = 400 * 1000;
        bus_handle = I2C_NUM_0;
        esp_err_t res = i2c_param_config(bus_handle, &cfg);
        if (res != ESP_OK) {
            return;
        }
        res = i2c_driver_install(bus_handle, cfg.mode, 0, 0, 0);
        if (res != ESP_OK) {
            return;
        }
#endif
    }
#ifndef LEGACY_I2C
    if(bus_handle==NULL) {
        i2c_master_get_bus_handle(I2C_NUM_0,&bus_handle);
    }
    if(dev_handle!=NULL) {
        return;
    }
    i2c_device_config_t dev_cfg;
    memset(&dev_cfg,0,sizeof(dev_cfg));
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = 0x34;
    dev_cfg.scl_speed_hz = 400*1000;
    if(ESP_OK!=i2c_master_bus_add_device(bus_handle, &dev_cfg, &dev_handle)) {
        return;
    }
#else
    bus_handle = I2C_NUM_0;
#endif    
    // m5_stack_core2_power 30H
    Write1Byte(0x30, (Read8bit(0x30) & 0x04) | 0X02);

    // m5_stack_core2_power GPIO1:OD OUTPUT
    Write1Byte(0x92, Read8bit(0x92) & 0xf8);

    // m5_stack_core2_power GPIO2:OD OUTPUT
    Write1Byte(0x93, Read8bit(0x93) & 0xf8);

    // m5_stack_core2_power RTC CHG
    Write1Byte(0x35, (Read8bit(0x35) & 0x1c) | 0xa2);

    m5_stack_core2_power_mcu_voltage(3.350);

    m5_stack_core2_power_lcd_voltage(2.800);

    m5_stack_core2_power_ldo_voltage(2, 3.300);  // Periph power voltage preset (LCD_logic, SD card)

    m5_stack_core2_power_ldo_voltage(3, 2.000);  // Vibrator power voltage preset

    m5_stack_core2_power_ldo_enable(2, true);
    m5_stack_core2_power_dcd3_enable(true);  // LCD backlight
    m5_stack_core2_power_power_led_enable(true);

    m5_stack_core2_power_charge_current(CURRENT_100MA);
    // SetAxpPriphPower(1);
    // Serial.printf("axp: lcd_logic and sdcard power enabled\n\n");

    // pinMode(39, INPUT_PULLUP);

    // m5_stack_core2_power GPIO4
    Write1Byte(0X95, (Read8bit(0x95) & 0x72) | 0X84);

    Write1Byte(0X36, 0X4C);

    Write1Byte(0x82, 0xff);

    m5_stack_core2_power_lcd_reset_enable(0);
    vTaskDelay(pdMS_TO_TICKS(100));
    m5_stack_core2_power_lcd_reset_enable(1);
    vTaskDelay(pdMS_TO_TICKS(100));
    // I2C_WriteByteDataAt(0X15,0XFE,0XFF);
    // set peripherals power on
    m5_stack_core2_power_set_peripheral_power(true);

    // axp: check v-bus status
    if (Read8bit(0x00) & 0x08) {
        Write1Byte(0x30, Read8bit(0x30) | 0x80);
        // if v-bus can use, disable M-Bus 5V output to input
        m5_stack_core2_power_bus_external_power_enable(1);
    } else {
        // if not, enable M-Bus 5V output
        m5_stack_core2_power_bus_external_power_enable(0);
    }
    // speaker_enable(true);
}
void m5_stack_core2_power_set_peripheral_power(bool value) {
    if (!value)
        Write1Byte(0x10, Read8bit(0x10) & 0XFB);
    else if (value)
        Write1Byte(0x10, Read8bit(0x10) | 0X04);
    // uint8_t data;
    // Set EXTEN to enable 5v boost
}
static void Write1Byte(uint8_t Addr, uint8_t Data) {
#ifndef LEGACY_I2C
    uint8_t buf[] = {Addr,Data};
    i2c_master_transmit(dev_handle,buf,sizeof(buf),-1);
#else
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, 1);
    i2c_master_write_byte(handle, Addr, true);
    i2c_master_write_byte(handle, Data, true);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(handle);
#endif
}

static uint8_t Read8bit(uint8_t Addr) {
#ifndef LEGACY_I2C
    uint8_t res;
    i2c_master_transmit_receive(dev_handle,&Addr,1,&res,1,1000);
    return res;
#else
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, Addr, true);
    // i2c_master_stop(handle);
    uint8_t res;
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (0x34 << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(handle, &res, I2C_MASTER_NACK);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(handle);
    return res;
#endif
}

static uint16_t Read12Bit(uint8_t Addr) {
    uint16_t Data = 0;
    uint8_t buf[2];
    ReadBuff(Addr, 2, buf);
    Data = ((buf[0] << 4) + buf[1]);  //
    return Data;
}

static uint16_t Read13Bit(uint8_t Addr) {
    uint16_t Data = 0;
    uint8_t buf[2];
    ReadBuff(Addr, 2, buf);
    Data = ((buf[0] << 5) + buf[1]);  //
    return Data;
}

// static uint16_t Read16bit(uint8_t Addr) {
//     uint8_t res[2];
// #ifndef LEGACY_I2C
//     i2c_master_transmit_receive(dev_handle,&Addr,1,res,sizeof(res),1000);
// #else
//     i2c_cmd_handle_t handle = i2c_cmd_link_create();
//     i2c_master_start(handle);
//     i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, true);
//     i2c_master_write_byte(handle, Addr, true);
//     i2c_master_start(handle);
//     i2c_master_write_byte(handle, (0x34 << 1) | I2C_MASTER_READ, true);
//     i2c_master_read(handle, res, sizeof(res), I2C_MASTER_NACK);
//     i2c_master_stop(handle);
//     i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
//     i2c_cmd_link_delete(handle);
// #endif
//     uint16_t res16 = 0;
//     for (int i = 0; i < 2; ++i) {
//         res16 <<= 8;
//         res16 |= res[i];
//     }
//     return res16;
// }

static uint32_t Read24bit(uint8_t Addr) {
    uint8_t res[3];
#ifndef LEGACY_I2C
    i2c_master_transmit_receive(dev_handle,&Addr,1,res,sizeof(res),1000);
#else
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, Addr, true);
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (0x34 << 1) | I2C_MASTER_READ, true);
    i2c_master_read(handle, res, sizeof(res), I2C_MASTER_NACK);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(handle);
#endif
    uint32_t res32 = 0;
    for (int i = 0; i < 3; ++i) {
        res32 <<= 8;
        res32 |= res[i];
    }
    return res32;
}

static uint32_t Read32bit(uint8_t Addr) {
    uint8_t res[4];
#ifndef LEGACY_I2C
    i2c_master_transmit_receive(dev_handle,&Addr,1,res,sizeof(res),1000);
#else
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, Addr, true);
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (0x34 << 1) | I2C_MASTER_READ, true);
    i2c_master_read(handle, res, sizeof(res), I2C_MASTER_NACK);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(handle);
#endif
    uint32_t res32 = 0;
    for (int i = 0; i < 4; ++i) {
        res32 <<= 8;
        res32 |= res[i];
    }
    return res32;
}

static void ReadBuff(uint8_t Addr, uint8_t Size, uint8_t *Buff) {
#ifndef LEGACY_I2C
    i2c_master_transmit_receive(dev_handle,&Addr,1,Buff,Size,1000);
#else
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, 0x34 << 1 | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, Addr, true);
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (0x34 << 1) | I2C_MASTER_READ, true);
    i2c_master_read(handle, Buff, Size, I2C_MASTER_NACK);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(bus_handle, handle, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(handle);
#endif
}

void m5_stack_core2_power_lcd_dim(float value) {
    uint8_t brightness = value * 12;
    if (brightness > 12) {
        brightness = 12;
    }
    uint8_t buf = Read8bit(0x28);
    Write1Byte(0x28, ((buf & 0x0f) | (brightness << 4)));
}

bool m5_stack_core2_power_battery_state() {
    if (Read8bit(0x01) | 0x20) {
        return true;
    }
    return false;
}
//---------coulombcounter_from_here---------
// enable: void EnableCoulombcounter(void);
// disable: void DisableCOulombcounter(void);
// stop: void StopCoulombcounter(void);
// clear: void ClearCoulombcounter(void);
// get charge data: uint32_t GetCoulombchargeData(void);
// get discharge data: uint32_t GetCoulombdischargeData(void);
// get coulomb val affter calculation: float GetCoulombData(void);
//------------------------------------------
void m5_stack_core2_power_coulomb_counter_enable(bool value) {
    Write1Byte(0xB8, value ? 0x80 : 0x00);
}

void m5_stack_core2_power_coulomb_counter_stop(void) { Write1Byte(0xB8, 0xC0); }

void m5_stack_core2_power_coulomb_counter_clear(void) { Write1Byte(0xB8, 0xA0); }

uint32_t m5_stack_core2_power_coulomb_charge(void) { return Read32bit(0xB0); }

uint32_t m5_stack_core2_power_coulomb_discharge(void) { return Read32bit(0xB4); }

float m5_stack_core2_power_coulomb(void) {
    uint32_t coin = 0;
    uint32_t coout = 0;

    coin = m5_stack_core2_power_coulomb_charge();
    coout = m5_stack_core2_power_coulomb_discharge();

    // c = 65536 * current_LSB * (coin - coout) / 3600 / ADC rate
    // Adc rate can be read from 84H ,change this variable if you change the ADC reate
    float ccc = 65536 * 0.5 * (int32_t)(coin - coout) / 3600.0 / 25.0;
    return ccc;
}

// Cut all power, except for LDO1 (RTC)
void m5_stack_core2_power_power_off(void) { Write1Byte(0x32, Read8bit(0x32) | 0b10000000); }

void m5_stack_core2_power_adc_enable(bool value) {
    // Enable / Disable all ADCs
    Write1Byte(0x82, value ? 0xff : 0x00);
}

void m5_stack_core2_power_prepare_sleep(void) {
    // Disable ADCs
    m5_stack_core2_power_adc_enable(false);

    // Turn LED off
    m5_stack_core2_power_power_led_enable(false);

    // Turn LCD backlight off
    m5_stack_core2_power_dcd3_enable(false);
}

// Get current battery level
float m5_stack_core2_power_battery_level(void) {
    const float batVoltage = m5_stack_core2_power_battery_voltage();
    const float batPercentage =
        (batVoltage < 3.248088) ? (0) : (batVoltage - 3.120712) * 100;
    return (batPercentage <= 100) ? batPercentage : 100;
}

void m5_stack_core2_power_restore_from_light_sleep(void) {
    // Turn LCD backlight on
    m5_stack_core2_power_dcd3_enable(true);

    // Turn LED on
    m5_stack_core2_power_power_led_enable(true);

    // Enable ADCs
    m5_stack_core2_power_adc_enable(true);
}

uint8_t m5_stack_core2_power_warning_level_raw(void) {
    return Read8bit(0x47) & 0x1;
    /*bus_handle.beginTransmission(0x34);
    bus_handle.write(0x47);
    bus_handle.endTransmission();
    bus_handle.requestFrom(0x34, 1);
    uint8_t buf = bus_handle.read();
    return (buf & 0x01);*/
}

// -- sleep
void m5_stack_core2_power_deep_sleep(uint64_t time_in_us) {
    m5_stack_core2_power_prepare_sleep();

    if (time_in_us > 0) {
        esp_sleep_enable_timer_wakeup(time_in_us);
    } else {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }
    (time_in_us == 0) ? esp_deep_sleep_start() : esp_deep_sleep(time_in_us);

    // Never reached - after deep sleep ESP32 restarts
}

void m5_stack_core2_power_light_sleep(uint64_t time_in_us) {
    m5_stack_core2_power_prepare_sleep();

    if (time_in_us > 0) {
        esp_sleep_enable_timer_wakeup(time_in_us);
    } else {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }
    esp_light_sleep_start();

    m5_stack_core2_power_restore_from_light_sleep();
}

uint8_t m5_stack_core2_power_warning_level(void) { return Read8bit(0x47) & 0x01; }

float m5_stack_core2_power_battery_voltage() {
    float ADCLSB = 1.1 / 1000.0;
    uint16_t ReData = Read12Bit(0x78);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_battery_current() {
    float ADCLSB = 0.5;
    uint16_t CurrentIn = Read13Bit(0x7A);
    uint16_t CurrentOut = Read13Bit(0x7C);
    return (CurrentIn - CurrentOut) * ADCLSB;
}

float m5_stack_core2_power_vin_voltage() {
    float ADCLSB = 1.7 / 1000.0;
    uint16_t ReData = Read12Bit(0x56);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_vin_current() {
    float ADCLSB = 0.625;
    uint16_t ReData = Read12Bit(0x58);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_vbus_voltage() {
    float ADCLSB = 1.7 / 1000.0;
    uint16_t ReData = Read12Bit(0x5A);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_vbus_current() {
    float ADCLSB = 0.375;
    uint16_t ReData = Read12Bit(0x5C);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_temperature() {
    float ADCLSB = 0.1;
    const float OFFSET_DEG_C = -144.7;
    uint16_t ReData = Read12Bit(0x5E);
    return OFFSET_DEG_C + ReData * ADCLSB;
}

float m5_stack_core2_power_battery_power() {
    float VoltageLSB = 1.1;
    float CurrentLCS = 0.5;
    uint32_t ReData = Read24bit(0x70);
    return VoltageLSB * CurrentLCS * ReData / 1000.0;
}

float m5_stack_core2_power_battery_charge_current() {
    float ADCLSB = 0.5;
    uint16_t ReData = Read12Bit(0x7A);
    return ReData * ADCLSB;
}
float m5_stack_core2_power_aps_voltage() {
    float ADCLSB = 1.4 / 1000.0;
    uint16_t ReData = Read12Bit(0x7E);
    return ReData * ADCLSB;
}

float m5_stack_core2_power_battery_coulomb_input() {
    uint32_t ReData = Read32bit(0xB0);
    return ReData * 65536 * 0.5 / 3600 / 25.0;
}

float m5_stack_core2_power_battery_coulomb_output() {
    uint32_t ReData = Read32bit(0xB4);
    return ReData * 65536 * 0.5 / 3600 / 25.0;
}

void m5_stack_core2_power_set_coulomb_clear() { Write1Byte(0xB8, 0x20); }

void m5_stack_core2_power_ldo2_enable(bool value) {
    uint8_t buf = Read8bit(0x12);
    if (value)
        buf = (1 << 2) | buf;
    else
        buf = ~(1 << 2) & buf;
    Write1Byte(0x12, buf);
}

void m5_stack_core2_power_dcd3_enable(bool State) {
    uint8_t buf = Read8bit(0x12);
    if (State == true)
        buf = (1 << 1) | buf;
    else
        buf = ~(1 << 1) & buf;
    Write1Byte(0x12, buf);
}

uint8_t m5_stack_core2_power_state() { return Read8bit(0x00); }
bool m5_stack_core2_power_ac_in() { return (Read8bit(0x00) & 0x80) ? true : false; }
bool m5_stack_core2_power_charging() { return (Read8bit(0x00) & 0x04) ? true : false; }
bool m5_stack_core2_power_vbus() { return (Read8bit(0x00) & 0x20) ? true : false; }

void m5_stack_core2_power_ldo_voltage(uint8_t number, float voltage) {
    uint16_t value = voltage * 1000;
    // value = (value > 3300) ? 15 : (value / 100) - 18;
    value = calc_voltage_data(value, 3300, 1800, 100) & 0x0F;
    switch (number) {
        // uint8_t reg, data;
        case 2:
            Write1Byte(0x28, (Read8bit(0x28) & 0X0F) | (value << 4));
            break;
        case 3:
            Write1Byte(0x28, (Read8bit(0x28) & 0XF0) | value);
            break;
    }
}

void m5_stack_core2_power_dc_voltage(uint8_t number, float voltage) {
    uint8_t addr;
    uint16_t value = voltage * 1000;
    if (number > 2) return;
    // value = (value < 700) ? 0 : (value - 700) / 25;
    switch (number) {
        case 1:
            addr = 0x25;
            value = calc_voltage_data(value, 2275, 700, 25) & 0x3f;
            break;
        case 2:
            addr = 0x27;
            value = calc_voltage_data(value, 3500, 700, 25) & 0x7f;
            break;
        default: // 0
            addr = 0x26;
            value = calc_voltage_data(value, 3500, 700, 25) & 0x7f;
            break;
        
    }
    Write1Byte(addr, (Read8bit(addr) & 0X80) | (value & 0X7F));
}

void m5_stack_core2_power_mcu_voltage(float voltage) {
    if (voltage >= 3.000 && voltage <= 3.400) {
        m5_stack_core2_power_dc_voltage(0, voltage);
    }
}
void m5_stack_core2_power_lcd_voltage(float voltage) {
    if (voltage >= 2.500 && voltage <= 3.300) {
        m5_stack_core2_power_dc_voltage(2, voltage);
    }
}

void m5_stack_core2_power_ldo_enable(uint8_t number, bool state) {
    uint8_t mark = 0x01;
    if ((number < 2) || (number > 3)) return;

    mark <<= number;
    if (state) {
        Write1Byte(0x12, (Read8bit(0x12) | mark));
    } else {
        Write1Byte(0x12, (Read8bit(0x12) & (~mark)));
    }
}

void m5_stack_core2_power_lcd_reset_enable(bool state) {
    uint8_t reg_addr = 0x96;
    uint8_t gpio_bit = 0x02;
    uint8_t data;
    data = Read8bit(reg_addr);

    if (state) {
        data |= gpio_bit;
    } else {
        data &= ~gpio_bit;
    }

    Write1Byte(reg_addr, data);
}

// Select source for BUS_5V
// 0 : use internal boost
// 1 : powered externally
void m5_stack_core2_power_bus_external_power_enable(bool value) {
    uint8_t data;
    if (!value) {
        // Set GPIO to 3.3V (LDO OUTPUT mode)
        data = Read8bit(0x91);
        Write1Byte(0x91, (data & 0x0F) | 0xF0);
        // Set GPIO0 to LDO OUTPUT, pullup N_VBUSEN to disable VBUS supply from BUS_5V
        data = Read8bit(0x90);
        Write1Byte(0x90, (data & 0xF8) | 0x02);
        // Set EXTEN to enable 5v boost
        data = Read8bit(0x10);
        Write1Byte(0x10, data | 0x04);
    } else {
        // Set EXTEN to disable 5v boost
        data = Read8bit(0x10);
        Write1Byte(0x10, data & ~0x04);
        // Set GPIO0 to float, using enternal pulldown resistor to enable VBUS supply from BUS_5V
        data = Read8bit(0x90);
        Write1Byte(0x90, (data & 0xF8) | 0x07);
    }
}

void m5_stack_core2_power_power_led_enable(bool value) {
    uint8_t reg_addr = 0x94;
    uint8_t data;
    data = Read8bit(reg_addr);

    if (value) {
        data = data & 0XFD;
    } else {
        data |= 0X02;
    }

    Write1Byte(reg_addr, data);
}

// set led state(GPIO high active,set 1 to enable amplifier)
void m5_stack_core2_power_speaker_enable(bool value) {
    uint8_t reg_addr = 0x94;
    uint8_t gpio_bit = 0x04;
    uint8_t data;
    data = Read8bit(reg_addr);

    if (value) {
        data |= gpio_bit;
    } else {
        data &= ~gpio_bit;
    }

    Write1Byte(reg_addr, data);
}

void m5_stack_core2_power_charge_current(m5_stack_core2_power_charge_current_t value) {
    uint8_t data = Read8bit(0x33);
    data &= 0xf0;
    data = data | (((int)value) & 0x0f);
    Write1Byte(0x33, data);
}

