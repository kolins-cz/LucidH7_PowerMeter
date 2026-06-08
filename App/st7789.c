#include "st7789.h"
#include "main.h"   /* lcd_cs/dc/rst pin macros, hspi3 extern */

/* ST7789 display RAM offsets for this 76x284 panel (from ESPHome yaml) */
#define LCD_X_OFFSET  18u
#define LCD_Y_OFFSET  82u

extern SPI_HandleTypeDef hspi3;

/* ------------------------------------------------------------------ */
/*  Low-level helpers                                                   */
/* ------------------------------------------------------------------ */

static inline void cs_low(void)  { HAL_GPIO_WritePin(lcd_cs_GPIO_Port, lcd_cs_Pin, GPIO_PIN_RESET); }
static inline void cs_high(void) { HAL_GPIO_WritePin(lcd_cs_GPIO_Port, lcd_cs_Pin, GPIO_PIN_SET);   }
static inline void dc_low(void)  { HAL_GPIO_WritePin(lcd_dc_GPIO_Port, lcd_dc_Pin, GPIO_PIN_RESET); }
static inline void dc_high(void) { HAL_GPIO_WritePin(lcd_dc_GPIO_Port, lcd_dc_Pin, GPIO_PIN_SET);   }

static void send_cmd(uint8_t cmd)
{
    cs_low();
    dc_low();
    HAL_SPI_Transmit(&hspi3, &cmd, 1, HAL_MAX_DELAY);
    cs_high();
}

static void send_data(const uint8_t *data, uint16_t len)
{
    cs_low();
    dc_high();
    HAL_SPI_Transmit(&hspi3, (uint8_t *)data, len, HAL_MAX_DELAY);
    cs_high();
}

static void send_byte(uint8_t b) { send_data(&b, 1); }

/* ------------------------------------------------------------------ */
/*  Public API                                                          */
/* ------------------------------------------------------------------ */

void st7789_init(void)
{
    /* Hardware reset */
    HAL_GPIO_WritePin(lcd_rst_GPIO_Port, lcd_rst_Pin, GPIO_PIN_RESET);
    HAL_Delay(15);
    HAL_GPIO_WritePin(lcd_rst_GPIO_Port, lcd_rst_Pin, GPIO_PIN_SET);
    HAL_Delay(120);

    send_cmd(0x01);          /* SWRESET */
    HAL_Delay(150);
    send_cmd(0x11);          /* SLPOUT */
    HAL_Delay(10);

    send_cmd(0x3A);          /* COLMOD — 16-bit RGB565 */
    send_byte(0x55);

    send_cmd(0x36);          /* MADCTL — MX=1 MV=1 → 90° landscape */
    send_byte(0x60);

    /* Inversion off (invert_colors: false in yaml) */
    send_cmd(0x20);          /* INVOFF */

    send_cmd(0x29);          /* DISPON */
    HAL_Delay(10);
}

void st7789_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    /* Apply panel RAM offsets */
    uint16_t x1 = (uint16_t)(area->x1 + LCD_X_OFFSET);
    uint16_t x2 = (uint16_t)(area->x2 + LCD_X_OFFSET);
    uint16_t y1 = (uint16_t)(area->y1 + LCD_Y_OFFSET);
    uint16_t y2 = (uint16_t)(area->y2 + LCD_Y_OFFSET);

    /* CASET */
    uint8_t caset[4] = { (uint8_t)(x1 >> 8), (uint8_t)x1,
                         (uint8_t)(x2 >> 8), (uint8_t)x2 };
    send_cmd(0x2A);
    send_data(caset, 4);

    /* RASET */
    uint8_t raset[4] = { (uint8_t)(y1 >> 8), (uint8_t)y1,
                         (uint8_t)(y2 >> 8), (uint8_t)y2 };
    send_cmd(0x2B);
    send_data(raset, 4);

    /* RAMWR — pixel data (LVGL has already byte-swapped to big-endian) */
    uint32_t num_bytes = (uint32_t)(area->x2 - area->x1 + 1)
                       * (uint32_t)(area->y2 - area->y1 + 1)
                       * 2u;

    send_cmd(0x2C);
    cs_low();
    dc_high();
    /* HAL size is uint16_t; our display is 284x76 = 43 232 bytes max, fits */
    HAL_SPI_Transmit(&hspi3, px_map, (uint16_t)num_bytes, HAL_MAX_DELAY);
    cs_high();

    lv_display_flush_ready(disp);
}
