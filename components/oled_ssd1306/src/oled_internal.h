/**
 * @file oled_internal.h
 * @brief Internal helpers shared by the display core source files.
 */
#ifndef OLED_INTERNAL_H
#define OLED_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "oled_display.h"

bool oled_display_ready(const oled_display_t *display);
bool oled_is_valid_font(uint8_t font_size);

/** Map logical (rotated) coordinates to physical framebuffer coordinates. */
void oled_logical_to_physical(const oled_display_t *display, int32_t lx, int32_t ly, int32_t *px, int32_t *py);

/** Set/get a logical pixel with clipping (no-op/false when out of bounds). */
void oled_fb_set_pixel(oled_display_t *display, int32_t lx, int32_t ly, bool on);
bool oled_fb_get_pixel(const oled_display_t *display, int32_t lx, int32_t ly);

/** Set/get a physical pixel with clipping. */
void oled_fb_set_physical(oled_display_t *display, int32_t px, int32_t py, bool on);

#endif /* OLED_INTERNAL_H */
