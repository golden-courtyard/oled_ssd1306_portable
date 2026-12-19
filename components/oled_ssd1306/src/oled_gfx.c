/**
 * @file oled_gfx.c
 * @brief Drawing primitives (point, line, rectangle, triangle, circle,
 *        ellipse, arc, image).  Pure C, works in logical coordinates.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "oled_display.h"
#include "oled_internal.h"

static void oled_draw_hline(oled_display_t *display, int32_t x0, int32_t x1, int32_t y)
{
    int32_t lw = (int32_t)oled_display_width(display);
    if (y < 0 || y >= (int32_t)oled_display_height(display)) {
        return;
    }
    if (x0 > x1) {
        int32_t t = x0;
        x0 = x1;
        x1 = t;
    }
    if (x1 < 0 || x0 >= lw) {
        return;
    }
    if (x0 < 0) x0 = 0;
    if (x1 >= lw) x1 = lw - 1;
    for (int32_t x = x0; x <= x1; x++) {
        oled_fb_set_pixel(display, x, y, true);
    }
}

static void oled_draw_vline(oled_display_t *display, int32_t x, int32_t y0, int32_t y1)
{
    int32_t lh = (int32_t)oled_display_height(display);
    if (x < 0 || x >= (int32_t)oled_display_width(display)) {
        return;
    }
    if (y0 > y1) {
        int32_t t = y0;
        y0 = y1;
        y1 = t;
    }
    if (y1 < 0 || y0 >= lh) {
        return;
    }
    if (y0 < 0) y0 = 0;
    if (y1 >= lh) y1 = lh - 1;
    for (int32_t y = y0; y <= y1; y++) {
        oled_fb_set_pixel(display, x, y, true);
    }
}

static void oled_draw_line_point(oled_display_t *display, int32_t x, int32_t y, bool yflag, bool xyflag)
{
    int32_t px, py;
    if (yflag && xyflag) {
        px = y;
        py = -x;
    } else if (yflag) {
        px = x;
        py = -y;
    } else if (xyflag) {
        px = y;
        py = x;
    } else {
        px = x;
        py = y;
    }
    oled_fb_set_pixel(display, px, py, true);
}

void oled_display_draw_line(oled_display_t *display, int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    if (!oled_display_ready(display)) {
        return;
    }
    int32_t xa = x0, ya = y0, xb = x1, yb = y1;
    if (ya == yb) {
        oled_draw_hline(display, xa, xb, ya);
        return;
    }
    if (xa == xb) {
        oled_draw_vline(display, xa, ya, yb);
        return;
    }

    if (xa > xb) {
        int32_t t = xa; xa = xb; xb = t;
        t = ya; ya = yb; yb = t;
    }
    bool yflag = false;
    bool xyflag = false;
    if (ya > yb) {
        ya = -ya;
        yb = -yb;
        yflag = true;
    }
    if (yb - ya > xb - xa) {
        int32_t t = xa; xa = ya; ya = t;
        t = xb; xb = yb; yb = t;
        xyflag = true;
    }

    int32_t dx = xb - xa;
    int32_t dy = yb - ya;
    int32_t incr_e = 2 * dy;
    int32_t incr_ne = 2 * (dy - dx);
    int32_t d = 2 * dy - dx;
    int32_t x = xa;
    int32_t y = ya;

    oled_draw_line_point(display, x, y, yflag, xyflag);
    while (x < xb) {
        x++;
        if (d < 0) {
            d += incr_e;
        } else {
            y++;
            d += incr_ne;
        }
        oled_draw_line_point(display, x, y, yflag, xyflag);
    }
}

void oled_display_draw_rectangle(oled_display_t *display, int16_t x, int16_t y, uint16_t width, uint16_t height, uint8_t is_filled)
{
    if (!oled_display_ready(display) || width == 0u || height == 0u) {
        return;
    }
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    int32_t x0 = x;
    int32_t y0 = y;
    int32_t x1 = (int32_t)x + (int32_t)width - 1;
    int32_t y1 = (int32_t)y + (int32_t)height - 1;

    if (x1 < 0 || y1 < 0 || x0 >= lw || y0 >= lh) {
        return;
    }
    int32_t cx0 = (x0 < 0) ? 0 : x0;
    int32_t cy0 = (y0 < 0) ? 0 : y0;
    int32_t cx1 = (x1 >= lw) ? (lw - 1) : x1;
    int32_t cy1 = (y1 >= lh) ? (lh - 1) : y1;

    if (is_filled) {
        for (int32_t ly = cy0; ly <= cy1; ly++) {
            oled_draw_hline(display, cx0, cx1, ly);
        }
        return;
    }
    if (y0 >= 0 && y0 < lh) oled_draw_hline(display, cx0, cx1, y0);
    if (y1 != y0 && y1 >= 0 && y1 < lh) oled_draw_hline(display, cx0, cx1, y1);
    if (x0 >= 0 && x0 < lw) oled_draw_vline(display, x0, cy0, cy1);
    if (x1 != x0 && x1 >= 0 && x1 < lw) oled_draw_vline(display, x1, cy0, cy1);
}

static bool oled_point_in_polygon(int nvert, const int32_t *vx, const int32_t *vy, int32_t tx, int32_t ty)
{
    bool inside = false;
    for (int i = 0, j = nvert - 1; i < nvert; j = i++) {
        if (((vy[i] > ty) != (vy[j] > ty)) &&
            ((double)tx < (double)(vx[j] - vx[i]) * (double)(ty - vy[i]) /
                              (double)(vy[j] - vy[i]) + (double)vx[i])) {
            inside = !inside;
        }
    }
    return inside;
}

void oled_display_draw_triangle(oled_display_t *display,
                                int16_t x0, int16_t y0,
                                int16_t x1, int16_t y1,
                                int16_t x2, int16_t y2,
                                uint8_t is_filled)
{
    if (!oled_display_ready(display)) {
        return;
    }
    if (!is_filled) {
        oled_display_draw_line(display, x0, y0, x1, y1);
        oled_display_draw_line(display, x0, y0, x2, y2);
        oled_display_draw_line(display, x1, y1, x2, y2);
        return;
    }

    int32_t vx[3] = {x0, x1, x2};
    int32_t vy[3] = {y0, y1, y2};
    int32_t minx = vx[0], maxx = vx[0], miny = vy[0], maxy = vy[0];
    for (int i = 1; i < 3; i++) {
        if (vx[i] < minx) minx = vx[i];
        if (vx[i] > maxx) maxx = vx[i];
        if (vy[i] < miny) miny = vy[i];
        if (vy[i] > maxy) maxy = vy[i];
    }
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= lw) maxx = lw - 1;
    if (maxy >= lh) maxy = lh - 1;
    for (int32_t iy = miny; iy <= maxy; iy++) {
        for (int32_t ix = minx; ix <= maxx; ix++) {
            if (oled_point_in_polygon(3, vx, vy, ix, iy)) {
                oled_fb_set_pixel(display, ix, iy, true);
            }
        }
    }
}

static bool oled_is_in_angle(int32_t x, int32_t y, int16_t start_angle, int16_t end_angle)
{
    double point_angle = atan2((double)y, (double)x) * 57.2957795130823208768;
    if (start_angle < end_angle) {
        return point_angle >= (double)start_angle && point_angle <= (double)end_angle;
    }
    return point_angle >= (double)start_angle || point_angle <= (double)end_angle;
}

static void oled_draw_circle_8(oled_display_t *display, int32_t cx, int32_t cy, int32_t x, int32_t y)
{
    oled_fb_set_pixel(display, cx + x, cy + y, true);
    oled_fb_set_pixel(display, cx - x, cy - y, true);
    oled_fb_set_pixel(display, cx + y, cy + x, true);
    oled_fb_set_pixel(display, cx - y, cy - x, true);
    oled_fb_set_pixel(display, cx + x, cy - y, true);
    oled_fb_set_pixel(display, cx + y, cy - x, true);
    oled_fb_set_pixel(display, cx - x, cy + y, true);
    oled_fb_set_pixel(display, cx - y, cy + x, true);
}

void oled_display_draw_circle(oled_display_t *display, int16_t x, int16_t y, uint16_t radius, uint8_t is_filled)
{
    if (!oled_display_ready(display)) {
        return;
    }
    int32_t cx = x, cy = y;
    int32_t r = radius;
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (cx + r < 0 || cx - r >= lw || cy + r < 0 || cy - r >= lh) {
        return;
    }
    if (r == 0) {
        oled_fb_set_pixel(display, cx, cy, true);
        return;
    }
    if (is_filled) {
        int32_t dy0 = -r;
        int32_t dy1 = r;
        if (cy + dy0 < 0) dy0 = -cy;
        if (cy + dy1 >= lh) dy1 = lh - 1 - cy;
        double rr = (double)r * (double)r;
        for (int32_t dy = dy0; dy <= dy1; dy++) {
            double rem = rr - (double)dy * (double)dy;
            int32_t dx = (int32_t)sqrt(rem > 0.0 ? rem : 0.0);
            oled_draw_hline(display, cx - dx, cx + dx, cy + dy);
        }
        return;
    }
    int32_t d = 1 - r;
    int32_t px = 0;
    int32_t py = r;
    oled_draw_circle_8(display, cx, cy, px, py);
    while (px < py) {
        px++;
        if (d < 0) {
            d += 2 * px + 1;
        } else {
            py--;
            d += 2 * (px - py) + 1;
        }
        oled_draw_circle_8(display, cx, cy, px, py);
    }
}

static void oled_draw_ellipse_4(oled_display_t *display, int32_t cx, int32_t cy, int32_t x, int32_t y)
{
    oled_fb_set_pixel(display, cx + x, cy + y, true);
    oled_fb_set_pixel(display, cx - x, cy - y, true);
    oled_fb_set_pixel(display, cx - x, cy + y, true);
    oled_fb_set_pixel(display, cx + x, cy - y, true);
}

void oled_display_draw_ellipse(oled_display_t *display, int16_t x, int16_t y, uint16_t a, uint16_t b, uint8_t is_filled)
{
    if (!oled_display_ready(display)) {
        return;
    }
    int32_t cx = x, cy = y;
    int32_t ra = a, rb = b;
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);

    if (ra == 0 && rb == 0) {
        oled_fb_set_pixel(display, cx, cy, true);
        return;
    }
    if (ra == 0) {
        oled_draw_vline(display, cx, cy - rb, cy + rb);
        return;
    }
    if (rb == 0) {
        oled_draw_hline(display, cx - ra, cx + ra, cy);
        return;
    }
    if (cx + ra < 0 || cx - ra >= lw || cy + rb < 0 || cy - rb >= lh) {
        return;
    }

    if (is_filled) {
        int32_t dy0 = -rb;
        int32_t dy1 = rb;
        if (cy + dy0 < 0) dy0 = -cy;
        if (cy + dy1 >= lh) dy1 = lh - 1 - cy;
        double bb = (double)rb * (double)rb;
        for (int32_t dy = dy0; dy <= dy1; dy++) {
            double rem = bb - (double)dy * (double)dy;
            double ratio = (rem > 0.0) ? sqrt(rem) / (double)rb : 0.0;
            int32_t dx = (int32_t)((double)ra * ratio);
            oled_draw_hline(display, cx - dx, cx + dx, cy + dy);
        }
        return;
    }

    double aa = (double)ra * (double)ra;
    double bb = (double)rb * (double)rb;
    int32_t px = 0;
    int32_t py = rb;
    double d1 = bb + aa * (-(double)rb + 0.5);
    oled_draw_ellipse_4(display, cx, cy, px, py);

    while (bb * (double)(px + 1) < aa * ((double)py - 0.5)) {
        if (d1 <= 0.0) {
            d1 += bb * (double)(2 * px + 3);
        } else {
            d1 += bb * (double)(2 * px + 3) + aa * (double)(-2 * py + 2);
            py--;
        }
        px++;
        oled_draw_ellipse_4(display, cx, cy, px, py);
    }

    double d2 = bb * ((double)px + 0.5) * ((double)px + 0.5) +
                aa * ((double)py - 1.0) * ((double)py - 1.0) - aa * bb;
    while (py > 0) {
        if (d2 <= 0.0) {
            d2 += bb * (double)(2 * px + 2) + aa * (double)(-2 * py + 3);
            px++;
        } else {
            d2 += aa * (double)(-2 * py + 3);
        }
        py--;
        oled_draw_ellipse_4(display, cx, cy, px, py);
    }
}

static void oled_draw_arc_point(oled_display_t *display, int32_t cx, int32_t cy,
                                int32_t x, int32_t y, int16_t start_angle, int16_t end_angle)
{
    if (oled_is_in_angle(x, y, start_angle, end_angle)) oled_fb_set_pixel(display, cx + x, cy + y, true);
    if (oled_is_in_angle(-x, -y, start_angle, end_angle)) oled_fb_set_pixel(display, cx - x, cy - y, true);
    if (oled_is_in_angle(y, x, start_angle, end_angle)) oled_fb_set_pixel(display, cx + y, cy + x, true);
    if (oled_is_in_angle(-y, -x, start_angle, end_angle)) oled_fb_set_pixel(display, cx - y, cy - x, true);
    if (oled_is_in_angle(x, -y, start_angle, end_angle)) oled_fb_set_pixel(display, cx + x, cy - y, true);
    if (oled_is_in_angle(y, -x, start_angle, end_angle)) oled_fb_set_pixel(display, cx + y, cy - x, true);
    if (oled_is_in_angle(-x, y, start_angle, end_angle)) oled_fb_set_pixel(display, cx - x, cy + y, true);
    if (oled_is_in_angle(-y, x, start_angle, end_angle)) oled_fb_set_pixel(display, cx - y, cy + x, true);
}

void oled_display_draw_arc(oled_display_t *display, int16_t x, int16_t y, uint16_t radius,
                           int16_t start_angle, int16_t end_angle, uint8_t is_filled)
{
    if (!oled_display_ready(display)) {
        return;
    }
    int32_t cx = x, cy = y;
    int32_t r = radius;
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    if (cx + r < 0 || cx - r >= lw || cy + r < 0 || cy - r >= lh) {
        return;
    }
    if (r == 0) {
        oled_fb_set_pixel(display, cx, cy, true);
        return;
    }
    if (is_filled) {
        int32_t dy0 = -r;
        int32_t dy1 = r;
        if (cy + dy0 < 0) dy0 = -cy;
        if (cy + dy1 >= lh) dy1 = lh - 1 - cy;
        double rr = (double)r * (double)r;
        for (int32_t dy = dy0; dy <= dy1; dy++) {
            double rem = rr - (double)dy * (double)dy;
            int32_t dx = (int32_t)sqrt(rem > 0.0 ? rem : 0.0);
            int32_t lx0 = cx - dx;
            int32_t lx1 = cx + dx;
            if (lx0 < 0) lx0 = 0;
            if (lx1 >= lw) lx1 = lw - 1;
            for (int32_t lx = lx0; lx <= lx1; lx++) {
                if (oled_is_in_angle(lx - cx, dy, start_angle, end_angle)) {
                    oled_fb_set_pixel(display, lx, cy + dy, true);
                }
            }
        }
        return;
    }

    int32_t d = 1 - r;
    int32_t px = 0;
    int32_t py = r;
    oled_draw_arc_point(display, cx, cy, px, py, start_angle, end_angle);
    while (px < py) {
        px++;
        if (d < 0) {
            d += 2 * px + 1;
        } else {
            py--;
            d += 2 * (px - py) + 1;
        }
        oled_draw_arc_point(display, cx, cy, px, py, start_angle, end_angle);
    }
}

void oled_display_draw_image(oled_display_t *display, int16_t x, int16_t y,
                             uint16_t width, uint16_t height, const uint8_t *image)
{
    if (!oled_display_ready(display) || image == NULL || width == 0u || height == 0u) {
        return;
    }
    int32_t lw = (int32_t)oled_display_width(display);
    int32_t lh = (int32_t)oled_display_height(display);
    int32_t img_x0 = x;
    int32_t img_y0 = y;
    int32_t img_x1 = img_x0 + (int32_t)width - 1;
    int32_t img_y1 = img_y0 + (int32_t)height - 1;
    if (img_x1 < 0 || img_y1 < 0 || img_x0 >= lw || img_y0 >= lh) {
        return;
    }
    int32_t vis_x0 = (img_x0 < 0) ? 0 : img_x0;
    int32_t vis_y0 = (img_y0 < 0) ? 0 : img_y0;
    int32_t vis_x1 = (img_x1 >= lw) ? (lw - 1) : img_x1;
    int32_t vis_y1 = (img_y1 >= lh) ? (lh - 1) : img_y1;

    oled_display_clear_area(display, x, y, width, height);
    int32_t pages = ((int32_t)height + 7) / 8;
    for (int32_t page = 0; page < pages; page++) {
        int32_t page_y = img_y0 + page * 8;
        if (page_y > vis_y1 || page_y + 7 < vis_y0) {
            continue;
        }
        for (int32_t col = 0; col < (int32_t)width; col++) {
            int32_t px = img_x0 + col;
            if (px < vis_x0 || px > vis_x1) {
                continue;
            }
            uint8_t byte = image[(size_t)page * width + (size_t)col];
            if (byte == 0u) {
                continue;
            }
            for (int32_t bit = 0; bit < 8; bit++) {
                if (page * 8 + bit >= (int32_t)height) {
                    break;
                }
                int32_t py = page_y + bit;
                if (py < vis_y0 || py > vis_y1) {
                    continue;
                }
                if ((byte & (uint8_t)(1u << bit)) != 0u) {
                    oled_fb_set_pixel(display, px, py, true);
                }
            }
        }
    }
}
