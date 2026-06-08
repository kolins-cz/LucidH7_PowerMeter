#ifndef ST7789_H
#define ST7789_H

#include "stm32h7xx_hal.h"
#include "lvgl.h"

/**
 * Initialise the ST7789 panel.
 * Performs hardware reset via lcd_rst, sends the full init sequence,
 * ends with DISPON.  Call once before lv_init().
 */
void st7789_init(void);

/**
 * LVGL v9 flush callback.
 * Registered with lv_display_set_flush_cb().
 * Transfers px_map (already RGB565-swapped by LVGL) to the display
 * window described by area (physical coordinates, offsets applied here).
 */
void st7789_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map);

#endif /* ST7789_H */
