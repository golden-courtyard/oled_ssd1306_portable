/**
 * @file board_esp32c3_hw675.h
 * @brief Board configuration template for the HW-675 ESP32-C3 0.42" OLED board
 *        (宏维微电子 HW-675, 4-pin I2C).
 *
 * Pin configuration taken ONLY from the HW-675 example project:
 *   HW-675 参考资料V0.0.1\HW-675 WIFI_AP+OLED+连接闪灯\
 *     HW_675_WIFI_AP_OLED1\HW_675_WIFI_AP_OLED1.ino
 *   U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(U8G2_R0, 6, 5, U8X8_PIN_NONE);
 *   comment: "scl-->gpio6  sda-->gpio5"
 *   => SCL = GPIO6, SDA = GPIO5, RESET not used (U8X8_PIN_NONE).
 * No other content of that example is used.
 *
 * Panel geometry: 0.42" SSD1306 72x40 panel.  The visible glass maps to
 * controller RAM columns 28..99, so BOARD_OLED_COL_OFFSET = 28.
 * (With width=80/offset=0, RAM columns 0..79 only covered 52 visible columns,
 * leaving the rightmost 20 columns unwritten - the observed symptom.)
 * 5 pages, 72*40/8 = 360-byte framebuffer.
 * If the glass is mounted as portrait 40x72, keep width=72/height=40 and set
 * BOARD_OLED_ROTATION to 90 or 270.
 *
 * TODO(verify on real hardware):
 *   - 7-bit I2C address: default 0x3C (0x3D compatible); verify on your module.
 *   - External I2C pull-ups, RESET wiring (4-pin module usually has none).
 */
#ifndef BOARD_ESP32C3_HW675_H
#define BOARD_ESP32C3_HW675_H

#define BOARD_OLED_I2C_PORT 0            /* recommended: 0 (I2C_NUM_0) */
#define BOARD_OLED_SCL_GPIO 6            /* from example (HW-675: GPIO6) */
#define BOARD_OLED_SDA_GPIO 5            /* from example (HW-675: GPIO5) */
#define BOARD_OLED_I2C_SPEED_HZ 400000u  /* recommended: 400 kHz (slowest device on shared bus) */
#define BOARD_OLED_I2C_ADDR_7BIT 0x3Cu   /* recommended: 0x3C (0x3D alternative); TODO verify */
#define BOARD_OLED_WIDTH 72u             /* recommended: actual panel width (72 columns) */
#define BOARD_OLED_HEIGHT 40u            /* recommended: actual panel height (40 rows = 5 pages) */
#define BOARD_OLED_COL_OFFSET 28u        /* recommended: 28 for 72x40; 0 for 128x64; 2 for SH1106 */
#define BOARD_OLED_PAGE_OFFSET 0u        /* recommended: 0 */
#define BOARD_OLED_COM_PINS 0u           /* recommended: 0 = auto (0x12 if height>32 else 0x02) */
#define BOARD_OLED_ROTATION 0u           /* recommended: 0 (90/270 for portrait 40x72 logical) */
#define BOARD_OLED_CONTRAST 0xCFu        /* recommended: 0xCF */
#define BOARD_OLED_MIRROR_X 0            /* recommended: 0 (false = normal A1) */
#define BOARD_OLED_MIRROR_Y 0            /* recommended: 0 (false = normal C8) */
#define BOARD_OLED_TIMEOUT_MS 1000u      /* recommended: 1000 ms */
#define BOARD_OLED_RESET_GPIO (-1)       /* recommended: -1 (4-pin module has no RESET); TODO verify */
#define BOARD_OLED_RESET_ACTIVE_LOW 1    /* recommended: 1 (true) */
#define BOARD_OLED_ENABLE_INTERNAL_PULLUP 0 /* recommended: 0 (use external 4.7k pull-ups) */
#define BOARD_OLED_USE_LOCK 1            /* recommended: 1 (true) */

#endif /* BOARD_ESP32C3_HW675_H */
