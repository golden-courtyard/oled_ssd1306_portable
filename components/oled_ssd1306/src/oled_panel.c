/**
 * @file oled_panel.c
 * @brief Generic panel wrapper that delegates to a panel ops table.
 */
#include <string.h>

#include "oled_panel.h"

oled_err_t oled_panel_configure(oled_panel_t *panel,
                                oled_transport_t transport,
                                const oled_panel_config_t *config,
                                const oled_panel_ops_t *ops)
{
    if (panel == NULL || config == NULL || ops == NULL || ops->init == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (transport.ops == NULL || transport.ops->send_cmd == NULL || transport.ops->send_data == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    /* Address must be a usable 7-bit I2C address (0x08..0x77).
     * 0x78..0x7F are reserved by the I2C spec and 0x78 is the 8-bit form of 0x3C. */
    if (config->address < 0x08u || config->address > 0x77u) {
        return OLED_ERR_INVALID_ARG;
    }
    if (config->width == 0u || config->width > OLED_MAX_WIDTH) {
        return OLED_ERR_INVALID_ARG;
    }
    if (config->height < 8u || config->height > OLED_MAX_HEIGHT || (config->height % 8u) != 0u) {
        return OLED_ERR_INVALID_ARG;
    }
    if ((uint32_t)config->col_offset + config->width > OLED_PANEL_MAX_COLUMNS) {
        return OLED_ERR_INVALID_ARG;
    }
    if ((uint32_t)config->page_offset + (config->height / 8u) > OLED_MAX_PAGES) {
        return OLED_ERR_INVALID_ARG;
    }

    memset(panel, 0, sizeof(*panel));
    panel->transport = transport;
    panel->config = *config;
    if (panel->config.timeout_ms == 0u) {
        panel->config.timeout_ms = OLED_DEFAULT_TIMEOUT_MS;
    }
    if (panel->config.com_pins == 0u) {
        panel->config.com_pins = (panel->config.height > 32u) ? 0x12u : 0x02u;
    }
    panel->transport.timeout_ms = panel->config.timeout_ms;
    panel->ops = ops;
    panel->priv = NULL;
    panel->configured = true;
    panel->initialized = false;
    return OLED_OK;
}

oled_err_t oled_panel_init(oled_panel_t *panel)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->init == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    oled_err_t err = panel->ops->init(panel);
    panel->initialized = (err == OLED_OK);
    return err;
}

oled_err_t oled_panel_deinit(oled_panel_t *panel)
{
    if (panel == NULL || !panel->configured) {
        return OLED_ERR_INVALID_STATE;
    }
    oled_err_t err = OLED_OK;
    if (panel->initialized && panel->ops != NULL && panel->ops->deinit != NULL) {
        err = panel->ops->deinit(panel);
    }
    panel->initialized = false;
    return err;
}

oled_err_t oled_panel_set_window(oled_panel_t *panel, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->set_window == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    if (w == 0u || h == 0u || (y % 8u) != 0u || (h % 8u) != 0u) {
        return OLED_ERR_INVALID_ARG;
    }
    if ((uint32_t)x + w > panel->config.width ||
        (uint32_t)y + h > panel->config.height) {
        return OLED_ERR_INVALID_ARG;
    }
    return panel->ops->set_window(panel, x, y, w, h);
}

oled_err_t oled_panel_write_data(oled_panel_t *panel, const uint8_t *data, size_t len)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->write_data == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    if (data == NULL && len != 0u) {
        return OLED_ERR_INVALID_ARG;
    }
    return panel->ops->write_data(panel, data, len);
}

oled_err_t oled_panel_set_contrast(oled_panel_t *panel, uint8_t contrast)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->set_contrast == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    return panel->ops->set_contrast(panel, contrast);
}

oled_err_t oled_panel_set_display_on(oled_panel_t *panel, bool on)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->set_display_on == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    return panel->ops->set_display_on(panel, on);
}

oled_err_t oled_panel_set_invert(oled_panel_t *panel, bool invert)
{
    if (panel == NULL || !panel->configured || panel->ops == NULL || panel->ops->set_invert == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    return panel->ops->set_invert(panel, invert);
}
