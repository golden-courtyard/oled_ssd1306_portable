/**
 * @file oled_text.c
 * @brief UTF-8 text rendering, numeric formatting and printf support.
 */
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "oled_display.h"
#include "oled_font.h"
#include "oled_internal.h"

#define OLED_PRINTF_BUFFER_SIZE 192u

static const oled_font_cell_t *oled_find_cn_glyph(const char *utf8)
{
    const oled_font_cell_t *fallback = NULL;
    for (size_t i = 0;; i++) {
        const char *index = oled_font_cn_16x16[i].Index;
        if (index[0] == '\0') {
            fallback = &oled_font_cn_16x16[i];
            break;
        }
        if (strcmp(index, utf8) == 0) {
            return &oled_font_cn_16x16[i];
        }
    }
    return fallback;
}

/**
 * Decode one UTF-8 character.  Returns 1..4, or 0 for an invalid/truncated
 * sequence (the caller should advance by one byte).
 */
static size_t oled_decode_utf8(const char *text, char out[5])
{
    const unsigned char *s = (const unsigned char *)text;
    unsigned char c = s[0];
    size_t len;
    if (c < 0x80u) {
        len = 1;
    } else if ((c & 0xE0u) == 0xC0u) {
        len = 2;
    } else if ((c & 0xF0u) == 0xE0u) {
        len = 3;
    } else if ((c & 0xF8u) == 0xF0u) {
        len = 4;
    } else {
        return 0;
    }
    for (size_t i = 1; i < len; i++) {
        if (s[i] == 0u || (s[i] & 0xC0u) != 0x80u) {
            return 0;
        }
    }
    memcpy(out, s, len);
    out[len] = '\0';
    return len;
}

void oled_display_draw_char(oled_display_t *display, int16_t x, int16_t y, char ch, uint8_t font_size)
{
    if (!oled_display_ready(display)) {
        return;
    }
    unsigned char uc = (unsigned char)ch;
    if (uc < OLED_FONT_ASCII_FIRST || uc > OLED_FONT_ASCII_LAST) {
        return;
    }
    uint8_t index = (uint8_t)(uc - OLED_FONT_ASCII_FIRST);
    if (font_size == OLED_FONT_8X16) {
        oled_display_draw_image(display, x, y, 8u, 16u, oled_font_ascii_8x16[index]);
    } else if (font_size == OLED_FONT_6X8) {
        oled_display_draw_image(display, x, y, 6u, 8u, oled_font_ascii_6x8[index]);
    }
}

void oled_display_draw_text(oled_display_t *display, int16_t x, int16_t y, const char *utf8_text, uint8_t font_size)
{
    if (!oled_display_ready(display) || utf8_text == NULL || !oled_is_valid_font(font_size)) {
        return;
    }
    int32_t x_offset = 0;
    const char *p = utf8_text;
    while (*p != '\0') {
        char single[5];
        size_t len = oled_decode_utf8(p, single);
        if (len == 0u) {
            p++;
            continue;
        }
        p += len;
        if (len == 1u) {
            unsigned char uc = (unsigned char)single[0];
            if (uc < OLED_FONT_ASCII_FIRST || uc > OLED_FONT_ASCII_LAST) {
                continue;
            }
            oled_display_draw_char(display, (int16_t)((int32_t)x + x_offset), y, single[0], font_size);
            x_offset += (int32_t)font_size;
        } else {
            const oled_font_cell_t *cell = oled_find_cn_glyph(single);
            if (font_size == OLED_FONT_8X16) {
                oled_display_draw_image(display, (int16_t)((int32_t)x + x_offset), y, 16u, 16u, cell->Data);
                x_offset += 16;
            } else {
                oled_display_draw_char(display, (int16_t)((int32_t)x + x_offset), y, '?', OLED_FONT_6X8);
                x_offset += (int32_t)OLED_FONT_6X8;
            }
        }
        if (x_offset > 32767) {
            break;
        }
    }
}

static void oled_draw_uint_base(oled_display_t *display, int32_t x, int16_t y, uint32_t number,
                                uint8_t length, uint8_t font_size, uint32_t base, uint8_t max_digits)
{
    if (!oled_display_ready(display) || !oled_is_valid_font(font_size) || length == 0u) {
        return;
    }
    if (length > max_digits) {
        length = max_digits;
    }
    char digits[32];
    for (uint8_t i = 0; i < length; i++) {
        uint32_t digit = number % base;
        number /= base;
        digits[length - 1u - i] = (digit < 10u) ? (char)('0' + digit) : (char)('A' + (digit - 10u));
    }
    for (uint8_t i = 0; i < length; i++) {
        oled_display_draw_char(display, (int16_t)(x + (int32_t)i * (int32_t)font_size), y, digits[i], font_size);
    }
}

void oled_display_draw_uint(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size)
{
    oled_draw_uint_base(display, x, y, number, length, font_size, 10u, 10u);
}

void oled_display_draw_int(oled_display_t *display, int16_t x, int16_t y, int32_t number, uint8_t length, uint8_t font_size)
{
    if (!oled_display_ready(display) || !oled_is_valid_font(font_size)) {
        return;
    }
    char sign = '+';
    uint32_t magnitude;
    if (number < 0) {
        sign = '-';
        magnitude = (uint32_t)(-(int64_t)number);
    } else {
        magnitude = (uint32_t)number;
    }
    oled_display_draw_char(display, x, y, sign, font_size);
    oled_draw_uint_base(display, (int32_t)x + (int32_t)font_size, y, magnitude, length, font_size, 10u, 10u);
}

void oled_display_draw_hex(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size)
{
    oled_draw_uint_base(display, x, y, number, length, font_size, 16u, 8u);
}

void oled_display_draw_bin(oled_display_t *display, int16_t x, int16_t y, uint32_t number, uint8_t length, uint8_t font_size)
{
    oled_draw_uint_base(display, x, y, number, length, font_size, 2u, 32u);
}

void oled_display_draw_float(oled_display_t *display, int16_t x, int16_t y, double number,
                             uint8_t int_length, uint8_t frac_length, uint8_t font_size)
{
    if (!oled_display_ready(display) || !oled_is_valid_font(font_size)) {
        return;
    }
    if (int_length > 10u) {
        int_length = 10u;
    }
    if (frac_length > 9u) {
        frac_length = 9u;
    }

    char sign = '+';
    if (number < 0.0) {
        sign = '-';
        number = -number;
    }
    if (number > 4294967295.0) {
        number = 4294967295.0;
    }
    oled_display_draw_char(display, x, y, sign, font_size);

    uint32_t int_num = (uint32_t)number;
    double fraction = number - (double)int_num;
    uint32_t pow10 = 1u;
    for (uint8_t i = 0; i < frac_length; i++) {
        pow10 *= 10u;
    }
    uint32_t fra_num = (uint32_t)round(fraction * (double)pow10);
    if (fra_num >= pow10) {
        fra_num -= pow10;
        int_num += 1u;
    }

    int32_t font = (int32_t)font_size;
    oled_draw_uint_base(display, (int32_t)x + font, y, int_num, int_length, font_size, 10u, 10u);
    oled_display_draw_char(display, (int16_t)((int32_t)x + ((int32_t)int_length + 1) * font), y, '.', font_size);
    oled_draw_uint_base(display, (int32_t)x + ((int32_t)int_length + 2) * font, y, fra_num, frac_length, font_size, 10u, 10u);
}

void oled_display_printf(oled_display_t *display, int16_t x, int16_t y, uint8_t font_size, const char *format, ...)
{
    if (!oled_display_ready(display) || format == NULL) {
        return;
    }
    char buffer[OLED_PRINTF_BUFFER_SIZE];
    va_list args;
    va_start(args, format);
    (void)vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    oled_display_draw_text(display, x, y, buffer, font_size);
}
