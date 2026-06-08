#include "ina228.h"
#include <stdio.h>
#include <string.h>

/* 7-bit address 0x45, shifted left for HAL (8-bit format) */
#define INA228_ADDR     (0x45u << 1)

/* Register addresses */
#define REG_CONFIG      0x00u
#define REG_ADC_CONFIG  0x01u
#define REG_SHUNT_CAL   0x02u
#define REG_VSHUNT      0x04u
#define REG_VBUS        0x05u
#define REG_POWER       0x08u
#define REG_CURRENT     0x07u

/*
 * CURRENT_LSB = max_current / 2^19 = 200 / 524288 ≈ 3.8147e-4 A/bit
 * VBUS_LSB    = 195.3125e-6 V/bit  (fixed, independent of ADCRANGE)
 */
static const float CURRENT_LSB = 200.0f / 524288.0f;
static const float VBUS_LSB    = 195.3125e-6f;

/* ------------------------------------------------------------------ */
/*  Helpers                                                             */
/* ------------------------------------------------------------------ */

static HAL_StatusTypeDef write_reg16(I2C_HandleTypeDef *hi2c,
                                     uint8_t reg, uint16_t val)
{
    uint8_t buf[3] = { reg, (uint8_t)(val >> 8), (uint8_t)(val & 0xFFu) };
    return HAL_I2C_Master_Transmit(hi2c, INA228_ADDR, buf, 3u, 100u);
}

static HAL_StatusTypeDef read_reg24(I2C_HandleTypeDef *hi2c,
                                    uint8_t reg, uint8_t out[3])
{
    HAL_StatusTypeDef r =
        HAL_I2C_Master_Transmit(hi2c, INA228_ADDR, &reg, 1u, 100u);
    if (r != HAL_OK) return r;
    return HAL_I2C_Master_Receive(hi2c, INA228_ADDR, out, 3u, 100u);
}

/* ------------------------------------------------------------------ */
/*  Public API                                                          */
/* ------------------------------------------------------------------ */

HAL_StatusTypeDef ina228_init(I2C_HandleTypeDef *hi2c)
{
    HAL_StatusTypeDef r;

    /* CONFIG: ADCRANGE=1 (bit 4) — shunt range ±40.96 mV */
    r = write_reg16(hi2c, REG_CONFIG, 0x0010u);
    if (r != HAL_OK) return r;

    /* SHUNT_CAL = 3703 (ADCRANGE=1 requires ×4; 200 A FS; 185.1 µΩ measured shunt)
     * Derivation: 4 × 13107200 × CURRENT_LSB × R_shunt
     *           = 4 × 13107200 × (200/524288) × 185.1e-6 = 3703
     * Verified: Vsh=3.37mV at 18.203A (PSU reference) → R=185.1µΩ        */
    r = write_reg16(hi2c, REG_SHUNT_CAL, 3703u);
    if (r != HAL_OK) return r;

    /* ADC_CONFIG:
     *   bits 15:12 = 0xF  (MODE — continuous bus+shunt+temp)
     *   bits 11:9  = 0b101 (VBUSCT  — 1052 µs)
     *   bits  8:6  = 0b101 (VSHCT   — 1052 µs)
     *   bits  5:3  = 0b100 (VTCT    — 540 µs, temp default)
     *   bits  2:0  = 0b011 (AVG     — 64 samples)
     * = 0xFB63                                                           */
    r = write_reg16(hi2c, REG_ADC_CONFIG, 0xFB63u);
    return r;
}

float ina228_read_voltage(I2C_HandleTypeDef *hi2c)
{
    uint8_t raw[3];
    if (read_reg24(hi2c, REG_VBUS, raw) != HAL_OK) return 0.0f;

    /* 24-bit register; bits 23:4 hold the 20-bit unsigned value */
    uint32_t val = ((uint32_t)raw[0] << 16)
                 | ((uint32_t)raw[1] <<  8)
                 |  (uint32_t)raw[2];
    val >>= 4;
    return (float)(val & 0x000FFFFFu) * VBUS_LSB;
}

float ina228_read_current(I2C_HandleTypeDef *hi2c)
{
    uint8_t raw[3];
    if (read_reg24(hi2c, REG_CURRENT, raw) != HAL_OK) return 0.0f;

    /* 24-bit big-endian register; bits 23:4 are a 20-bit signed value */
    uint32_t raw_u = ((uint32_t)raw[0] << 16)
                   | ((uint32_t)raw[1] <<  8)
                   |  (uint32_t)raw[2];
    raw_u >>= 4;   /* now 20-bit value in bits 19:0 */

    /* Sign-extend from 20 bits to 32 bits */
    int32_t val = (raw_u & 0x80000u)
                ? (int32_t)(raw_u | 0xFFF00000u)
                : (int32_t)raw_u;

    return -(float)val * CURRENT_LSB;  /* negate: shunt polarity is reversed */
}

float ina228_read_shunt_mv(I2C_HandleTypeDef *hi2c)
{
    uint8_t raw[3];
    if (read_reg24(hi2c, REG_VSHUNT, raw) != HAL_OK) return 0.0f;

    /* 24-bit big-endian; bits 23:4 are a 20-bit signed value.
     * ADCRANGE=1: LSB = 78.125 nV/bit */
    uint32_t raw_u = ((uint32_t)raw[0] << 16)
                   | ((uint32_t)raw[1] <<  8)
                   |  (uint32_t)raw[2];
    raw_u >>= 4;
    int32_t val = (raw_u & 0x80000u)
                ? (int32_t)(raw_u | 0xFFF00000u)
                : (int32_t)raw_u;

    /* Convert to mV: 78.125e-9 V/bit × 1e3 = 78.125e-6 mV/bit */
    return -(float)val * 78.125e-6f;  /* negate to match current sign convention */
}

float ina228_read_power(I2C_HandleTypeDef *hi2c, float current_a)
{
    uint8_t raw[3];
    if (read_reg24(hi2c, REG_POWER, raw) != HAL_OK) return 0.0f;

    /* 24-bit unsigned, no bit shift. POWER_LSB = 3.2 × CURRENT_LSB */
    uint32_t val = ((uint32_t)raw[0] << 16)
                 | ((uint32_t)raw[1] <<  8)
                 |  (uint32_t)raw[2];

    float power = (float)val * 3.2f * CURRENT_LSB;

    /* POWER register is always positive; apply sign from current direction */
    return (current_a < 0.0f) ? -power : power;
}

HAL_StatusTypeDef ina228_diag(I2C_HandleTypeDef *hi2c, char *buf, int len)
{
    /* First: scan the whole bus to find what's actually there */
    char found[64] = "I2C scan: ";
    int any = 0;
    for (uint8_t addr = 0x01u; addr <= 0x7Fu; addr++) {
        if (HAL_I2C_IsDeviceReady(hi2c, (uint16_t)(addr << 1), 1, 10) == HAL_OK) {
            char tmp[8];
            snprintf(tmp, sizeof(tmp), "0x%02X ", addr);
            strncat(found, tmp, sizeof(found) - strlen(found) - 1);
            any = 1;
        }
    }
    if (!any) strncat(found, "(none)", sizeof(found) - strlen(found) - 1);

    /* Then: try to read MANUFACTURER_ID from the configured address */
    uint8_t reg = 0x3Eu;
    uint8_t id[2] = {0, 0};
    HAL_StatusTypeDef r;

    r = HAL_I2C_Master_Transmit(hi2c, INA228_ADDR, &reg, 1u, 100u);
    if (r != HAL_OK) {
        snprintf(buf, len,
                 "%s | INA228@0x%02X TX err %d (I2C 0x%08lX)",
                 found, INA228_ADDR >> 1, (int)r, HAL_I2C_GetError(hi2c));
        return r;
    }
    r = HAL_I2C_Master_Receive(hi2c, INA228_ADDR, id, 2u, 100u);
    if (r != HAL_OK) {
        snprintf(buf, len,
                 "%s | INA228@0x%02X RX err %d (I2C 0x%08lX)",
                 found, INA228_ADDR >> 1, (int)r, HAL_I2C_GetError(hi2c));
        return r;
    }
    uint16_t manuf_id = ((uint16_t)id[0] << 8) | id[1];
    snprintf(buf, len,
             "%s | MANUF_ID=0x%04X %s",
             found, manuf_id,
             (manuf_id == 0x5449u) ? "OK" : "WRONG");
    return HAL_OK;
}
