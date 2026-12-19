/**
 * @file oled_display.c
 * @brief Display core: framebuffer, clipping, rotation, refresh and controls.
 */
#include <string.h>

#include "oled_display.h"
#include "oled_internal.h"

const char *oled_err_to_name(oled_err_t err)
{
    switch (err) {
    case OLED_OK:
        return "OK";
    case OLED_ERR_INVALID_ARG:
        return "INVALID_ARG";
    case OLED_ERR_INVALID_STATE:
        return "INVALID_STATE";
    case OLED_ERR_TIMEOUT:
        return "TIMEOUT";
    case OLED_ERR_NACK:
        return "NACK";
    case OLED_ERR_IO:
        return "IO";
    case OLED_ERR_LOCK:
        return "LOCK";
    case OLED_ERR_NO_MEM:
        return "NO_MEM";
    case OLED_ERR_UNSUPPORTED:
        return "UNSUPPORTED";
    case OLED_ERR_BUFFER_TOO_SMALL:
        return "BUFFER_TOO_SMALL";
    default:
        return "UNKNOWN";
    }
}

size_t oled_display_framebuffer_size(uint16_t width, uint16_t height)
{
    if (width == 0u || width > OLED_MAX_WIDTH || height < 8u || height > OLED_MAX_HEIGHT ||
        (height % 8u) != 0u) {
        return 0u;
    }
    return (size_t)(height / 8u) * (size_t)width;
}

bool oled_display_ready(const oled_display_t *display)
{
    return display != NULL && display->initialized && display->panel != NULL &&
           display->framebuffer != NULL;
}

bool oled_is_valid_font(uint8_t font_size)
{
    return font_size == OLED_FONT_6X8 || font_size == OLED_FONT_8X16;
}

static bool oled_rotation_valid(oled_rotation_t rotation)
{
    return rotation == OLED_ROTATION_0 || rotation == OLED_ROTATION_90 ||
           rotation == OLED_ROTATION_180 || rotation == OLED_ROTATION_270;
}

static bool oled_rotation_swaps_axes(const oled_display_t *display)
{
    return display->rotation == OLED_ROTATION_90 || display->rotation == OLED_ROTATION_270;
}

uint16_t oled_display_width(const oled_display_t *display)
{
    if (display == NULL) {
        return 0u;
    }
    return oled_rotation_swaps_axes(display) ? display->height : display->width;
}

uint16_t oled_display_height(const oled_display_t *display)
{
    if (display == NULL) {
        return 0u;
    }
    return oled_rotation_swaps_axes(display) ? display->width : display->height;
}

void oled_logical_to_physical(const oled_display_t *display, int32_t lx, int32_t ly, int32_t *px, int32_t *py)
{
    int32_t w = (int32_t)display->width;
    int32_t h = (int32_t)display->height;
    switch (display->rotation) {
    case OLED_ROTATION_90:
        *px = w - 1 - ly;
        *py = lx;
        break;
    case OLED_ROTATION_180:
        *px = w - 1 - lx;
        *py = h - 1 - ly;
        break;
    case OLED_ROTATION_270:
        *px = ly;
        *py = h - 1 - lx;
        break;
    case OLED_ROTATION_0:
    default:
        *px = lx;
        *py = ly;
        break;
    }
}

void oled_fb_set_physical(oled_display_t *display, int32_t px, int32_t py, bool on)
{
    if (display == NULL || display->framebuffer == NULL) {
        return;
    }
    if (px < 0 || py < 0 || px >= (int32_t)display->width || py >= (int32_t)display->height) {
        return;
    }
    uint8_t *cell = &display->framebuffer[(size_t)(py / 8) * display->stride + (size_t)px];
    uint8_t mask = (uint8_t)(1u << (py % 8));
    if (on) {
        *cell |= mask;
    } else {
        *cell &= (uint8_t)~mask;
    }
}

void oled_fb_set_pixel(oled_display_t *display, int32_t lx, int32_t ly, bool on)
{
    if (!oled_display_ready(display)) {
        return;
    }
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (lx < 0 || ly < 0 || lx >= lw || ly >= lh) {
        return;
    }
    int32_t px = 0, py = 0;
    oled_logical_to_physical(display, lx, ly, &px, &py);
    oled_fb_set_physical(display, px, py, on);
}

bool oled_fb_get_pixel(const oled_display_t *display, int32_t lx, int32_t ly)
{
    if (!oled_display_ready(display)) {
        return false;
    }
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (lx < 0 || ly < 0 || lx >= lw || ly >= lh) {
        return false;
    }
    int32_t px = 0, py = 0;
    oled_logical_to_physical(display, lx, ly, &px, &py);
    if (px < 0 || py < 0 || px >= (int32_t)display->width || py >= (int32_t)display->height) {
        return false;
    }
    const uint8_t *cell = &display->framebuffer[(size_t)(py / 8) * display->stride + (size_t)px];
    return ((*cell >> (py % 8)) & 0x01u) != 0u;
}

const uint8_t *oled_display_get_framebuffer(const oled_display_t *display)
{
    if (display == NULL) {
        return NULL;
    }
    return display->framebuffer;
}

oled_err_t oled_display_init(oled_display_t *display,
                             oled_panel_t *panel,
                             uint8_t *framebuffer,
                             size_t framebuffer_size,
                             oled_rotation_t rotation)
{
    if (display == NULL || panel == NULL || framebuffer == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (!panel->configured || panel->ops == NULL) {
        return OLED_ERR_INVALID_STATE;
    }
    if (!oled_rotation_valid(rotation)) {
        return OLED_ERR_INVALID_ARG;
    }
    uint16_t width = panel->config.width;
    uint16_t height = panel->config.height;
    uint16_t pages = (uint16_t)(height / 8u);
    size_t required = (size_t)pages * (size_t)width;
    if (framebuffer_size < required) {
        return OLED_ERR_BUFFER_TOO_SMALL;
    }

    memset(display, 0, sizeof(*display));
    display->panel = panel;
    display->framebuffer = framebuffer;
    display->framebuffer_size = framebuffer_size;
    display->width = width;
    display->height = height;
    display->pages = pages;
    display->stride = width;
    display->rotation = rotation;
    display->initialized = false;
    memset(framebuffer, 0, required);

    oled_err_t err = oled_transport_lock(&panel->transport);
    if (err != OLED_OK) {
        return err;
    }
    err = oled_panel_init(panel);
    oled_transport_unlock(&panel->transport);
    if (err != OLED_OK) {
        return err;
    }
    display->initialized = true;
    return OLED_OK;
}

oled_err_t oled_display_deinit(oled_display_t *display)
{
    if (display == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (!display->initialized || display->panel == NULL) {
        display->initialized = false;
        return OLED_OK;
    }
    oled_err_t err = oled_transport_lock(&display->panel->transport);
    if (err == OLED_OK) {
        err = oled_panel_deinit(display->panel);
        oled_transport_unlock(&display->panel->transport);
    }
    display->initialized = false;
    return err;
}

oled_err_t oled_display_set_rotation(oled_display_t *display, oled_rotation_t rotation)
{
    if (display == NULL || !oled_rotation_valid(rotation)) {
        return OLED_ERR_INVALID_ARG;
    }
    if (!display->initialized) {
        return OLED_ERR_INVALID_STATE;
    }
    display->rotation = rotation;
    return OLED_OK;
}

void oled_display_clear(oled_display_t *display)
{
    if (!oled_display_ready(display)) {
        return;
    }
    memset(display->framebuffer, 0, (size_t)display->pages * display->stride);
}

void oled_display_clear_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    if (!oled_display_ready(display) || width == 0u || height == 0u) {
        return;
    }
    int32_t x0 = x;
    int32_t y0 = y;
    int32_t x1 = (int32_t)x + (int32_t)width - 1;
    int32_t y1 = (int32_t)y + (int32_t)height - 1;
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (x1 < 0 || y1 < 0 || x0 >= lw || y0 >= lh) {
        return;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= lw) x1 = lw - 1;
    if (y1 >= lh) y1 = lh - 1;
    for (int32_t ly = y0; ly <= y1; ly++) {
        for (int32_t lx = x0; lx <= x1; lx++) {
            oled_fb_set_pixel(display, lx, ly, false);
        }
    }
}

void oled_display_invert(oled_display_t *display)
{
    if (!oled_display_ready(display)) {
        return;
    }
    size_t count = (size_t)display->pages * display->stride;
    for (size_t i = 0; i < count; i++) {
        display->framebuffer[i] ^= 0xFFu;
    }
}

void oled_display_invert_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    if (!oled_display_ready(display) || width == 0u || height == 0u) {
        return;
    }
    int32_t x0 = x;
    int32_t y0 = y;
    int32_t x1 = (int32_t)x + (int32_t)width - 1;
    int32_t y1 = (int32_t)y + (int32_t)height - 1;
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (x1 < 0 || y1 < 0 || x0 >= lw || y0 >= lh) {
        return;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= lw) x1 = lw - 1;
    if (y1 >= lh) y1 = lh - 1;
    for (int32_t ly = y0; ly <= y1; ly++) {
        for (int32_t lx = x0; lx <= x1; lx++) {
            bool current = oled_fb_get_pixel(display, lx, ly);
            oled_fb_set_pixel(display, lx, ly, !current);
        }
    }
}

oled_err_t oled_display_flush(oled_display_t *display)
{
    if (!oled_display_ready(display)) {
        return OLED_ERR_INVALID_STATE;
    }
    oled_panel_t *panel = display->panel;
    oled_err_t err = oled_transport_lock(&panel->transport);
    if (err != OLED_OK) {
        return err;
    }
    err = oled_panel_set_window(panel, 0u, 0u, display->width, display->height);
    if (err == OLED_OK) {
        err = oled_panel_write_data(panel, display->framebuffer,
                                    (size_t)display->pages * (size_t)display->stride);
    }
    oled_transport_unlock(&panel->transport);
    return err;
}

oled_err_t oled_display_flush_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    if (!oled_display_ready(display)) {
        return OLED_ERR_INVALID_STATE;
    }
    if (width == 0u || height == 0u) {
        return OLED_OK;
    }

    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    int32_t x0 = x;
    int32_t y0 = y;
    int32_t x1 = (int32_t)x + (int32_t)width - 1;
    int32_t y1 = (int32_t)y + (int32_t)height - 1;
    if (x1 < 0 || y1 < 0 || x0 >= lw || y0 >= lh) {
        return OLED_OK;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= lw) x1 = lw - 1;
    if (y1 >= lh) y1 = lh - 1;

    int32_t px_a = 0, py_a = 0, px_b = 0, py_b = 0;
    oled_logical_to_physical(display, x0, y0, &px_a, &py_a);
    oled_logical_to_physical(display, x1, y1, &px_b, &py_b);
    int32_t px0 = (px_a < px_b) ? px_a : px_b;
    int32_t px1 = (px_a < px_b) ? px_b : px_a;
    int32_t py0 = (py_a < py_b) ? py_a : py_b;
    int32_t py1 = (py_a < py_b) ? py_b : py_a;
    if (px0 < 0) px0 = 0;
    if (py0 < 0) py0 = 0;
    if (px1 >= (int32_t)display->width) px1 = (int32_t)display->width - 1;
    if (py1 >= (int32_t)display->height) py1 = (int32_t)display->height - 1;
    if (px0 > px1 || py0 > py1) {
        return OLED_OK;
    }

    uint16_t page0 = (uint16_t)(py0 / 8);
    uint16_t page1 = (uint16_t)(py1 / 8);
    uint16_t col0 = (uint16_t)px0;
    uint16_t col_count = (uint16_t)(px1 - px0 + 1);
    uint16_t row_count = (uint16_t)(page1 - page0 + 1);

    oled_panel_t *panel = display->panel;
    oled_err_t err = oled_transport_lock(&panel->transport);
    if (err != OLED_OK) {
        return err;
    }
    err = oled_panel_set_window(panel, col0, (uint16_t)(page0 * 8u), col_count, (uint16_t)(row_count * 8u));
    if (err == OLED_OK) {
        for (uint16_t page = page0; page <= page1; page++) {
            const uint8_t *row = display->framebuffer + (size_t)page * display->stride + col0;
            err = oled_panel_write_data(panel, row, col_count);
            if (err != OLED_OK) {
                break;
            }
        }
    }
    oled_transport_unlock(&panel->transport);
    return err;
}

oled_err_t oled_display_set_contrast(oled_display_t *display, uint8_t contrast)
{
    if (!oled_display_ready(display)) {
        return OLED_ERR_INVALID_STATE;
    }
    return oled_panel_set_contrast(display->panel, contrast);
}

oled_err_t oled_display_set_display_on(oled_display_t *display, bool on)
{
    if (!oled_display_ready(display)) {
        return OLED_ERR_INVALID_STATE;
    }
    return oled_panel_set_display_on(display->panel, on);
}

oled_err_t oled_display_set_inverted(oled_display_t *display, bool invert)
{
    if (!oled_display_ready(display)) {
        return OLED_ERR_INVALID_STATE;
    }
    return oled_panel_set_invert(display->panel, invert);
}

void oled_display_draw_point(oled_display_t *display, int16_t x, int16_t y)
{
    oled_fb_set_pixel(display, x, y, true);
}

void oled_display_clear_point(oled_display_t *display, int16_t x, int16_t y)
{
    oled_fb_set_pixel(display, x, y, false);
}

uint8_t oled_display_get_point(const oled_display_t *display, int16_t x, int16_t y)
{
    return oled_fb_get_pixel(display, x, y) ? 1u : 0u;
}
