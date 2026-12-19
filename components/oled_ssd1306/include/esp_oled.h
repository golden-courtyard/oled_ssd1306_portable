/**
 * @file esp_oled.h
 * @brief ESP-IDF adapter for the SSD1306 OLED component.
 *
 * Uses the new i2c_master driver (ESP-IDF v5.2+; verified with v5.5.6).
 * The OLED driver never creates an I2C bus on its own: the board layer creates
 * the bus (for example with esp_oled_bus_create()) and passes the bus handle,
 * so the OLED can share the bus with sensors or other devices.
 *
 * Ownership rules:
 *  - esp_oled_bus_create()/esp_oled_bus_destroy() manage a bus created by the
 *    caller.  Destroy the bus only after all devices (including OLED handles)
 *    have been removed.
 *  - esp_oled_create() borrows bus_handle: it adds one I2C device and removes
 *    it again in esp_oled_destroy().  It never deletes the bus.
 *  - esp_oled_create() allocates the framebuffer (~1 KiB for 128x64) and an
 *    optional recursive mutex during initialization.  Drawing/flush paths do
 *    not allocate or free memory.
 */
#ifndef ESP_OLED_H
#define ESP_OLED_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#include "oled_display.h"
#include "oled_err.h"
#include "oled_panel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Recommended software parameters (used by esp_oled_config_init_defaults()). */
#define ESP_OLED_RECOMMENDED_I2C_ADDRESS OLED_PANEL_DEFAULT_I2C_ADDRESS /* 0x3C (0x3D alt) */
#define ESP_OLED_RECOMMENDED_I2C_SPEED_HZ 400000u                        /* 400 kHz */
#define ESP_OLED_RECOMMENDED_TIMEOUT_MS OLED_DEFAULT_TIMEOUT_MS          /* 1000 ms */
#define ESP_OLED_RECOMMENDED_CONTRAST OLED_PANEL_DEFAULT_CONTRAST        /* 0xCF */
#define ESP_OLED_RECOMMENDED_ROTATION 0u                                 /* 0 deg (90/270 for portrait) */

typedef enum {
    ESP_OLED_PANEL_SSD1306 = 0, /* Recommended (only panel supported in v1). */
} esp_oled_panel_type_t;

/** Parameters for the optional convenience bus creation helper. */
typedef struct {
    i2c_port_num_t i2c_port;          /**< I2C port. Recommended: I2C_NUM_0 (0). Do NOT use LP I2C in v1. */
    int scl_gpio;                     /**< SCL GPIO. Recommended: board-specific (HW-675: 6); must be set. */
    int sda_gpio;                     /**< SDA GPIO. Recommended: board-specific (HW-675: 5); must be set. */
    bool enable_internal_pullup;      /**< Weak internal pull-ups. Recommended: false (use external 4.7k pull-ups). */
} esp_oled_bus_config_t;

/**
 * Create an I2C master bus owned by the caller.
 * Fails (ESP_ERR_INVALID_STATE) if the port is already in use, so a bus is
 * never created twice implicitly.  Release with esp_oled_bus_destroy().
 */
esp_err_t esp_oled_bus_create(const esp_oled_bus_config_t *config, i2c_master_bus_handle_t *out_bus);

/** Destroy a bus previously created with esp_oled_bus_create(). */
esp_err_t esp_oled_bus_destroy(i2c_master_bus_handle_t bus);

typedef struct {
    i2c_master_bus_handle_t bus_handle; /**< Required, borrowed; created by the board layer. */
    uint8_t i2c_address;                /**< 7-bit address. Recommended: 0x3C (0x3D compatible). */
    uint32_t scl_speed_hz;              /**< SCL speed. Recommended: 400000 Hz (0 -> 400000); shared bus: slowest device. */
    uint32_t timeout_ms;                /**< Per-transaction timeout. Recommended: 1000 ms (0 -> 1000). */

    esp_oled_panel_type_t panel_type;   /**< Recommended: ESP_OLED_PANEL_SSD1306 (only panel in v1). */
    uint16_t width;                     /**< Panel width. Recommended: actual panel (HW-675: 72; generic: 128). */
    uint16_t height;                    /**< Panel height, multiple of 8. Recommended: actual panel (HW-675: 40; generic: 64). */
    uint8_t col_offset;                 /**< Column offset. Recommended: 28 (HW-675 72x40), 0 (128x64), 2 (SH1106). */
    uint8_t page_offset;                /**< Page offset. Recommended: 0. */
    uint8_t com_pins;                   /**< 0 = auto (0x12 if height > 32 else 0x02). Recommended: 0 (auto). */
    uint16_t rotation;                  /**< 0/90/180/270 degrees. Recommended: 0 (90/270 for portrait). */
    uint8_t contrast;                   /**< Initial contrast 0x00..0xFF. Recommended: 0xCF (0 -> 0xCF). */
    bool mirror_x;                      /**< Panel-level horizontal mirror. Recommended: false. */
    bool mirror_y;                      /**< Panel-level vertical mirror. Recommended: false. */

    int reset_gpio;                     /**< Optional RESET GPIO. Recommended: -1 (not wired on 4-pin modules). */
    bool reset_active_low;              /**< Recommended: true (usual active-low reset pin). */
    bool use_lock;                      /**< Recursive mutex for multi-step bus ops. Recommended: true. */
} esp_oled_config_t;

typedef struct esp_oled *esp_oled_handle_t;

/** Fill a config with safe defaults (bus_handle and reset_gpio still need setting). */
void esp_oled_config_init_defaults(esp_oled_config_t *config);

/** Create an OLED instance on an existing I2C bus.  Allocates framebuffer at init only. */
esp_err_t esp_oled_create(const esp_oled_config_t *config, esp_oled_handle_t *out_handle);

/** Remove the device from the bus, free framebuffer/resources and delete the handle. */
esp_err_t esp_oled_destroy(esp_oled_handle_t handle);

/** Get the underlying hardware-independent display object (never NULL for a valid handle). */
oled_display_t *esp_oled_display(esp_oled_handle_t handle);

/** Get the I2C device handle (for diagnostics such as i2c_master_probe on the bus). */
i2c_master_dev_handle_t esp_oled_i2c_device(esp_oled_handle_t handle);

/** Map core error codes to ESP-IDF error codes and back. */
esp_err_t esp_oled_err_to_esp(oled_err_t err);
oled_err_t esp_oled_err_from_esp(esp_err_t err);

#ifdef __cplusplus
}
#endif

#endif /* ESP_OLED_H */
