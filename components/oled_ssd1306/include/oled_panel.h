/**
 * @file oled_panel.h
 * @brief Panel protocol layer interface (SSD1306 in v1, extensible to SH1106).
 *
 * The panel layer turns logical operations (init, set window, write data,
 * contrast, display on/off, invert) into command/data streams on a transport.
 * It contains no STM32/ESP-IDF/FreeRTOS dependencies.
 */
#ifndef OLED_PANEL_H
#define OLED_PANEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "oled_err.h"
#include "oled_transport.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Recommended defaults (generic; override per panel/board as needed). */
#define OLED_PANEL_DEFAULT_I2C_ADDRESS 0x3Cu /* recommended 7-bit address; 0x3D alternative */
#define OLED_PANEL_DEFAULT_CONTRAST 0xCFu    /* recommended contrast (0x00..0xFF) */
#define OLED_PANEL_DEFAULT_WIDTH 128u        /* generic panel width; HW-675 = 72 */
#define OLED_PANEL_DEFAULT_HEIGHT 64u        /* generic panel height; HW-675 = 40 */
#define OLED_PANEL_DEFAULT_COL_OFFSET 0u     /* recommended 0 for 128x64; HW-675 72x40 = 28 */
#define OLED_PANEL_DEFAULT_PAGE_OFFSET 0u    /* recommended 0 */
#define OLED_PANEL_DEFAULT_COM_PINS 0u       /* recommended 0 = auto (0x12 if height>32, else 0x02) */
#define OLED_PANEL_DEFAULT_TIMEOUT_MS OLED_DEFAULT_TIMEOUT_MS /* recommended 1000 ms */

/** Framebuffer limits of this core (128 columns x 64 rows). */
#define OLED_MAX_WIDTH 128u
#define OLED_MAX_HEIGHT 64u
#define OLED_MAX_PAGES (OLED_MAX_HEIGHT / 8u)

/** Panel controller RAM may be wider than the visible glass (SH1106 = 132). */
#define OLED_PANEL_MAX_COLUMNS 132u

typedef struct oled_panel oled_panel_t;

typedef struct {
    uint8_t address;      /**< 7-bit I2C address. Recommended: 0x3C (0x3D alternative); NOT 0x78. */
    uint16_t width;       /**< Visible width, 1..128. Recommended: panel actual (HW-675: 72, generic: 128). */
    uint16_t height;      /**< Visible height, multiple of 8, 8..64. Recommended: panel actual (HW-675: 40, generic: 64). */
    uint8_t col_offset;   /**< Column offset in controller RAM. Recommended: 0 (128x64), 28 (HW-675 72x40), 2 (SH1106). */
    uint8_t page_offset;  /**< Page offset inside controller RAM. Recommended: 0. */
    uint8_t contrast;     /**< Initial contrast 0x00..0xFF. Recommended: 0xCF. */
    uint8_t com_pins;     /**< 0 = auto (0x12 if height>32, else 0x02). Recommended: 0 (auto). */
    bool mirror_x;        /**< Panel-level horizontal mirror (A0/A1). Recommended: false (A1 normal). */
    bool mirror_y;        /**< Panel-level vertical mirror (C0/C8). Recommended: false (C8 normal). */
    uint32_t timeout_ms;  /**< Per-transaction timeout. Recommended: 1000 ms (0 -> OLED_DEFAULT_TIMEOUT_MS). */
} oled_panel_config_t;

typedef struct {
    const char *name;
    oled_err_t (*init)(oled_panel_t *panel);
    oled_err_t (*deinit)(oled_panel_t *panel);
    oled_err_t (*set_window)(oled_panel_t *panel, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
    oled_err_t (*write_data)(oled_panel_t *panel, const uint8_t *data, size_t len);
    oled_err_t (*set_contrast)(oled_panel_t *panel, uint8_t contrast);
    oled_err_t (*set_display_on)(oled_panel_t *panel, bool on);
    oled_err_t (*set_invert)(oled_panel_t *panel, bool invert);
} oled_panel_ops_t;

struct oled_panel {
    oled_transport_t transport;
    oled_panel_config_t config;
    const oled_panel_ops_t *ops;
    void *priv;
    bool configured;
    bool initialized;
};

/** Bind a transport, configuration and panel implementation to a panel object. */
oled_err_t oled_panel_configure(oled_panel_t *panel,
                                oled_transport_t transport,
                                const oled_panel_config_t *config,
                                const oled_panel_ops_t *ops);

oled_err_t oled_panel_init(oled_panel_t *panel);
oled_err_t oled_panel_deinit(oled_panel_t *panel);

/**
 * Set the active drawing window in physical pixels.
 * y and h must be multiples of 8; x + w <= panel width.
 */
oled_err_t oled_panel_set_window(oled_panel_t *panel, uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/** Write a data stream to the current window (horizontal addressing auto-increments). */
oled_err_t oled_panel_write_data(oled_panel_t *panel, const uint8_t *data, size_t len);

oled_err_t oled_panel_set_contrast(oled_panel_t *panel, uint8_t contrast);
oled_err_t oled_panel_set_display_on(oled_panel_t *panel, bool on);
oled_err_t oled_panel_set_invert(oled_panel_t *panel, bool invert);

/** SSD1306 implementation (v1).  SH1106 can be added as another ops table. */
extern const oled_panel_ops_t oled_ssd1306_ops;

#ifdef __cplusplus
}
#endif

#endif /* OLED_PANEL_H */
