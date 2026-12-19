/**
 * @file esp_oled_i2c.c
 * @brief ESP-IDF adapter: new i2c_master transport, instance lifetime, optional
 *        recursive mutex and optional RESET GPIO handling.
 */
#include <stdint.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_oled.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "driver/gpio.h"

static const char *TAG = "esp_oled";

typedef struct {
    i2c_master_dev_handle_t dev;
    SemaphoreHandle_t lock;
    bool lock_enabled;
} esp_oled_i2c_ctx_t;

struct esp_oled {
    oled_display_t display;
    oled_panel_t panel;
    uint8_t *framebuffer;
    size_t framebuffer_size;
    i2c_master_dev_handle_t i2c_dev;
    i2c_master_bus_handle_t bus; /* borrowed, never deleted here */
    SemaphoreHandle_t lock;
    esp_oled_i2c_ctx_t i2c_ctx;
};
typedef struct esp_oled esp_oled_t;

static TickType_t oled_ms_to_ticks(uint32_t ms)
{
    TickType_t ticks = pdMS_TO_TICKS(ms);
    if (ticks == 0 && ms > 0u) {
        ticks = 1;
    }
    return ticks;
}

esp_err_t esp_oled_err_to_esp(oled_err_t err)
{
    switch (err) {
    case OLED_OK:
        return ESP_OK;
    case OLED_ERR_INVALID_ARG:
        return ESP_ERR_INVALID_ARG;
    case OLED_ERR_INVALID_STATE:
        return ESP_ERR_INVALID_STATE;
    case OLED_ERR_TIMEOUT:
        return ESP_ERR_TIMEOUT;
    case OLED_ERR_NACK:
        return ESP_ERR_INVALID_RESPONSE;
    case OLED_ERR_IO:
        return ESP_FAIL;
    case OLED_ERR_LOCK:
        return ESP_ERR_TIMEOUT;
    case OLED_ERR_NO_MEM:
        return ESP_ERR_NO_MEM;
    case OLED_ERR_UNSUPPORTED:
        return ESP_ERR_NOT_SUPPORTED;
    case OLED_ERR_BUFFER_TOO_SMALL:
        return ESP_ERR_INVALID_SIZE;
    default:
        return ESP_FAIL;
    }
}

oled_err_t esp_oled_err_from_esp(esp_err_t err)
{
    switch (err) {
    case ESP_OK:
        return OLED_OK;
    case ESP_ERR_INVALID_ARG:
        return OLED_ERR_INVALID_ARG;
    case ESP_ERR_TIMEOUT:
        return OLED_ERR_TIMEOUT;
    case ESP_ERR_INVALID_STATE:
        /* IDF 5.5 i2c_master reports a NACK (or an aborted transfer) as
         * ESP_ERR_INVALID_STATE in blocking mode; it is propagated as NACK. */
        return OLED_ERR_NACK;
    case ESP_ERR_NO_MEM:
        return OLED_ERR_NO_MEM;
    case ESP_ERR_NOT_SUPPORTED:
        return OLED_ERR_UNSUPPORTED;
    case ESP_ERR_INVALID_SIZE:
        return OLED_ERR_BUFFER_TOO_SMALL;
    default:
        return OLED_ERR_IO;
    }
}

static oled_err_t oled_i2c_write_frame(esp_oled_i2c_ctx_t *ctx, uint8_t control,
                                       const uint8_t *payload, size_t len, uint32_t timeout_ms)
{
    if (ctx == NULL || ctx->dev == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    if (len == 0u) {
        return OLED_OK;
    }
    if (payload == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (timeout_ms == 0u) {
        timeout_ms = OLED_DEFAULT_TIMEOUT_MS;
    }
    if (timeout_ms > (uint32_t)INT32_MAX) {
        timeout_ms = (uint32_t)INT32_MAX;
    }
    /* One I2C transaction: [0x00 or 0x40][payload...] via multi-buffer, zero copy. */
    i2c_master_transmit_multi_buffer_info_t segments[2] = {
        {.write_buffer = &control, .buffer_size = 1u},
        {.write_buffer = payload, .buffer_size = len},
    };
    esp_err_t err = i2c_master_multi_buffer_transmit(ctx->dev, segments, 2u, (int)timeout_ms);
    return esp_oled_err_from_esp(err);
}

static oled_err_t oled_i2c_send_cmd(void *ctx, const uint8_t *cmds, size_t len, uint32_t timeout_ms)
{
    return oled_i2c_write_frame((esp_oled_i2c_ctx_t *)ctx, 0x00u, cmds, len, timeout_ms);
}

static oled_err_t oled_i2c_send_data(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    return oled_i2c_write_frame((esp_oled_i2c_ctx_t *)ctx, 0x40u, data, len, timeout_ms);
}

static oled_err_t oled_i2c_lock(void *ctx, uint32_t timeout_ms)
{
    esp_oled_i2c_ctx_t *c = (esp_oled_i2c_ctx_t *)ctx;
    if (c == NULL || !c->lock_enabled || c->lock == NULL) {
        return OLED_OK;
    }
    if (timeout_ms == 0u) {
        timeout_ms = OLED_DEFAULT_TIMEOUT_MS;
    }
    if (xSemaphoreTakeRecursive(c->lock, oled_ms_to_ticks(timeout_ms)) != pdTRUE) {
        return OLED_ERR_LOCK;
    }
    return OLED_OK;
}

static void oled_i2c_unlock(void *ctx)
{
    esp_oled_i2c_ctx_t *c = (esp_oled_i2c_ctx_t *)ctx;
    if (c != NULL && c->lock_enabled && c->lock != NULL) {
        xSemaphoreGiveRecursive(c->lock);
    }
}

static void oled_i2c_delay_ms(void *ctx, uint32_t ms)
{
    (void)ctx;
    if (ms == 0u) {
        return;
    }
    vTaskDelay(oled_ms_to_ticks(ms));
}

static const oled_transport_ops_t s_transport_ops = {
    .send_cmd = oled_i2c_send_cmd,
    .send_data = oled_i2c_send_data,
    .lock = oled_i2c_lock,
    .unlock = oled_i2c_unlock,
    .delay_ms = oled_i2c_delay_ms,
};

esp_err_t esp_oled_bus_create(const esp_oled_bus_config_t *config, i2c_master_bus_handle_t *out_bus)
{
    if (config == NULL || out_bus == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_bus = NULL;
    if (config->scl_gpio < 0 || config->sda_gpio < 0) {
        ESP_LOGE(TAG, "SCL/SDA GPIO not configured (scl=%d, sda=%d). Fill the board config first.",
                 config->scl_gpio, config->sda_gpio);
        return ESP_ERR_INVALID_ARG;
    }

    i2c_master_bus_config_t bus_cfg = {0};
    bus_cfg.i2c_port = config->i2c_port;
    bus_cfg.scl_io_num = (gpio_num_t)config->scl_gpio;
    bus_cfg.sda_io_num = (gpio_num_t)config->sda_gpio;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.intr_priority = 0;
    bus_cfg.trans_queue_depth = 0;
    bus_cfg.flags.enable_internal_pullup = config->enable_internal_pullup;
    bus_cfg.flags.allow_pd = 0;
    return i2c_new_master_bus(&bus_cfg, out_bus);
}

esp_err_t esp_oled_bus_destroy(i2c_master_bus_handle_t bus)
{
    if (bus == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    return i2c_del_master_bus(bus);
}

void esp_oled_config_init_defaults(esp_oled_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->bus_handle = NULL;
    config->i2c_address = ESP_OLED_RECOMMENDED_I2C_ADDRESS;
    config->scl_speed_hz = ESP_OLED_RECOMMENDED_I2C_SPEED_HZ;
    config->timeout_ms = ESP_OLED_RECOMMENDED_TIMEOUT_MS;
    config->panel_type = ESP_OLED_PANEL_SSD1306;
    config->width = OLED_PANEL_DEFAULT_WIDTH;
    config->height = OLED_PANEL_DEFAULT_HEIGHT;
    config->col_offset = OLED_PANEL_DEFAULT_COL_OFFSET;
    config->page_offset = OLED_PANEL_DEFAULT_PAGE_OFFSET;
    config->com_pins = OLED_PANEL_DEFAULT_COM_PINS;
    config->rotation = ESP_OLED_RECOMMENDED_ROTATION;
    config->contrast = ESP_OLED_RECOMMENDED_CONTRAST;
    config->mirror_x = false;
    config->mirror_y = false;
    config->reset_gpio = -1;
    config->reset_active_low = true;
    config->use_lock = true;
}

static esp_err_t esp_oled_reset_pin_pulse(int reset_gpio, bool active_low)
{
    if (reset_gpio >= GPIO_NUM_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << reset_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) {
        return err;
    }
    const int idle_level = active_low ? 1 : 0;
    const int active_level = active_low ? 0 : 1;
    gpio_set_level((gpio_num_t)reset_gpio, idle_level);
    vTaskDelay(oled_ms_to_ticks(10));
    gpio_set_level((gpio_num_t)reset_gpio, active_level);
    vTaskDelay(oled_ms_to_ticks(10));
    gpio_set_level((gpio_num_t)reset_gpio, idle_level);
    vTaskDelay(oled_ms_to_ticks(10));
    return ESP_OK;
}

static void esp_oled_free_resources(esp_oled_t *handle)
{
    if (handle == NULL) {
        return;
    }
    if (handle->i2c_dev != NULL) {
        (void)i2c_master_bus_rm_device(handle->i2c_dev);
        handle->i2c_dev = NULL;
    }
    if (handle->lock != NULL) {
        vSemaphoreDelete(handle->lock);
        handle->lock = NULL;
    }
    if (handle->framebuffer != NULL) {
        heap_caps_free(handle->framebuffer);
        handle->framebuffer = NULL;
    }
    heap_caps_free(handle);
}

esp_err_t esp_oled_create(const esp_oled_config_t *config, esp_oled_handle_t *out_handle)
{
    if (config == NULL || out_handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_handle = NULL;

    if (config->bus_handle == NULL) {
        ESP_LOGE(TAG, "bus_handle is NULL: create the I2C bus in the board layer first");
        return ESP_ERR_INVALID_ARG;
    }
    if (config->i2c_address < 0x08u || config->i2c_address > 0x77u) {
        ESP_LOGE(TAG, "0x%02X is not a usable 7-bit I2C address; use 0x3C/0x3D (0x78 is the 8-bit form)",
                 config->i2c_address);
        return ESP_ERR_INVALID_ARG;
    }
    if (config->panel_type != ESP_OLED_PANEL_SSD1306) {
        ESP_LOGE(TAG, "unsupported panel type %d (v1 supports SSD1306 only)", (int)config->panel_type);
        return ESP_ERR_NOT_SUPPORTED;
    }
    switch (config->rotation) {
    case 0:
    case 90:
    case 180:
    case 270:
        break;
    default:
        return ESP_ERR_INVALID_ARG;
    }

    uint16_t width = (config->width != 0u) ? config->width : OLED_PANEL_DEFAULT_WIDTH;
    uint16_t height = (config->height != 0u) ? config->height : OLED_PANEL_DEFAULT_HEIGHT;
    uint32_t speed_hz = (config->scl_speed_hz != 0u) ? config->scl_speed_hz : ESP_OLED_RECOMMENDED_I2C_SPEED_HZ;
    uint32_t timeout_ms = (config->timeout_ms != 0u) ? config->timeout_ms : ESP_OLED_RECOMMENDED_TIMEOUT_MS;
    uint8_t contrast = (config->contrast != 0u) ? config->contrast : ESP_OLED_RECOMMENDED_CONTRAST;

    if (width > OLED_MAX_WIDTH || height < 8u || height > OLED_MAX_HEIGHT || (height % 8u) != 0u) {
        ESP_LOGE(TAG, "invalid panel geometry %ux%u", (unsigned)width, (unsigned)height);
        return ESP_ERR_INVALID_ARG;
    }

    esp_oled_t *handle = heap_caps_calloc(1, sizeof(*handle), MALLOC_CAP_8BIT);
    if (handle == NULL) {
        return ESP_ERR_NO_MEM;
    }
    handle->bus = config->bus_handle;

    if (config->use_lock) {
        handle->lock = xSemaphoreCreateRecursiveMutex();
        if (handle->lock == NULL) {
            esp_oled_free_resources(handle);
            return ESP_ERR_NO_MEM;
        }
    }

    if (config->reset_gpio >= 0) {
        esp_err_t err = esp_oled_reset_pin_pulse(config->reset_gpio, config->reset_active_low);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "RESET GPIO %d init failed: %s", config->reset_gpio, esp_err_to_name(err));
            esp_oled_free_resources(handle);
            return err;
        }
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = config->i2c_address,
        .scl_speed_hz = speed_hz,
        .scl_wait_us = 0,
    };
    esp_err_t err = i2c_master_bus_add_device(config->bus_handle, &dev_cfg, &handle->i2c_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2c_master_bus_add_device failed: %s", esp_err_to_name(err));
        esp_oled_free_resources(handle);
        return err;
    }

    handle->i2c_ctx.dev = handle->i2c_dev;
    handle->i2c_ctx.lock = handle->lock;
    handle->i2c_ctx.lock_enabled = config->use_lock;

    oled_transport_t transport = {
        .ops = &s_transport_ops,
        .ctx = &handle->i2c_ctx,
        .timeout_ms = timeout_ms,
    };
    oled_panel_config_t panel_cfg = {
        .address = config->i2c_address,
        .width = width,
        .height = height,
        .col_offset = config->col_offset,
        .page_offset = config->page_offset,
        .contrast = contrast,
        .com_pins = config->com_pins,
        .mirror_x = config->mirror_x,
        .mirror_y = config->mirror_y,
        .timeout_ms = timeout_ms,
    };
    oled_err_t oerr = oled_panel_configure(&handle->panel, transport, &panel_cfg, &oled_ssd1306_ops);
    if (oerr != OLED_OK) {
        ESP_LOGE(TAG, "panel configuration failed: %s (%d)", oled_err_to_name(oerr), (int)oerr);
        esp_oled_free_resources(handle);
        return esp_oled_err_to_esp(oerr);
    }

    size_t fb_size = oled_display_framebuffer_size(width, height);
    if (fb_size == 0u) {
        esp_oled_free_resources(handle);
        return ESP_ERR_INVALID_ARG;
    }
    handle->framebuffer = heap_caps_malloc(fb_size, MALLOC_CAP_8BIT);
    if (handle->framebuffer == NULL) {
        esp_oled_free_resources(handle);
        return ESP_ERR_NO_MEM;
    }
    handle->framebuffer_size = fb_size;

    oerr = oled_display_init(&handle->display, &handle->panel, handle->framebuffer,
                             handle->framebuffer_size, (oled_rotation_t)config->rotation);
    if (oerr != OLED_OK) {
        ESP_LOGE(TAG, "display initialization failed: %s (%d)", oled_err_to_name(oerr), (int)oerr);
        esp_oled_free_resources(handle);
        return esp_oled_err_to_esp(oerr);
    }

    *out_handle = handle;
    return ESP_OK;
}

esp_err_t esp_oled_destroy(esp_oled_handle_t handle)
{
    if (handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    oled_err_t oerr = oled_display_deinit(&handle->display);
    esp_err_t result = esp_oled_err_to_esp(oerr);

    if (handle->i2c_dev != NULL) {
        esp_err_t rm_err = i2c_master_bus_rm_device(handle->i2c_dev);
        if (result == ESP_OK) {
            result = rm_err;
        }
        handle->i2c_dev = NULL;
    }
    if (handle->lock != NULL) {
        vSemaphoreDelete(handle->lock);
        handle->lock = NULL;
    }
    if (handle->framebuffer != NULL) {
        heap_caps_free(handle->framebuffer);
        handle->framebuffer = NULL;
    }
    heap_caps_free(handle);
    return result;
}

oled_display_t *esp_oled_display(esp_oled_handle_t handle)
{
    if (handle == NULL) {
        return NULL;
    }
    return &handle->display;
}

i2c_master_dev_handle_t esp_oled_i2c_device(esp_oled_handle_t handle)
{
    if (handle == NULL) {
        return NULL;
    }
    return handle->i2c_dev;
}
