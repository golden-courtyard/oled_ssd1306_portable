/**
 * @file oled_font.h
 * @brief Font and image data declarations (UTF-8 based).
 *
 * The font data was converted from the original GB2312 OLED_Data.c of the
 * Jiangxie Keji OLED-V2.0 project.  Storage format is unchanged:
 *   - ASCII 8x16 / 6x8 arrays, one entry per printable character 0x20..0x7E.
 *   - Chinese 16x16 cells with a UTF-8 index (max 4 bytes + NUL) and
 *     32 bytes (2 pages x 16 columns, bit0 = top).
 *   - The last Chinese cell has an empty index and is the fallback glyph.
 *
 * This header is pure C and must not include STM32, ESP-IDF or FreeRTOS headers.
 */
#ifndef OLED_FONT_H
#define OLED_FONT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OLED_FONT_ASCII_FIRST 0x20u
#define OLED_FONT_ASCII_LAST 0x7Eu
#define OLED_FONT_ASCII_COUNT (OLED_FONT_ASCII_LAST - OLED_FONT_ASCII_FIRST + 1u)

/** One 16x16 full-width glyph, indexed by its UTF-8 string. */
typedef struct {
    char Index[5];      /**< UTF-8 string, up to 4 bytes + NUL */
    uint8_t Data[32];   /**< 2 pages x 16 columns, bit0 = top */
} oled_font_cell_t;

extern const uint8_t oled_font_ascii_8x16[OLED_FONT_ASCII_COUNT][16];
extern const uint8_t oled_font_ascii_6x8[OLED_FONT_ASCII_COUNT][6];

/** Ends with a sentinel cell whose Index[0] == '\0' (default glyph). */
extern const oled_font_cell_t oled_font_cn_16x16[];

/** 16x16 test image (a box with a diode symbol) from the original project. */
extern const uint8_t oled_image_diode[];

#ifdef __cplusplus
}
#endif

#endif /* OLED_FONT_H */
