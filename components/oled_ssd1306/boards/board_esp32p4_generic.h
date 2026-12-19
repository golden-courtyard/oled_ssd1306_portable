/**
 * @file board_esp32p4_generic.h
 * @brief Generic ESP32-P4 board template.  Fill in the TODO values from your
 *        board schematic before using on hardware.
 *
 * Notes:
 *  - v1 uses the high-performance I2C controller only (I2C_NUM_0 / I2C_NUM_1);
 *    the ESP32-P4 LP I2C controller is intentionally not supported yet.
 *  - No specific ESP32-P4 board was available in the source repository, so all
 *    pin assignments are intentionally left unset (-1).
 */
#ifndef BOARD_ESP32P4_GENERIC_H
#define BOARD_ESP32P4_GENERIC_H

#define BOARD_OLED_I2C_PORT 0            /* recommended: 0 (HP I2C_NUM_0; not LP I2C) */
#define BOARD_OLED_SCL_GPIO (-1)         /* TODO: from schematic (no universal recommended value) */
#define BOARD_OLED_SDA_GPIO (-1)         /* TODO: from schematic (no universal recommended value) */
#define BOARD_OLED_I2C_SPEED_HZ 400000u  /* recommended: 400 kHz (slowest device on shared bus) */
#define BOARD_OLED_I2C_ADDR_7BIT 0x3Cu   /* recommended: 0x3C (0x3D alternative); TODO verify */
#define BOARD_OLED_WIDTH 128u            /* recommended: actual panel width (128 for 0.96") */
#define BOARD_OLED_HEIGHT 64u            /* recommended: actual panel height (64 for 0.96") */
#define BOARD_OLED_COL_OFFSET 0u         /* recommended: 0 for 128x64; 28 for 72x40; 2 for SH1106 */
#define BOARD_OLED_PAGE_OFFSET 0u        /* recommended: 0 */
#define BOARD_OLED_COM_PINS 0u           /* recommended: 0 = auto (0x12 if height>32 else 0x02) */
#define BOARD_OLED_ROTATION 0u           /* recommended: 0 (90/270 for portrait) */
#define BOARD_OLED_CONTRAST 0xCFu        /* recommended: 0xCF */
#define BOARD_OLED_MIRROR_X 0            /* recommended: 0 (false = normal A1) */
#define BOARD_OLED_MIRROR_Y 0            /* recommended: 0 (false = normal C8) */
#define BOARD_OLED_TIMEOUT_MS 1000u      /* recommended: 1000 ms */
#define BOARD_OLED_RESET_GPIO (-1)       /* recommended: -1 unless RESET is wired; TODO verify */
#define BOARD_OLED_RESET_ACTIVE_LOW 1    /* recommended: 1 (true) */
#define BOARD_OLED_ENABLE_INTERNAL_PULLUP 0 /* recommended: 0 (use external 4.7k pull-ups) */
#define BOARD_OLED_USE_LOCK 1            /* recommended: 1 (true) */

#endif /* BOARD_ESP32P4_GENERIC_H */
