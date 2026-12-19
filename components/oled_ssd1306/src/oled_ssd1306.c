/**
 * @file oled_ssd1306.c
 * @brief SSD1306 panel protocol implementation (pure C, transport agnostic).
 *
 * References: SSD1306 datasheet, command set as used by the original
 * Jiangxie Keji OLED-V2.0 driver (4-pin I2C).
 */
#include <string.h>

#include "oled_panel.h"

/* Init sequence: display off, timing, mux ratio, offset, scan direction,
 * COM pins, contrast, precharge, VCOMH, resume RAM, normal, charge pump,
 * horizontal addressing mode.  Display on is sent after the RAM is cleared. */
#define SSD1306_INIT_DELAY_MS 100u
#define SSD1306_STREAM_ROW_BYTES 128u

static oled_err_t ssd1306_send_cmd(oled_panel_t *panel, const uint8_t *cmds, size_t len)
{
    return oled_transport_send_cmd(&panel->transport, cmds, len);
}

static oled_err_t ssd1306_send_data(oled_panel_t *panel, const uint8_t *data, size_t len)
{
    return oled_transport_send_data(&panel->transport, data, len);
}

static oled_err_t ssd1306_init(oled_panel_t *panel)
{
    if (panel == NULL || panel->ops == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    const oled_panel_config_t *cfg = &panel->config;

    /* SSD1306 GDDRAM is 128 columns wide; SH1106 (132 columns) needs its own ops. */
    if ((uint32_t)cfg->col_offset + cfg->width > 128u) {
        return OLED_ERR_UNSUPPORTED;
    }
    if (cfg->page_offset + (cfg->height / 8u) > 8u) {
        return OLED_ERR_UNSUPPORTED;
    }

    /* Power-on stabilization delay (original code used a busy loop). */
    oled_transport_delay_ms(&panel->transport, SSD1306_INIT_DELAY_MS);

    uint8_t seq[32];
    size_t n = 0;

    seq[n++] = 0xAE; /* display off */
    seq[n++] = 0xD5; /* clock divide ratio / oscillator frequency */
    seq[n++] = 0x80;
    seq[n++] = 0xA8; /* multiplex ratio */
    seq[n++] = (uint8_t)(cfg->height - 1u);
    seq[n++] = 0xD3; /* display offset */
    seq[n++] = 0x00;
    seq[n++] = 0x40; /* display start line = 0 */
    seq[n++] = cfg->mirror_x ? 0xA0 : 0xA1; /* segment remap */
    seq[n++] = cfg->mirror_y ? 0xC0 : 0xC8; /* COM scan direction */
    seq[n++] = 0xDA; /* COM pins hardware configuration */
    seq[n++] = cfg->com_pins;
    seq[n++] = 0x81; /* contrast */
    seq[n++] = cfg->contrast;
    seq[n++] = 0xD9; /* pre-charge period */
    seq[n++] = 0xF1;
    seq[n++] = 0xDB; /* VCOMH deselect level */
    seq[n++] = 0x30;
    seq[n++] = 0xA4; /* display follows RAM content */
    seq[n++] = 0xA6; /* normal display (not inverted) */
    seq[n++] = 0x8D; /* charge pump */
    seq[n++] = 0x14;
    seq[n++] = 0x20; /* memory addressing mode = horizontal */
    seq[n++] = 0x00;

    oled_err_t err = ssd1306_send_cmd(panel, seq, n);
    if (err != OLED_OK) {
        return err;
    }

    /* Select the full panel window once, then clear GDDRAM with row writes.
     * Address pointer stays inside the window across data transactions. */
    err = oled_panel_set_window(panel, 0u, 0u, cfg->width, cfg->height);
    if (err != OLED_OK) {
        return err;
    }
    static const uint8_t zero_row[SSD1306_STREAM_ROW_BYTES] = {0};
    uint16_t pages = cfg->height / 8u;
    for (uint16_t page = 0; page < pages; page++) {
        err = ssd1306_send_data(panel, zero_row, cfg->width);
        if (err != OLED_OK) {
            return err;
        }
    }

    const uint8_t display_on = 0xAF;
    return ssd1306_send_cmd(panel, &display_on, 1u);
}

static oled_err_t ssd1306_deinit(oled_panel_t *panel)
{
    const uint8_t display_off = 0xAE;
    return ssd1306_send_cmd(panel, &display_off, 1u);
}

static oled_err_t ssd1306_set_window(oled_panel_t *panel, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (panel == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    const oled_panel_config_t *cfg = &panel->config;
    if (w == 0u || h == 0u || (y % 8u) != 0u || (h % 8u) != 0u) {
        return OLED_ERR_INVALID_ARG;
    }
    if ((uint32_t)x + w > cfg->width || (uint32_t)y + h > cfg->height) {
        return OLED_ERR_INVALID_ARG;
    }

    uint16_t x0 = (uint16_t)(x + cfg->col_offset);
    uint16_t x1 = (uint16_t)(x + w - 1u + cfg->col_offset);
    uint16_t page0 = (uint16_t)(cfg->page_offset + (y / 8u));
    uint16_t page1 = (uint16_t)(page0 + (h / 8u) - 1u);
    if (x1 > 127u || page1 > 7u) {
        return OLED_ERR_UNSUPPORTED;
    }

    uint8_t cmd[6] = {
        0x21, (uint8_t)x0, (uint8_t)x1, /* set column address */
        0x22, (uint8_t)page0, (uint8_t)page1, /* set page address */
    };
    return ssd1306_send_cmd(panel, cmd, sizeof(cmd));
}

static oled_err_t ssd1306_write_data(oled_panel_t *panel, const uint8_t *data, size_t len)
{
    if (panel == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (len == 0u) {
        return OLED_OK;
    }
    if (data == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    return ssd1306_send_data(panel, data, len);
}

static oled_err_t ssd1306_set_contrast(oled_panel_t *panel, uint8_t contrast)
{
    const uint8_t cmd[2] = {0x81, contrast};
    return ssd1306_send_cmd(panel, cmd, sizeof(cmd));
}

static oled_err_t ssd1306_set_display_on(oled_panel_t *panel, bool on)
{
    const uint8_t cmd = on ? 0xAF : 0xAE;
    return ssd1306_send_cmd(panel, &cmd, 1u);
}

static oled_err_t ssd1306_set_invert(oled_panel_t *panel, bool invert)
{
    const uint8_t cmd = invert ? 0xA7 : 0xA6;
    return ssd1306_send_cmd(panel, &cmd, 1u);
}

const oled_panel_ops_t oled_ssd1306_ops = {
    .name = "SSD1306",
    .init = ssd1306_init,
    .deinit = ssd1306_deinit,
    .set_window = ssd1306_set_window,
    .write_data = ssd1306_write_data,
    .set_contrast = ssd1306_set_contrast,
    .set_display_on = ssd1306_set_display_on,
    .set_invert = ssd1306_set_invert,
};
