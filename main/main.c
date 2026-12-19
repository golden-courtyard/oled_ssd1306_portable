/**
 * @file main.c
 * @brief Minimal example / C3 HW-675 test application for the oled_ssd1306 component.
 *
 * The component itself creates no tasks or timers.  The display task lives
 * here in the example layer and only this task touches the framebuffer.
 *
 * Board configuration comes from menuconfig (main/Kconfig.projbuild):
 *   ESP32-C3 HW-675 pin config (only pins are taken from the example project
 *   HW-675 WIFI_AP+OLED+连接闪灯): SCL=GPIO6, SDA=GPIO5, reset not used.
 *   Panel geometry for HW-675: 72x40 (5 pages, 360-byte framebuffer) with
 *   column offset 28 (RAM columns 28..99).
 *   Other values (addr 0x3C, 400 kHz, rotation 0) are generic defaults / TODO
 *   and must be verified on the board.
 *   ESP32-S3 / ESP32-P4: pins default to -1 (TODO); set them in menuconfig
 *   or copy the values from the board templates in components/oled_ssd1306/boards.
 */
#include <stdint.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_oled.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "oled_display.h"
#include "oled_font.h"

static const char *TAG = "oled_demo";

#if CONFIG_BOARD_OLED_ROTATION_90
#define DEMO_ROTATION OLED_ROTATION_90
#elif CONFIG_BOARD_OLED_ROTATION_180
#define DEMO_ROTATION OLED_ROTATION_180
#elif CONFIG_BOARD_OLED_ROTATION_270
#define DEMO_ROTATION OLED_ROTATION_270
#else
#define DEMO_ROTATION OLED_ROTATION_0
#endif

#ifdef CONFIG_BOARD_OLED_ENABLE_INTERNAL_PULLUP
#define DEMO_INTERNAL_PULLUP true
#else
#define DEMO_INTERNAL_PULLUP false
#endif

#ifdef CONFIG_BOARD_OLED_USE_LOCK
#define DEMO_USE_LOCK true
#else
#define DEMO_USE_LOCK false
#endif

#ifdef CONFIG_BOARD_OLED_MIRROR_X
#define DEMO_MIRROR_X true
#else
#define DEMO_MIRROR_X false
#endif

#ifdef CONFIG_BOARD_OLED_MIRROR_Y
#define DEMO_MIRROR_Y true
#else
#define DEMO_MIRROR_Y false
#endif

#ifdef CONFIG_BOARD_OLED_RESET_ACTIVE_LOW
#define DEMO_RESET_ACTIVE_LOW true
#else
#define DEMO_RESET_ACTIVE_LOW false
#endif

static void demo_flush(oled_display_t *oled)
{
    oled_err_t err = oled_display_flush(oled);
    if (err != OLED_OK) {
        ESP_LOGE(TAG, "flush failed: %s (%d)", oled_err_to_name(err), (int)err);
    }
}

static void oled_demo_task(void *arg)
{
    oled_display_t *oled = (oled_display_t *)arg;
    const int16_t lw = (int16_t)oled_display_width(oled);
    const int16_t lh = (int16_t)oled_display_height(oled);
    const bool large = (lw >= 128 && lh >= 64);

    if (large) {
        /* Text / numbers / image demo for 128x64 (mirrors the original main.c). */
        oled_display_clear(oled);
        oled_display_draw_char(oled, 0, 0, 'A', OLED_FONT_8X16);
        oled_display_draw_text(oled, 16, 0, "Hello World!", OLED_FONT_8X16);
        oled_display_draw_char(oled, 0, 18, 'A', OLED_FONT_6X8);
        oled_display_draw_text(oled, 16, 18, "Hello World!", OLED_FONT_6X8);
        oled_display_draw_uint(oled, 0, 28, 12345u, 5, OLED_FONT_6X8);
        oled_display_draw_int(oled, 40, 28, -66, 2, OLED_FONT_6X8);
        oled_display_draw_hex(oled, 70, 28, 0xA5A5u, 4, OLED_FONT_6X8);
        oled_display_draw_bin(oled, 0, 38, 0xA5u, 8, OLED_FONT_6X8);
        oled_display_draw_float(oled, 60, 38, 123.45, 3, 2, OLED_FONT_6X8);
        oled_display_draw_text(oled, 0, 48, "Hello,世界。", OLED_FONT_8X16);
        oled_display_draw_image(oled, 96, 48, 16, 16, oled_image_diode);
        oled_display_printf(oled, 96, 18, OLED_FONT_6X8, "[%02d]", 6);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(3000));

        /* Graphics demo for 128x64. */
        oled_display_clear(oled);
        oled_display_draw_point(oled, 5, 8);
        if (oled_display_get_point(oled, 5, 8)) {
            oled_display_draw_text(oled, 10, 4, "YES", OLED_FONT_6X8);
        } else {
            oled_display_draw_text(oled, 10, 4, "NO ", OLED_FONT_6X8);
        }
        oled_display_draw_line(oled, 40, 0, 127, 15);
        oled_display_draw_line(oled, 40, 15, 127, 0);
        oled_display_draw_rectangle(oled, 0, 20, 12, 15, OLED_UNFILLED);
        oled_display_draw_rectangle(oled, 0, 40, 12, 15, OLED_FILLED);
        oled_display_draw_triangle(oled, 20, 20, 40, 25, 30, 35, OLED_UNFILLED);
        oled_display_draw_triangle(oled, 20, 40, 40, 45, 30, 55, OLED_FILLED);
        oled_display_draw_circle(oled, 55, 27, 8, OLED_UNFILLED);
        oled_display_draw_circle(oled, 55, 47, 8, OLED_FILLED);
        oled_display_draw_ellipse(oled, 82, 27, 12, 8, OLED_UNFILLED);
        oled_display_draw_ellipse(oled, 82, 47, 12, 8, OLED_FILLED);
        oled_display_draw_arc(oled, 110, 18, 15, 25, 125, OLED_UNFILLED);
        oled_display_draw_arc(oled, 110, 38, 15, 25, 125, OLED_FILLED);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(3000));
    } else {
        /* Compact layout for the HW-675 72x40 panel (logical 72x40 at rotation 0). */
        oled_display_clear(oled);
        oled_display_draw_text(oled, 0, 0, "Hi,世界!", OLED_FONT_8X16);
        oled_display_draw_uint(oled, 0, 16, 12345u, 5, OLED_FONT_6X8);
        oled_display_draw_int(oled, 30, 16, -66, 2, OLED_FONT_6X8);
        oled_display_draw_hex(oled, 48, 16, 0xA5A5u, 4, OLED_FONT_6X8);
        oled_display_draw_bin(oled, 0, 24, 0xA5u, 8, OLED_FONT_6X8);
        oled_display_printf(oled, 48, 24, OLED_FONT_6X8, "[%02d]", 6);
        oled_display_draw_float(oled, 0, 32, 123.45, 3, 2, OLED_FONT_6X8);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(3000));

        /* Compact image page. */
        oled_display_clear(oled);
        oled_display_draw_image(oled, 8, 12, 16, 16, oled_image_diode);
        oled_display_draw_text(oled, 32, 16, "72x40", OLED_FONT_6X8);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(2000));

        /* Compact graphics page (all coordinates fit in 72x40 and 80x40). */
        oled_display_clear(oled);
        oled_display_draw_point(oled, 3, 4);
        if (oled_display_get_point(oled, 3, 4)) {
            oled_display_draw_text(oled, 8, 2, "YES", OLED_FONT_6X8);
        } else {
            oled_display_draw_text(oled, 8, 2, "NO ", OLED_FONT_6X8);
        }
        int16_t rx = (int16_t)(lw - 32);
        oled_display_draw_line(oled, rx, 0, (int16_t)(lw - 1), 15);
        oled_display_draw_line(oled, rx, 15, (int16_t)(lw - 1), 0);
        oled_display_draw_rectangle(oled, 0, 16, 10, 10, OLED_UNFILLED);
        oled_display_draw_rectangle(oled, 12, 16, 10, 10, OLED_FILLED);
        oled_display_draw_triangle(oled, 24, 16, 36, 20, 30, 28, OLED_UNFILLED);
        oled_display_draw_triangle(oled, 24, 28, 36, 28, 30, 36, OLED_FILLED);
        oled_display_draw_circle(oled, 44, 24, 5, OLED_UNFILLED);
        oled_display_draw_circle(oled, 57, 24, 5, OLED_FILLED);
        oled_display_draw_ellipse(oled, 62, 34, 8, 4, OLED_FILLED);
        oled_display_draw_arc(oled, 28, 34, 4, 25, 125, OLED_UNFILLED);
        oled_display_draw_arc(oled, 38, 34, 3, 25, 125, OLED_FILLED);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(3000));
    }

    /* Invert bands / invert-all animation, sized to the current logical panel. */
    while (1) {
        const int16_t band = (lh >= 4 * 2) ? (int16_t)(lh / 4) : (int16_t)1;
        for (uint8_t i = 0; i < 4; i++) {
            oled_display_invert_area(oled, 0, (int16_t)(i * band), (uint16_t)lw, (uint16_t)band);
            demo_flush(oled);
            vTaskDelay(pdMS_TO_TICKS(1000));
            oled_display_invert_area(oled, 0, (int16_t)(i * band), (uint16_t)lw, (uint16_t)band);
        }
        oled_display_invert(oled);
        demo_flush(oled);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
#if (CONFIG_BOARD_OLED_SCL_GPIO < 0) || (CONFIG_BOARD_OLED_SDA_GPIO < 0)
    ESP_LOGE(TAG, "OLED pins are not configured (SCL=%d, SDA=%d).",
             CONFIG_BOARD_OLED_SCL_GPIO, CONFIG_BOARD_OLED_SDA_GPIO);
    ESP_LOGE(TAG, "Run 'idf.py menuconfig' -> OLED Board Configuration, or use a board template in "
                  "components/oled_ssd1306/boards/.");
#else
    esp_oled_bus_config_t bus_cfg = {
        .i2c_port = (i2c_port_num_t)CONFIG_BOARD_OLED_I2C_PORT,
        .scl_gpio = CONFIG_BOARD_OLED_SCL_GPIO,
        .sda_gpio = CONFIG_BOARD_OLED_SDA_GPIO,
        .enable_internal_pullup = DEMO_INTERNAL_PULLUP,
    };
    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = esp_oled_bus_create(&bus_cfg, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus create failed: %s", esp_err_to_name(err));
        return;
    }

    esp_oled_config_t oled_cfg;
    esp_oled_config_init_defaults(&oled_cfg);
    oled_cfg.bus_handle = bus;
    oled_cfg.i2c_address = (uint8_t)CONFIG_BOARD_OLED_I2C_ADDR;
    oled_cfg.scl_speed_hz = CONFIG_BOARD_OLED_I2C_SPEED_HZ;
    oled_cfg.timeout_ms = CONFIG_BOARD_OLED_TIMEOUT_MS;
    oled_cfg.panel_type = ESP_OLED_PANEL_SSD1306;
    oled_cfg.width = CONFIG_BOARD_OLED_WIDTH;
    oled_cfg.height = CONFIG_BOARD_OLED_HEIGHT;
    oled_cfg.col_offset = CONFIG_BOARD_OLED_COL_OFFSET;
    oled_cfg.page_offset = CONFIG_BOARD_OLED_PAGE_OFFSET;
    oled_cfg.com_pins = (uint8_t)CONFIG_BOARD_OLED_COM_PINS;
    oled_cfg.rotation = DEMO_ROTATION;
    oled_cfg.contrast = (uint8_t)CONFIG_BOARD_OLED_CONTRAST;
    oled_cfg.mirror_x = DEMO_MIRROR_X;
    oled_cfg.mirror_y = DEMO_MIRROR_Y;
    oled_cfg.reset_gpio = CONFIG_BOARD_OLED_RESET_GPIO;
    oled_cfg.reset_active_low = DEMO_RESET_ACTIVE_LOW;
    oled_cfg.use_lock = DEMO_USE_LOCK;

    esp_oled_handle_t oled_handle = NULL;
    err = esp_oled_create(&oled_cfg, &oled_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OLED create failed: %s", esp_err_to_name(err));
        esp_oled_bus_destroy(bus);
        return;
    }

    ESP_LOGI(TAG, "OLED ready: I2C%d SCL=GPIO%d SDA=GPIO%d addr=0x%02X %ux%u %lu Hz",
             CONFIG_BOARD_OLED_I2C_PORT, CONFIG_BOARD_OLED_SCL_GPIO, CONFIG_BOARD_OLED_SDA_GPIO,
             (unsigned)CONFIG_BOARD_OLED_I2C_ADDR, (unsigned)CONFIG_BOARD_OLED_WIDTH,
             (unsigned)CONFIG_BOARD_OLED_HEIGHT, (unsigned long)CONFIG_BOARD_OLED_I2C_SPEED_HZ);

    BaseType_t created = xTaskCreate(oled_demo_task, "oled_demo", 4096,
                                     esp_oled_display(oled_handle), 5, NULL);
    if (created != pdPASS) {
        ESP_LOGE(TAG, "failed to create display task");
        (void)esp_oled_destroy(oled_handle);
        (void)esp_oled_bus_destroy(bus);
    }
#endif
}
