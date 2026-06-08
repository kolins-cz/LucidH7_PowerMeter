#include "dfu.h"
#include "stm32h7xx_hal.h"

/*
 * Software DFU trigger — modelled on Betaflight (persistent.c / system_stm32h7xx.c).
 *
 * State is persisted in RTC backup register 3, which survives soft resets.
 * Values mirror Betaflight's PERSISTENT_OBJECT_RESET_REASON semantics.
 *
 * Boot sequence after a "bl" command:
 *   1. dfu_request_and_reset()  writes RESET_BOOTLOADER_REQUEST, resets immediately.
 *   2. dfu_check_and_jump()     sees REQUEST → writes RESET_BOOTLOADER_POST,
 *                               jumps to ROM bootloader (0x1FF09800, AN2606).
 *   3. After flashing, bootloader runs firmware again.
 *      dfu_check_and_jump()     sees POST → writes RESET_FORCED, resets again.
 *      (The ROM bootloader leaves SysTick in a broken state; this extra reset
 *      normalises the system before any HAL code runs.)
 *   4. dfu_check_and_jump()     sees FORCED → clears flag, returns normally.
 */

#define DFU_BKP_REG              3u   /* RTC backup register index */

#define RESET_NONE               0u
#define RESET_BOOTLOADER_REQUEST 1u
/* Values 2 and 4 were used by a previous multi-stage implementation;
 * kept here so existing boards with stale BKP state boot cleanly. */
#define RESET_BOOTLOADER_POST    2u
#define RESET_FORCED             4u

#define SYSMEMBOOT_VECTOR_TABLE  ((const uint32_t *)0x1FF09800UL)  /* AN2606, STM32H743 */

/* RTC backup registers are a flat array starting at BKP0R — RM0433 §44 */
#define RTC_BKP_BASE  ((volatile uint32_t *)(&RTC->BKP0R))

static void bkp_enable(void)
{
    HAL_PWR_EnableBkUpAccess();
}

static uint32_t bkp_read(void)
{
    return RTC_BKP_BASE[DFU_BKP_REG];
}

static void bkp_write(uint32_t value)
{
    RTC_BKP_BASE[DFU_BKP_REG] = value;
}

static void jump_to_bootloader(void)
{
    __HAL_RCC_SYSCFG_CLK_ENABLE();  /* required by ROM bootloader on H7 */

    uint32_t bootStack              = SYSMEMBOOT_VECTOR_TABLE[0];
    void    (*SysMemBootJump)(void) = (void (*)(void))SYSMEMBOOT_VECTOR_TABLE[1];

    __set_MSP(bootStack);
    SysMemBootJump();
    while (1) {}
}

void dfu_check_and_jump(void)
{
    bkp_enable();

    switch (bkp_read()) {
    case RESET_BOOTLOADER_REQUEST:
        /* Clear flag BEFORE jumping so a power-cycle during DFU = normal boot.
         * (Old code wrote RESET_BOOTLOADER_POST first, which could leave the
         * board permanently stuck in the ROM bootloader if DFU failed.) */
        bkp_write(RESET_NONE);
        jump_to_bootloader();   /* never returns */
        break;

    case RESET_BOOTLOADER_POST:
    case RESET_FORCED:
        /* Residual state from a previous firmware version — clear and continue. */
        bkp_write(RESET_NONE);
        break;

    default:
        break;
    }
}

void dfu_request_and_reset(void)
{
    bkp_enable();
    bkp_write(RESET_BOOTLOADER_REQUEST);
    __disable_irq();
    NVIC_SystemReset();
}

