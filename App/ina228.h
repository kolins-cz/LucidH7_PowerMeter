#ifndef INA228_H
#define INA228_H

#include "stm32h7xx_hal.h"

/*
 * INA228 85-V, 20-bit power/energy/charge monitor.
 * Board wiring: I2C-2, address 0x45 (A0 pin pulled high).
 * Shunt: 200 µΩ, full-scale: ±200 A, ADCRANGE=1.
 */

/* Configure the INA228:
 *   CONFIG     – ADCRANGE=1 (±40.96 mV shunt range)
 *   SHUNT_CAL  – 4000  (ADCRANGE=1 ×4 factor, 200 A FS, 200 µΩ shunt)
 *   ADC_CONFIG – continuous V+I+T, 1052 µs conversion, 64-sample average
 * Returns HAL_OK on success. */
HAL_StatusTypeDef ina228_init(I2C_HandleTypeDef *hi2c);

/* Read bus voltage [V].  Returns 0.0f on I2C error. */
float ina228_read_voltage(I2C_HandleTypeDef *hi2c);

/* Read shunt current [A], signed (negative = reverse flow).
 * Returns 0.0f on I2C error. */
float ina228_read_current(I2C_HandleTypeDef *hi2c);

/* Read shunt voltage [mV], signed.  Use for calibration:
 * actual_R_shunt = measured_mV / known_current_A (in mΩ if mV and A). */
float ina228_read_shunt_mv(I2C_HandleTypeDef *hi2c);

/* Read power from INA228 POWER register [W], signed.
 * Pass the already sign-corrected current so the power sign is applied
 * correctly (the register itself is always positive). */
float ina228_read_power(I2C_HandleTypeDef *hi2c, float current_a);

/* I2C bus scan + MANUFACTURER_ID check.  Writes a human-readable result
 * into buf (max len bytes).  Returns HAL_OK if INA228 responds correctly. */
HAL_StatusTypeDef ina228_diag(I2C_HandleTypeDef *hi2c, char *buf, int len);

#endif /* INA228_H */
