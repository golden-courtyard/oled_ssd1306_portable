/**
 * @file test_oled.c
 * @brief Host-side unit tests for the hardware-independent OLED core.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "oled_display.h"
#include "oled_font.h"
#include "oled_panel.h"
#include "oled_transport.h"
#include "sim_transport.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

typedef struct {
    sim_transport_t sim;
    oled_panel_t panel;
    oled_display_t display;
    uint8_t fb[1024];
} test_ctx_t;

static test_ctx_t g_a;
static test_ctx_t g_b;

static const oled_font_cell_t *test_find_cn(const char *s)
{
    for (size_t i = 0;; i++) {
        if (oled_font_cn_16x16[i].Index[0] == '\0') {
            return &oled_font_cn_16x16[i];
        }
        if (strcmp(oled_font_cn_16x16[i].Index, s) == 0) {
            return &oled_font_cn_16x16[i];
        }
    }
}

static oled_err_t ctx_init_with(test_ctx_t *c, uint16_t w, uint16_t h, oled_rotation_t rot,
                                uint32_t timeout_ms, uint8_t address, uint8_t col_offset)
{
    sim_reset(&c->sim);
    memset(c->fb, 0xAA, sizeof(c->fb));
    oled_transport_t tr = {
        .ops = &sim_transport_ops,
        .ctx = &c->sim,
        .timeout_ms = timeout_ms,
    };
    oled_panel_config_t pc = {0};
    pc.address = address;
    pc.width = w;
    pc.height = h;
    pc.col_offset = col_offset;
    pc.page_offset = 0;
    pc.contrast = 0xCF;
    pc.com_pins = 0;
    pc.mirror_x = false;
    pc.mirror_y = false;
    pc.timeout_ms = timeout_ms;
    oled_err_t err = oled_panel_configure(&c->panel, tr, &pc, &oled_ssd1306_ops);
    if (err != OLED_OK) {
        return err;
    }
    size_t fb_size = oled_display_framebuffer_size(w, h);
    return oled_display_init(&c->display, &c->panel, c->fb, fb_size, rot);
}

static oled_err_t ctx_init(test_ctx_t *c, uint16_t w, uint16_t h)
{
    return ctx_init_with(c, w, h, OLED_ROTATION_0, 1000u, 0x3Cu, 0u);
}

static const uint8_t *frame_payload(const sim_transport_t *sim, int index, size_t *len)
{
    if (len != NULL) {
        *len = 0;
    }
    if (index < 0 || index >= sim->frame_count) {
        return NULL;
    }
    if (len != NULL) {
        *len = sim->frame_len[index] - 1u;
    }
    return &sim->frames[index][1];
}

static void check_bitmap(oled_display_t *d, int x, int y, int w, int h,
                         const uint8_t *data, const char *label)
{
    int mismatches = 0;
    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            uint8_t byte = data[(py / 8) * w + px];
            bool expected = ((byte >> (py % 8)) & 1u) != 0u;
            bool actual = oled_display_get_point(d, (int16_t)(x + px), (int16_t)(y + py)) != 0u;
            if (expected != actual) {
                mismatches++;
            }
        }
    }
    g_checks++;
    if (mismatches != 0) {
        printf("  FAIL bitmap '%s' at (%d,%d) %dx%d: %d pixel mismatch(es)\n",
               label, x, y, w, h, mismatches);
        g_failures++;
    }
}

static void check_ascii(oled_display_t *d, int x, int y, char ch, uint8_t font)
{
    uint8_t index = (uint8_t)((unsigned char)ch - 0x20u);
    if (font == OLED_FONT_8X16) {
        check_bitmap(d, x, y, 8, 16, oled_font_ascii_8x16[index], "ascii 8x16");
    } else {
        check_bitmap(d, x, y, 6, 8, oled_font_ascii_6x8[index], "ascii 6x8");
    }
}

static void test_font_table(void)
{
    printf("[font_table]\n");
    CHECK(sizeof(oled_font_ascii_8x16) / sizeof(oled_font_ascii_8x16[0]) == 95u);
    CHECK(sizeof(oled_font_ascii_6x8) / sizeof(oled_font_ascii_6x8[0]) == 95u);

    size_t real = 0;
    for (size_t i = 0;; i++) {
        const oled_font_cell_t *cell = &oled_font_cn_16x16[i];
        if (cell->Index[0] == '\0') {
            CHECK(i == 6u);
            break;
        }
        real++;
        size_t len = strlen(cell->Index);
        CHECK(len == 3u);
        if (len == 3u) {
            CHECK(((unsigned char)cell->Index[0] & 0xF0u) == 0xE0u);
            CHECK(((unsigned char)cell->Index[1] & 0xC0u) == 0x80u);
            CHECK(((unsigned char)cell->Index[2] & 0xC0u) == 0x80u);
        }
    }
    CHECK(real == 6u);

    /* GB2312 CA C0 -> UTF-8 E4 B8 96 */
    CHECK(strcmp(test_find_cn("\xE4\xB8\x96")->Index, "\xE4\xB8\x96") == 0);
    CHECK(strcmp(test_find_cn("\xE7\x95\x8C")->Index, "\xE7\x95\x8C") == 0);
    CHECK(strcmp(test_find_cn("\xEF\xBC\x8C")->Index, "\xEF\xBC\x8C") == 0);
    CHECK(strcmp(test_find_cn("\xE3\x80\x82")->Index, "\xE3\x80\x82") == 0);
    CHECK(strcmp(test_find_cn("\xE4\xBD\xA0")->Index, "\xE4\xBD\xA0") == 0);
    CHECK(strcmp(test_find_cn("\xE5\xA5\xBD")->Index, "\xE5\xA5\xBD") == 0);
    CHECK(test_find_cn("unknown")->Index[0] == '\0');

    static const uint8_t shi[32] = {
        0x20, 0x20, 0x20, 0xFE, 0x20, 0x20, 0xFF, 0x20, 0x20, 0x20, 0xFF, 0x20, 0x20, 0x20, 0x20, 0x00,
        0x00, 0x00, 0x00, 0x7F, 0x40, 0x40, 0x47, 0x44, 0x44, 0x44, 0x47, 0x40, 0x40, 0x40, 0x00, 0x00,
    };
    static const uint8_t jie[32] = {
        0x00, 0x00, 0x00, 0xFE, 0x92, 0x92, 0x92, 0xFE, 0x92, 0x92, 0x92, 0xFE, 0x00, 0x00, 0x00, 0x00,
        0x08, 0x08, 0x04, 0x84, 0x62, 0x1E, 0x01, 0x00, 0x01, 0xFE, 0x02, 0x04, 0x04, 0x08, 0x08, 0x00,
    };
    CHECK(memcmp(test_find_cn("\xE4\xB8\x96")->Data, shi, 32) == 0);
    CHECK(memcmp(test_find_cn("\xE7\x95\x8C")->Data, jie, 32) == 0);
    CHECK(oled_image_diode[0] == 0xFFu && oled_image_diode[1] == 0x01u);
}

static void test_init_frames(void)
{
    printf("[init_frames]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    CHECK(g_a.display.initialized);
    CHECK(g_a.display.width == 128u && g_a.display.height == 64u);
    CHECK(g_a.display.pages == 8u && g_a.display.stride == 128u);
    CHECK(g_a.sim.delay_calls >= 1 && g_a.sim.delay_total_ms >= 100u);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);
    CHECK(g_a.sim.frame_count == 11);

    size_t len0 = 0;
    const uint8_t *p0 = frame_payload(&g_a.sim, 0, &len0);
    CHECK(g_a.sim.frames[0][0] == 0x00u);
    CHECK(p0 != NULL && len0 >= 22u);
    CHECK(p0 != NULL && p0[0] == 0xAEu);
    int found_mux = 0, found_addr = 0, found_pump = 0, found_contrast = 0;
    for (size_t i = 0; p0 != NULL && i + 1 < len0; i++) {
        if (p0[i] == 0xA8u && p0[i + 1] == 0x3Fu) found_mux = 1;
        if (p0[i] == 0x20u && p0[i + 1] == 0x00u) found_addr = 1;
        if (p0[i] == 0x8Du && p0[i + 1] == 0x14u) found_pump = 1;
        if (p0[i] == 0x81u && p0[i + 1] == 0xCFu) found_contrast = 1;
    }
    CHECK(found_mux && found_addr && found_pump && found_contrast);

    static const uint8_t win[6] = {0x21, 0x00, 0x7F, 0x22, 0x00, 0x07};
    CHECK(sim_frame_equals(&g_a.sim, 1, 0x00u, win, sizeof(win)));

    static const uint8_t zeros[128] = {0};
    for (int f = 2; f <= 9; f++) {
        CHECK(sim_frame_equals(&g_a.sim, f, 0x40u, zeros, sizeof(zeros)));
    }
    static const uint8_t on = 0xAFu;
    CHECK(sim_frame_equals(&g_a.sim, 10, 0x00u, &on, 1u));
    CHECK(g_a.sim.cmd_tx_count == 3);
    CHECK(g_a.sim.data_tx_count == 8);

    int nonzero = 0;
    for (size_t i = 0; i < 1024u; i++) {
        if (g_a.fb[i] != 0u) nonzero++;
    }
    CHECK(nonzero == 0);
}

static void test_pixels_clipping_rotation(void)
{
    printf("[pixels_clipping_rotation]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    sim_reset(&g_a.sim);

    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, -1, 0);
    oled_display_draw_point(&g_a.display, 128, 0);
    oled_display_draw_point(&g_a.display, 0, -1);
    oled_display_draw_point(&g_a.display, 0, 64);
    oled_display_draw_point(&g_a.display, -32768, 32767);
    CHECK(oled_display_get_point(&g_a.display, -1, 0) == 0u);
    CHECK(oled_display_get_point(&g_a.display, 0, -1) == 0u);
    int any = 0;
    for (size_t i = 0; i < 1024u; i++) {
        if (g_a.fb[i] != 0u) any = 1;
    }
    CHECK(any == 0);

    oled_display_draw_point(&g_a.display, 0, 0);
    CHECK(oled_display_get_point(&g_a.display, 0, 0) == 1u);
    CHECK((g_a.fb[0] & 0x01u) == 0x01u);
    oled_display_draw_point(&g_a.display, 127, 63);
    CHECK(oled_display_get_point(&g_a.display, 127, 63) == 1u);
    CHECK((g_a.fb[7 * 128 + 127] & 0x80u) == 0x80u);
    oled_display_clear_point(&g_a.display, 0, 0);
    CHECK(oled_display_get_point(&g_a.display, 0, 0) == 0u);

    CHECK(oled_display_set_rotation(&g_a.display, OLED_ROTATION_180) == OLED_OK);
    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, 0, 0);
    CHECK((g_a.fb[7 * 128 + 127] & 0x80u) == 0x80u);
    CHECK(oled_display_get_point(&g_a.display, 0, 0) == 1u);
    CHECK(oled_display_width(&g_a.display) == 128u && oled_display_height(&g_a.display) == 64u);

    CHECK(oled_display_set_rotation(&g_a.display, OLED_ROTATION_90) == OLED_OK);
    CHECK(oled_display_width(&g_a.display) == 64u && oled_display_height(&g_a.display) == 128u);
    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, 0, 0);
    CHECK((g_a.fb[127] & 0x01u) == 0x01u);
    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, 63, 127);
    CHECK((g_a.fb[7 * 128 + 0] & 0x80u) == 0x80u);
    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, 64, 0);  /* logical width is 64 */
    oled_display_draw_point(&g_a.display, 0, 128); /* logical height is 128 */
    any = 0;
    for (size_t i = 0; i < 1024u; i++) {
        if (g_a.fb[i] != 0u) any = 1;
    }
    CHECK(any == 0);

    CHECK(oled_display_set_rotation(&g_a.display, OLED_ROTATION_270) == OLED_OK);
    oled_display_clear(&g_a.display);
    oled_display_draw_point(&g_a.display, 0, 0);
    CHECK((g_a.fb[7 * 128 + 0] & 0x80u) == 0x80u);
    CHECK(oled_display_set_rotation(&g_a.display, (oled_rotation_t)45) == OLED_ERR_INVALID_ARG);
    CHECK(oled_display_set_rotation(&g_a.display, OLED_ROTATION_0) == OLED_OK);

    /* clear_area / invert_area clip and transform like pixels */
    oled_display_clear(&g_a.display);
    oled_display_clear_area(&g_a.display, -10, -10, 20, 20);
    oled_display_invert_area(&g_a.display, -5, -5, 10, 10);
    CHECK(oled_display_get_point(&g_a.display, 0, 0) == 1u);
    CHECK(oled_display_get_point(&g_a.display, 4, 4) == 1u);
    CHECK(oled_display_get_point(&g_a.display, 5, 5) == 0u);
    oled_display_invert(&g_a.display);
    CHECK(g_a.fb[0] == 0xE0u);
    oled_display_clear_area(&g_a.display, 0, 0, 5, 5);
    CHECK(oled_display_get_point(&g_a.display, 4, 4) == 0u);
    CHECK(oled_display_get_point(&g_a.display, 5, 5) == 1u);
}

static void test_primitives_lines_rects(void)
{
    printf("[primitives_lines_rects]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;

    oled_display_clear(d);
    oled_display_draw_line(d, 0, 0, 10, 0);
    CHECK(oled_display_get_point(d, 0, 0) == 1u);
    CHECK(oled_display_get_point(d, 5, 0) == 1u);
    CHECK(oled_display_get_point(d, 10, 0) == 1u);
    CHECK(oled_display_get_point(d, 11, 0) == 0u);
    CHECK(oled_display_get_point(d, 5, 1) == 0u);
    oled_display_draw_line(d, 20, 0, 20, 5);
    CHECK(oled_display_get_point(d, 20, 0) == 1u);
    CHECK(oled_display_get_point(d, 20, 5) == 1u);
    CHECK(oled_display_get_point(d, 21, 3) == 0u);
    oled_display_draw_line(d, 0, 10, 10, 20);
    CHECK(oled_display_get_point(d, 0, 10) == 1u);
    CHECK(oled_display_get_point(d, 10, 20) == 1u);
    CHECK(oled_display_get_point(d, 5, 15) == 1u);
    oled_display_draw_line(d, 10, 20, 0, 10); /* reversed */
    CHECK(oled_display_get_point(d, 5, 15) == 1u);

    oled_display_clear(d);
    oled_display_draw_rectangle(d, 30, 10, 10, 20, OLED_UNFILLED);
    CHECK(oled_display_get_point(d, 30, 10) == 1u);
    CHECK(oled_display_get_point(d, 39, 10) == 1u);
    CHECK(oled_display_get_point(d, 30, 29) == 1u);
    CHECK(oled_display_get_point(d, 39, 29) == 1u);
    CHECK(oled_display_get_point(d, 35, 10) == 1u);
    CHECK(oled_display_get_point(d, 35, 20) == 0u);

    oled_display_clear(d);
    oled_display_draw_rectangle(d, 50, 10, 5, 5, OLED_FILLED);
    int filled_count = 0;
    int filled_errors = 0;
    for (int yy = 0; yy < 64; yy++) {
        for (int xx = 0; xx < 128; xx++) {
            int inside = (xx >= 50 && xx < 55 && yy >= 10 && yy < 15);
            int actual = (oled_display_get_point(d, (int16_t)xx, (int16_t)yy) != 0);
            if (actual != inside) filled_errors++;
            if (inside) filled_count++;
        }
    }
    CHECK(filled_errors == 0);
    CHECK(filled_count == 25);

    /* zero width/height must not draw (original bug drew at x-1) */
    oled_display_clear(d);
    oled_display_draw_rectangle(d, 10, 10, 0, 5, OLED_UNFILLED);
    oled_display_draw_rectangle(d, 10, 10, 5, 0, OLED_FILLED);
    int any = 0;
    for (size_t i = 0; i < 1024u; i++) {
        if (g_a.fb[i] != 0u) any = 1;
    }
    CHECK(any == 0);

    oled_display_clear(d);
    oled_display_draw_triangle(d, 0, 0, 10, 0, 0, 10, OLED_FILLED);
    CHECK(oled_display_get_point(d, 0, 0) == 1u);
    CHECK(oled_display_get_point(d, 5, 0) == 1u);
    CHECK(oled_display_get_point(d, 2, 2) == 1u);
    CHECK(oled_display_get_point(d, 9, 9) == 0u);
    oled_display_clear(d);
    oled_display_draw_triangle(d, 20, 20, 30, 20, 25, 30, OLED_UNFILLED);
    CHECK(oled_display_get_point(d, 20, 20) == 1u);
    CHECK(oled_display_get_point(d, 30, 20) == 1u);
    CHECK(oled_display_get_point(d, 25, 25) == 0u);
}

static void test_primitives_curves(void)
{
    printf("[primitives_curves]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;

    oled_display_clear(d);
    oled_display_draw_circle(d, 100, 20, 5, OLED_UNFILLED);
    CHECK(oled_display_get_point(d, 105, 20) == 1u);
    CHECK(oled_display_get_point(d, 100, 25) == 1u);
    CHECK(oled_display_get_point(d, 100, 20) == 0u);
    oled_display_clear(d);
    oled_display_draw_circle(d, 100, 20, 5, OLED_FILLED);
    CHECK(oled_display_get_point(d, 100, 20) == 1u);
    CHECK(oled_display_get_point(d, 104, 20) == 1u);
    CHECK(oled_display_get_point(d, 106, 20) == 0u);

    oled_display_clear(d);
    oled_display_draw_ellipse(d, 100, 50, 8, 4, OLED_UNFILLED);
    CHECK(oled_display_get_point(d, 108, 50) == 1u);
    CHECK(oled_display_get_point(d, 100, 54) == 1u);
    CHECK(oled_display_get_point(d, 100, 50) == 0u);
    oled_display_clear(d);
    oled_display_draw_ellipse(d, 100, 50, 8, 4, OLED_FILLED);
    CHECK(oled_display_get_point(d, 100, 50) == 1u);
    CHECK(oled_display_get_point(d, 108, 50) == 1u);
    CHECK(oled_display_get_point(d, 109, 50) == 0u);

    /* Arc: right half (-90..90 degrees) */
    oled_display_clear(d);
    oled_display_draw_arc(d, 64, 40, 10, -90, 90, OLED_UNFILLED);
    CHECK(oled_display_get_point(d, 74, 40) == 1u);
    CHECK(oled_display_get_point(d, 54, 40) == 0u);
    oled_display_clear(d);
    oled_display_draw_arc(d, 64, 40, 10, -90, 90, OLED_FILLED);
    CHECK(oled_display_get_point(d, 64, 40) == 1u);
    CHECK(oled_display_get_point(d, 70, 40) == 1u);
    CHECK(oled_display_get_point(d, 60, 40) == 0u);

    /* Degenerate and huge offscreen shapes must not crash or hang. */
    oled_display_clear(d);
    oled_display_draw_circle(d, 500, 500, 0, OLED_FILLED);
    oled_display_draw_circle(d, 1000, 1000, 65535, OLED_FILLED);
    oled_display_draw_ellipse(d, 100, 30, 0, 5, OLED_FILLED);
    oled_display_draw_ellipse(d, 100, 30, 5, 0, OLED_FILLED);
    oled_display_draw_arc(d, 64, 32, 0, 0, 90, OLED_FILLED);
    oled_display_draw_line(d, -32768, -32768, 32767, 32767);
    CHECK(oled_display_get_point(d, 0, 0) == 1u);
}

static void test_image(void)
{
    printf("[image]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;

    oled_display_clear(d);
    oled_display_draw_image(d, 0, 0, 16, 16, oled_image_diode);
    check_bitmap(d, 0, 0, 16, 16, oled_image_diode, "Diode");
    CHECK(oled_display_get_point(d, 16, 0) == 0u);
    CHECK(oled_display_get_point(d, 0, 16) == 0u);

    /* Image with height not a multiple of 8: bits above height must be masked. */
    static const uint8_t tall_bits[2] = {0xFF, 0xFF};
    oled_display_clear(d);
    oled_display_draw_image(d, 0, 0, 2, 4, tall_bits);
    CHECK(oled_display_get_point(d, 0, 0) == 1u);
    CHECK(oled_display_get_point(d, 1, 3) == 1u);
    CHECK(oled_display_get_point(d, 0, 4) == 0u);
    CHECK(oled_display_get_point(d, 1, 7) == 0u);

    /* Image overwrites the area it covers (no ghost pixels). */
    oled_display_draw_point(d, 10, 10);
    static const uint8_t blank[2] = {0x00, 0x00};
    oled_display_draw_image(d, 10, 10, 2, 4, blank);
    CHECK(oled_display_get_point(d, 10, 10) == 0u);
}

static void test_utf8_text(void)
{
    printf("[utf8_text]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;

    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "Hello,世界。", OLED_FONT_8X16);
    const char *ascii = "Hello,";
    for (int i = 0; ascii[i] != '\0'; i++) {
        check_ascii(d, i * 8, 0, ascii[i], OLED_FONT_8X16);
    }
    check_bitmap(d, 48, 0, 16, 16, test_find_cn("\xE4\xB8\x96")->Data, "shi");
    check_bitmap(d, 64, 0, 16, 16, test_find_cn("\xE7\x95\x8C")->Data, "jie");
    check_bitmap(d, 80, 0, 16, 16, test_find_cn("\xE3\x80\x82")->Data, "period");
    CHECK(oled_display_get_point(d, 96, 0) == 0u);
    CHECK(oled_display_get_point(d, 0, 16) == 0u);

    /* 6x8 mode: Chinese falls back to '?' */
    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "\xE4\xB8\x96\xE7\x95\x8C", OLED_FONT_6X8);
    check_ascii(d, 0, 0, '?', OLED_FONT_6X8);
    check_ascii(d, 6, 0, '?', OLED_FONT_6X8);

    /* Unknown Chinese character -> fallback box/diode glyph */
    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "\xE9\xBE\x98", OLED_FONT_8X16);
    check_bitmap(d, 0, 0, 16, 16, test_find_cn("unknown")->Data, "fallback");

    /* Control character skipped; truncated UTF-8 must not crash */
    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "A\x01\xE4\xB8", OLED_FONT_6X8);
    check_ascii(d, 0, 0, 'A', OLED_FONT_6X8);
    check_ascii(d, 6, 0, ' ', OLED_FONT_6X8);
    check_ascii(d, 12, 0, ' ', OLED_FONT_6X8);

    /* Invalid font size -> nothing drawn */
    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "A", 7);
    int any = 0;
    for (size_t i = 0; i < 1024u; i++) {
        if (g_a.fb[i] != 0u) any = 1;
    }
    CHECK(any == 0);
}

static void test_numbers_and_printf(void)
{
    printf("[numbers_and_printf]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;

    oled_display_clear(d);
    oled_display_draw_uint(d, 0, 0, 12345u, 5, OLED_FONT_6X8);
    const char *dec = "12345";
    for (int i = 0; dec[i] != '\0'; i++) {
        check_ascii(d, i * 6, 0, dec[i], OLED_FONT_6X8);
    }

    oled_display_clear(d);
    oled_display_draw_int(d, 0, 0, -66, 2, OLED_FONT_6X8);
    check_ascii(d, 0, 0, '-', OLED_FONT_6X8);
    check_ascii(d, 6, 0, '6', OLED_FONT_6X8);
    check_ascii(d, 12, 0, '6', OLED_FONT_6X8);

    oled_display_clear(d);
    oled_display_draw_hex(d, 0, 0, 0xA5A5u, 4, OLED_FONT_6X8);
    const char *hex = "A5A5";
    for (int i = 0; hex[i] != '\0'; i++) {
        check_ascii(d, i * 6, 0, hex[i], OLED_FONT_6X8);
    }

    oled_display_clear(d);
    oled_display_draw_bin(d, 0, 0, 0xA5u, 8, OLED_FONT_6X8);
    const char *bin = "10100101";
    for (int i = 0; bin[i] != '\0'; i++) {
        check_ascii(d, i * 6, 0, bin[i], OLED_FONT_6X8);
    }

    oled_display_clear(d);
    oled_display_draw_float(d, 0, 0, 123.45, 3, 2, OLED_FONT_6X8);
    const char *flt = "+123.45";
    for (int i = 0; flt[i] != '\0'; i++) {
        check_ascii(d, i * 6, 0, flt[i], OLED_FONT_6X8);
    }

    oled_display_clear(d);
    oled_display_printf(d, 0, 0, OLED_FONT_6X8, "[%02d]", 6);
    const char *pr = "[06]";
    for (int i = 0; pr[i] != '\0'; i++) {
        check_ascii(d, i * 6, 0, pr[i], OLED_FONT_6X8);
    }

    /* Extreme signed value must not overflow */
    oled_display_clear(d);
    oled_display_draw_int(d, 0, 0, INT32_MIN, 10, OLED_FONT_6X8);
    check_ascii(d, 0, 0, '-', OLED_FONT_6X8);
    const char *min_digits = "2147483648";
    for (int i = 0; min_digits[i] != '\0'; i++) {
        check_ascii(d, (i + 1) * 6, 0, min_digits[i], OLED_FONT_6X8);
    }
}

static void test_flush_transactions(void)
{
    printf("[flush_transactions]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    oled_display_t *d = &g_a.display;
    for (size_t i = 0; i < 1024u; i++) {
        g_a.fb[i] = (uint8_t)(i * 7u + 3u);
    }

    /* Full refresh: 1 command transaction + 1 contiguous data transaction (2 total). */
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush(d) == OLED_OK);
    CHECK(g_a.sim.frame_count == 2);
    CHECK(g_a.sim.cmd_tx_count == 1 && g_a.sim.data_tx_count == 1);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);
    static const uint8_t win[6] = {0x21, 0x00, 0x7F, 0x22, 0x00, 0x07};
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, win, sizeof(win)));
    CHECK(g_a.sim.frames[1][0] == 0x40u);
    CHECK(g_a.sim.frame_len[1] == 1u + 1024u);
    CHECK(memcmp(&g_a.sim.frames[1][1], g_a.fb, 1024u) == 0);

    /* Local refresh (10,16,20x17): pages 2..4, 1 cmd + 3 data transactions. */
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush_area(d, 10, 16, 20, 17) == OLED_OK);
    CHECK(g_a.sim.frame_count == 4);
    CHECK(g_a.sim.cmd_tx_count == 1 && g_a.sim.data_tx_count == 3);
    static const uint8_t win_area[6] = {0x21, 10, 29, 0x22, 2, 4};
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, win_area, sizeof(win_area)));
    for (int page = 2; page <= 4; page++) {
        int frame = page - 1; /* frames 1,2,3 */
        CHECK(g_a.sim.frames[frame][0] == 0x40u);
        CHECK(g_a.sim.frame_len[frame] == 1u + 20u);
        CHECK(memcmp(&g_a.sim.frames[frame][1], &g_a.fb[(size_t)page * 128u + 10u], 20u) == 0);
    }

    /* Clipped local refresh: (-5,0,10x8) -> columns 0..4, page 0. */
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush_area(d, -5, 0, 10, 8) == OLED_OK);
    CHECK(g_a.sim.frame_count == 2);
    static const uint8_t win_clip[6] = {0x21, 0, 4, 0x22, 0, 0};
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, win_clip, sizeof(win_clip)));
    CHECK(g_a.sim.frame_len[1] == 1u + 5u);
    CHECK(memcmp(&g_a.sim.frames[1][1], &g_a.fb[0], 5u) == 0);

    /* Completely offscreen area: no transactions and no lock. */
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush_area(d, -100, -100, 10, 10) == OLED_OK);
    CHECK(g_a.sim.frame_count == 0 && g_a.sim.lock_calls == 0);
    CHECK(oled_display_flush_area(d, 200, 0, 10, 10) == OLED_OK);
    CHECK(g_a.sim.frame_count == 0);
    CHECK(oled_display_flush_area(d, 0, 0, 0, 10) == OLED_OK);
    CHECK(g_a.sim.frame_count == 0);

    /* Rotation 90: full flush stays 2 transactions; area touches 8 pages. */
    CHECK(oled_display_set_rotation(d, OLED_ROTATION_90) == OLED_OK);
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush(d) == OLED_OK);
    CHECK(g_a.sim.frame_count == 2);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, win, sizeof(win)));
    sim_reset(&g_a.sim);
    CHECK(oled_display_flush_area(d, 0, 0, 64, 128) == OLED_OK);
    CHECK(g_a.sim.frame_count == 9);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, win, sizeof(win)));
    CHECK(g_a.sim.data_tx_count == 8);
    CHECK(oled_display_set_rotation(d, OLED_ROTATION_0) == OLED_OK);

    oled_display_t uninit;
    memset(&uninit, 0, sizeof(uninit));
    CHECK(oled_display_flush(&uninit) == OLED_ERR_INVALID_STATE);
    CHECK(oled_display_flush_area(&uninit, 0, 0, 10, 10) == OLED_ERR_INVALID_STATE);
}

static void test_panel_controls_errors(void)
{
    printf("[panel_controls_errors]\n");
    CHECK(ctx_init_with(&g_a, 128, 64, OLED_ROTATION_0, 250u, 0x3Cu, 0u) == OLED_OK);
    CHECK(g_a.sim.last_timeout_ms == 250u);
    oled_display_t *d = &g_a.display;

    static const uint8_t contrast_cmd[2] = {0x81, 0x7F};
    sim_reset(&g_a.sim);
    CHECK(oled_display_set_contrast(d, 0x7Fu) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, contrast_cmd, sizeof(contrast_cmd)));
    CHECK(g_a.sim.last_timeout_ms == 250u);

    static const uint8_t off = 0xAE, on = 0xAF, inv = 0xA7, norm = 0xA6;
    sim_reset(&g_a.sim);
    CHECK(oled_display_set_display_on(d, false) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, &off, 1u));
    sim_reset(&g_a.sim);
    CHECK(oled_display_set_display_on(d, true) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, &on, 1u));
    sim_reset(&g_a.sim);
    CHECK(oled_display_set_inverted(d, true) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, &inv, 1u));
    sim_reset(&g_a.sim);
    CHECK(oled_display_set_inverted(d, false) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, &norm, 1u));

    /* Error/timeout propagation and lock balance. */
    sim_reset(&g_a.sim);
    g_a.sim.data_error = OLED_ERR_NACK;
    CHECK(oled_display_flush(d) == OLED_ERR_NACK);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);

    sim_reset(&g_a.sim);
    g_a.sim.cmd_error = OLED_ERR_TIMEOUT;
    CHECK(oled_display_flush(d) == OLED_ERR_TIMEOUT);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);

    sim_reset(&g_a.sim);
    g_a.sim.lock_error = OLED_ERR_LOCK;
    CHECK(oled_display_flush(d) == OLED_ERR_LOCK);
    CHECK(g_a.sim.lock_acquired == 0 && g_a.sim.unlock_calls == 0);

    sim_reset(&g_a.sim);
    g_a.sim.data_error = OLED_ERR_IO;
    CHECK(oled_display_flush_area(d, 0, 0, 16, 16) == OLED_ERR_IO);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);

    /* Init error propagation. */
    sim_reset(&g_a.sim);
    g_a.sim.cmd_error = OLED_ERR_NACK;
    oled_panel_t panel;
    oled_display_t disp;
    uint8_t fb[1024];
    oled_transport_t tr = {
        .ops = &sim_transport_ops,
        .ctx = &g_a.sim,
        .timeout_ms = 500u,
    };
    oled_panel_config_t pc = {0};
    pc.address = 0x3Cu;
    pc.width = 128u;
    pc.height = 64u;
    pc.contrast = 0xCFu;
    pc.timeout_ms = 500u;
    CHECK(oled_panel_configure(&panel, tr, &pc, &oled_ssd1306_ops) == OLED_OK);
    CHECK(oled_display_init(&disp, &panel, fb, sizeof(fb), OLED_ROTATION_0) == OLED_ERR_NACK);
    CHECK(!disp.initialized);
    CHECK(g_a.sim.lock_acquired == 1 && g_a.sim.unlock_calls == 1);

    /* Deinit sends display off and propagates errors. */
    sim_reset(&g_a.sim);
    CHECK(oled_display_deinit(d) == OLED_OK);
    CHECK(sim_frame_equals(&g_a.sim, 0, 0x00u, &off, 1u));
    CHECK(!d->initialized);
    CHECK(oled_display_flush(d) == OLED_ERR_INVALID_STATE);
}

static void test_multiple_instances(void)
{
    printf("[multiple_instances]\n");
    CHECK(ctx_init(&g_a, 128, 64) == OLED_OK);
    CHECK(ctx_init(&g_b, 128, 32) == OLED_OK);
    CHECK(g_b.display.pages == 4u && g_b.display.width == 128u && g_b.display.height == 32u);

    sim_reset(&g_a.sim);
    sim_reset(&g_b.sim);
    oled_display_clear(&g_a.display);
    oled_display_clear(&g_b.display);
    oled_display_draw_point(&g_a.display, 1, 1);
    oled_display_draw_point(&g_b.display, 2, 2);
    CHECK(oled_display_get_point(&g_a.display, 1, 1) == 1u);
    CHECK(oled_display_get_point(&g_b.display, 1, 1) == 0u);
    CHECK(oled_display_get_point(&g_b.display, 2, 2) == 1u);
    CHECK(oled_display_get_point(&g_a.display, 2, 2) == 0u);
    CHECK(oled_display_get_framebuffer(&g_a.display) != oled_display_get_framebuffer(&g_b.display));

    /* 128x32 flush: 4 pages -> 2 transactions, 512 data bytes. */
    CHECK(oled_display_flush(&g_b.display) == OLED_OK);
    CHECK(g_b.sim.frame_count == 2);
    static const uint8_t win32[6] = {0x21, 0x00, 0x7F, 0x22, 0x00, 0x03};
    CHECK(sim_frame_equals(&g_b.sim, 0, 0x00u, win32, sizeof(win32)));
    CHECK(g_b.sim.frames[1][0] == 0x40u);
    CHECK(g_b.sim.frame_len[1] == 1u + 512u);
    CHECK(g_a.sim.frame_count == 0);
}

static void test_validation(void)
{
    printf("[validation]\n");
    sim_reset(&g_a.sim);
    oled_transport_t tr = {
        .ops = &sim_transport_ops,
        .ctx = &g_a.sim,
        .timeout_ms = 1000u,
    };
    oled_panel_config_t pc = {0};
    pc.address = 0x78u; /* 8-bit write address must be rejected */
    pc.width = 128u;
    pc.height = 64u;
    pc.contrast = 0xCFu;
    pc.timeout_ms = 1000u;
    CHECK(oled_panel_configure(&g_a.panel, tr, &pc, &oled_ssd1306_ops) == OLED_ERR_INVALID_ARG);

    pc.address = 0x3Cu;
    pc.height = 60u; /* not a multiple of 8 */
    CHECK(oled_panel_configure(&g_a.panel, tr, &pc, &oled_ssd1306_ops) == OLED_ERR_INVALID_ARG);
    pc.height = 64u;
    CHECK(oled_panel_configure(&g_a.panel, tr, &pc, &oled_ssd1306_ops) == OLED_OK);
    CHECK(oled_display_init(&g_a.display, &g_a.panel, g_a.fb, 1023u, OLED_ROTATION_0) == OLED_ERR_BUFFER_TOO_SMALL);
    CHECK(oled_display_init(&g_a.display, &g_a.panel, g_a.fb, 1024u, (oled_rotation_t)45) == OLED_ERR_INVALID_ARG);
    CHECK(oled_display_init(&g_a.display, &g_a.panel, NULL, 1024u, OLED_ROTATION_0) == OLED_ERR_INVALID_ARG);

    /* Offset 2 (SH1106 style) passes generic config but SSD1306 init rejects it. */
    pc.col_offset = 2u;
    CHECK(oled_panel_configure(&g_a.panel, tr, &pc, &oled_ssd1306_ops) == OLED_OK);
    CHECK(oled_display_init(&g_a.display, &g_a.panel, g_a.fb, 1024u, OLED_ROTATION_0) == OLED_ERR_UNSUPPORTED);

    /* 128x32 auto COM pins = 0x02 */
    CHECK(ctx_init_with(&g_a, 128, 32, OLED_ROTATION_0, 1000u, 0x3Cu, 0u) == OLED_OK);
    size_t len0 = 0;
    const uint8_t *p0 = frame_payload(&g_a.sim, 0, &len0);
    int found_com = 0;
    for (size_t i = 0; p0 != NULL && i + 1 < len0; i++) {
        if (p0[i] == 0xDAu && p0[i + 1] == 0x02u) found_com = 1;
    }
    CHECK(found_com);

    CHECK(oled_display_framebuffer_size(128, 64) == 1024u);
    CHECK(oled_display_framebuffer_size(128, 32) == 512u);
    CHECK(oled_display_framebuffer_size(72, 40) == 360u);
    CHECK(oled_display_framebuffer_size(0, 64) == 0u);
    CHECK(oled_display_framebuffer_size(128, 60) == 0u);
}

int main(void)
{
    printf("=== oled core host tests ===\n");
    test_font_table();
    test_init_frames();
    test_pixels_clipping_rotation();
    test_primitives_lines_rects();
    test_primitives_curves();
    test_image();
    test_utf8_text();
    test_numbers_and_printf();
    test_flush_transactions();
    test_panel_controls_errors();
    test_multiple_instances();
    test_validation();
    printf("=== %d checks, %d failure(s) ===\n", g_checks, g_failures);
    return (g_failures == 0) ? 0 : 1;
}
