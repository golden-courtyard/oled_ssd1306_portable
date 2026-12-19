/**
 * @file oled_display.h
 * @brief Hardware-independent OLED display core.
 *
 * Owns the 1 bpp framebuffer (provided by the caller), clipping, rotation,
 * fonts, text, geometric primitives and refresh logic.  The display core
 * talks to hardware only through an oled_panel_t.
 *
 * This header is pure C and must not include STM32, ESP-IDF or FreeRTOS headers.
 */
#ifndef OLED_DISPLAY_H
#define OLED_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "oled_err.h"
#include "oled_panel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Font size values kept compatible with the original OLED_8X16/OLED_6X8 macros. */
#define OLED_FONT_6X8 6u
#define OLED_FONT_8X16 8u

/* Fill mode values kept compatible with the original OLED_UNFILLED/OLED_FILLED. */
#define OLED_UNFILLED 0u
#define OLED_FILLED 1u

typedef enum {
    OLED_ROTATION_0 = 0,
    OLED_ROTATION_90 = 90,
    OLED_ROTATION_180 = 180,
    OLED_ROTATION_270 = 270,
} oled_rotation_t;

typedef struct oled_display {
    oled_panel_t *panel;
    uint8_t *framebuffer;      /**< Owned by the caller, page-major fb[page * stride + x]. */
    size_t framebuffer_size;
    uint16_t width;            /**< Physical width. */
    uint16_t height;           /**< Physical height. */
    uint16_t pages;            /**< height / 8. */
    uint16_t stride;           /**< Bytes per page, equal to physical width. */
    oled_rotation_t rotation;
    bool initialized;
} oled_display_t;

/** Number of framebuffer bytes needed for a width x height panel. */
size_t oled_display_framebuffer_size(uint16_t width, uint16_t height);

/**
 * Bind a display object to a configured panel and a caller-provided
 * framebuffer, clear the framebuffer and initialize the panel.
 * The caller keeps ownership of the framebuffer.
 */
oled_err_t oled_display_init(oled_display_t *display,
                             oled_panel_t *panel,
                             uint8_t *framebuffer,
                             size_t framebuffer_size,
                             oled_rotation_t rotation);

/** Turn the panel display off and detach; does not free the framebuffer. */
oled_err_t oled_display_deinit(oled_display_t *display);

/** Logical dimensions (swapped for 90/270 degree rotation). */
uint16_t oled_display_width(const oled_display_t *display);
uint16_t oled_display_height(const oled_display_t *display);

oled_err_t oled_display_set_rotation(oled_display_t *display, oled_rotation_t rotation);

/* Framebuffer operations (call oled_display_flush* to send them to the panel). */
void oled_display_clear(oled_display_t *display);
void oled_display_clear_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height);
void oled_display_invert(oled_display_t *display);
void oled_display_invert_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height);

/**
 * Refresh the whole screen with a single window command transaction followed
 * by a single contiguous data transaction.
 */
oled_err_t oled_display_flush(oled_display_t *display);

/**
 * Refresh a rectangular area (logical coordinates).  The area is clipped to
 * the screen and rounded to page boundaries; one command transaction sets the
 * window and one data transaction is sent per touched page.
 */
oled_err_t oled_display_flush_area(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height);

/* Panel controls. */
oled_err_t oled_display_set_contrast(oled_display_t *display, uint8_t contrast);
oled_err_t oled_display_set_display_on(oled_display_t *display, bool on);
oled_err_t oled_display_set_inverted(oled_display_t *display, bool invert);

/* Drawing primitives (coordinates are logical pixels, clipped to the screen). */
void oled_display_draw_point(oled_display_t *display, int16_t x, int16_t y);
void oled_display_clear_point(oled_display_t *display, int16_t x, int16_t y);
uint8_t oled_display_get_point(const oled_display_t *display, int16_t x, int16_t y);

void oled_display_draw_line(oled_display_t *display, int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void oled_display_draw_rectangle(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height, uint8_t is_filled);
void oled_display_draw_triangle(oled_display_t *display, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t is_filled);
void oled_display_draw_circle(oled_display_t *display, int16_t x, int16_t y, uint16_t radius, uint8_t is_filled);
void oled_display_draw_ellipse(oled_display_t *display, int16_t x, int16_t y, uint16_t a, uint16_t b, uint8_t is_filled);
void oled_display_draw_arc(oled_display_t *display, int16_t x, int16_t y, uint16_t radius, int16_t start_angle, int16_t end_angle, uint8_t is_filled);
void oled_display_draw_image(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height, const uint8_t *image);

/* Text (UTF-8 input, ASCII + 16x16 Chinese glyph table). */
void oled_display_draw_char(oled_display_t *display, int16_t x, int16_t y, char ch, uint8_t font_size);
void oled_display_draw_text(oled_display_t *display, int16_t x, int16_t y, const char *utf8_text, uint8_t font_size);
void oled_display_draw_uint(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size);
void oled_display_draw_int(oled_display_t *display, int16_t x, int16_t y, int32_t number, uint8_t length, uint8_t font_size);
void oled_display_draw_hex(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size);
void oled_display_draw_bin(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size);
void oled_display_draw_float(oled_display_t *display, int16_t x, int16_t y, double number, uint8_t int_length, uint8_t frac_length, uint8_t font_size);
#if defined(__GNUC__) || defined(__clang__)
void oled_display_printf(oled_display_t *display, int16_t x, int16_t y, uint8_t font_size, const char *format, ...)
    __attribute__((format(printf, 5, 6)));
#else
void oled_display_printf(oled_display_t *display, int16_t x, int16_t y, uint8_t font_size, const char *format, ...);
#endif

/** Direct access to the framebuffer (mainly for tests/diagnostics). */
const uint8_t *oled_display_get_framebuffer(const oled_display_t *display);

#ifdef __cplusplus
}
#endif

#endif /* OLED_DISPLAY_H */
