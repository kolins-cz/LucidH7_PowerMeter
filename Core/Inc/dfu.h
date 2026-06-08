#ifndef DFU_H
#define DFU_H

/*
 * Software DFU trigger for STM32H743.
 *
 * Send "bl" over USB CDC → dfu_request_and_reset() is called → MCU resets
 * into the ROM DFU bootloader (0x1FF09800).  After flashing, the firmware
 * boots normally.  State is kept in RTC backup register 3.
 *
 * Typical use:
 *   python flash.py COM50       # sends "bl", waits for DFU, flashes
 *   .\dfu_flash.cmd             # manual: board must already be in DFU mode
 */

/* Call at USER CODE BEGIN 1, before HAL_Init().  Returns immediately if no
 * DFU request is pending; otherwise jumps to bootloader (never returns). */
void dfu_check_and_jump(void);

/* Call from CDC receive callback when "bl" is received.
 * Writes reset reason to RTC backup register and calls NVIC_SystemReset().
 * Safe from interrupt context.  Never returns. */
void dfu_request_and_reset(void);

#endif /* DFU_H */
