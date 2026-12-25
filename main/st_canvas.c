// Beyond Earth for the reTerminal Sticky - a small drawing surface for e-paper. MIT licence.
#include "st_canvas.h"
#include <stdlib.h>
#include <string.h>

static uint8_t *s_px;

void st_canvas_use(uint8_t *pixels) { s_px = pixels; }
uint8_t *st_canvas_pixels(void) { return s_px; }

static inline void dot(int x, int y, int grey)
{
    if ((unsigned)x < ST_W && (unsigned)y < ST_H) s_px[y * ST_W + x] = (uint8_t)grey;
}

void st_fill(int x, int y, int w, int h, int grey)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > ST_W) w = ST_W - x;
    if (y + h > ST_H) h = ST_H - y;
    for (int j = 0; j < h && w > 0; j++) memset(&s_px[(y + j) * ST_W + x], grey, (size_t)w);
}

// how far a row j of a rounded box starts inside its left edge
static int inset(int j, int h, int r)
{
    int d = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0, in = 0;
    if (!d) return 0;
    while (in < r && (r - in) * (r - in) + (d - 1) * (d - 1) > r * r) in++;
    return in;
}
void st_round(int x, int y, int w, int h, int radius, int grey)
{
    for (int j = 0; j < h; j++) {
        int in = inset(j, h, radius);
        st_fill(x + in, y + j, w - 2 * in, 1, grey);
    }
}
void st_box(int x, int y, int w, int h, int radius, int thick, int grey)
{
    int ir = radius > thick ? radius - thick : 0;
    for (int j = 0; j < h; j++) {
        int in = inset(j, h, radius);
        if (j < thick || j >= h - thick) { st_fill(x + in, y + j, w - 2 * in, 1, grey); continue; }
        int to = thick + inset(j - thick, h - 2 * thick, ir);
        st_fill(x + in, y + j, to - in, 1, grey);
        st_fill(x + w - to, y + j, to - in, 1, grey);
    }
}
void st_dashed_box(int x, int y, int w, int h)
{
    for (int i = 0; i < w; i++) if (i % 8 < 4) { dot(x + i, y, 0); dot(x + i, y + h - 1, 0); }
    for (int j = 0; j < h; j++) if (j % 8 < 4) { dot(x, y + j, 0); dot(x + w - 1, y + j, 0); }
}
void st_disc(int cx, int cy, int r, int grey)
{
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) dot(cx + i, cy + j, grey);
}
void st_line(int x0, int y0, int x1, int y1, int thick, int grey)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        if (thick < 2) dot(x0, y0, grey);
        else st_fill(x0 - thick / 2, y0 - thick / 2, thick, thick, grey);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
void st_triangle(int x0, int y0, int x1, int y1, int x2, int y2, int grey)
{
#define MIN3(a, b, c) ((a) < (b) ? (a) < (c) ? (a) : (c) : (b) < (c) ? (b) : (c))
#define MAX3(a, b, c) ((a) > (b) ? (a) > (c) ? (a) : (c) : (b) > (c) ? (b) : (c))
    for (int y = MIN3(y0, y1, y2); y <= MAX3(y0, y1, y2); y++)
        for (int x = MIN3(x0, x1, x2); x <= MAX3(x0, x1, x2); x++) {
            int a = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0), b = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
            int c = (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2);
            if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) dot(x, y, grey);
        }
}

/* ---------------- text ---------------- */
static const st_glyph_t *glyph(const st_font_t *f, char c)
{
    return &f->glyph[c >= 32 && c < 127 ? c - 32 : '?' - 32];
}
static int width_n(const st_font_t *f, const char *s, int n)
{
    int w = 0;
    for (int i = 0; i < n && s[i]; i++) w += glyph(f, s[i])->advance;
    return w;
}
int st_text_width(const st_font_t *f, const char *s) { return width_n(f, s, (int)strlen(s)); }

#ifdef ST_TEST
void (*st_text_hook)(int x, int y, int w, int h, const char *s, int n, bool cut);
#define SEEN(cut) do { if (st_text_hook) st_text_hook(x, y, width_n(f, s, n), f->height, s, n, cut); } while (0)
#else
#define SEEN(cut)
#endif

static int text_n(int x, int y, const st_font_t *f, const char *s, int n, int grey)
{
    SEEN(false);
    for (int i = 0; i < n && s[i]; i++) {
        const st_glyph_t *g = glyph(f, s[i]);
        const uint8_t *b = f->bits + g->at;
        int stride = (g->w + 7) / 8;
        for (int j = 0; j < g->h; j++, b += stride)
            for (int k = 0; k < g->w; k += 8)
                for (unsigned bits = b[k >> 3], q = 0; bits; bits = bits << 1 & 255, q++) if (bits & 0x80) dot(x + g->x + k + (int)q, y + g->y + j, grey);
        x += g->advance;
    }
    return x;
}
int st_text(int x, int y, const st_font_t *f, const char *s, int grey) { return text_n(x, y, f, s, (int)strlen(s), grey); }
int st_text_fit(int x, int y, int w, const st_font_t *f, const char *s, int grey)
{
    int n = (int)strlen(s);
    if (width_n(f, s, n) <= w) return text_n(x, y, f, s, n, grey);
    SEEN(true);
    int dots = st_text_width(f, "..");
    while (n > 0 && width_n(f, s, n) + dots > w) n--;
    while (n > 0 && s[n - 1] == ' ') n--;
    return st_text(text_n(x, y, f, s, n, grey), y, f, "..", grey);
}
void st_text_halo(int x, int y, const st_font_t *f, const char *s)
{
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++) if (abs(i) + abs(j) < 4) st_text(x + i, y + j, f, s, ST_WHITE);
    st_text(x, y, f, s, ST_BLACK);
}
int st_text_wrap(int x, int y, int w, int line_h, int max_lines, const st_font_t *f, const char *s, int grey, bool draw)
{
    int lines = 0;
    while (*s) {
        int n = 0, fit = 0;
        while (s[n] && s[n] != '\n') {                           // whole words that fit
            int e = n;
            while (s[e] == ' ') e++;
            while (s[e] && s[e] != ' ' && s[e] != '\n') e++;
            if (width_n(f, s, e) > w) break;
            n = fit = e;
        }
        if (!fit && s[0] != '\n') { while (s[fit] && s[fit] != '\n' && width_n(f, s, fit + 1) <= w) fit++; if (!fit) fit = 1; }
        const char *next = s + fit;
        if (*next == '\n') next++;
        else while (*next == ' ') next++;
        bool last = max_lines && lines == max_lines - 1;
        if (draw) {
            if (last && *next) st_text_fit(x, y + lines * line_h, w, f, s, grey);
            else text_n(x, y + lines * line_h, f, s, fit, grey);
        }
        lines++;
        if (last) break;
        s = next;
    }
    return lines;
}

/* ---------------- to the panel ---------------- */
static const uint8_t k_bayer[8][8] = {
    { 0, 32, 8, 40, 2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 }, { 12, 44, 4, 36, 14, 46, 6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
    { 3, 35, 11, 43, 1, 33, 9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 }, { 15, 47, 7, 39, 13, 45, 5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 },
};

void st_canvas_to_mono(const uint8_t *px, uint8_t *out, bool flip)
{
    for (int y = 0; y < ST_H; y++) {
        const uint8_t *row = px + (flip ? ST_H - 1 - y : y) * ST_W, *t = k_bayer[(flip ? ST_H - 1 - y : y) & 7];
        int t8[8];
        for (int k = 0; k < 8; k++) t8[k] = t[k] * 4 + 1;
        for (int x = 0; x < ST_W; x += 8) {
            const uint8_t *p = row + (flip ? ST_W - 8 - x : x);
            uint32_t w0, w1;
            memcpy(&w0, p, 4);
            memcpy(&w1, p + 4, 4);
            if (w0 == w1 && (w0 == 0 || w0 == 0xffffffffu)) { *out++ = (uint8_t)w0; continue; }      // most of a page: plain paper or ink
            unsigned b = 0;
            if (flip) for (int k = 7; k >= 0; k--) b = b << 1 | (p[k] > t8[k]);
            else for (int k = 0; k < 8; k++) b = b << 1 | (p[k] > t8[k]);
            *out++ = (uint8_t)b;
        }
    }
}
void st_canvas_to_gray4(const uint8_t *px, uint8_t *out, bool flip)
{
    for (int y = 0; y < ST_H; y++) {
        const uint8_t *row = px + (flip ? ST_H - 1 - y : y) * ST_W, *t = k_bayer[(flip ? ST_H - 1 - y : y) & 7];
        for (int x = 0; x < ST_W; x += 4) {
            unsigned b = 0;
            for (int k = 0; k < 4; k++) {
                int sx = flip ? ST_W - 1 - x - k : x + k;
                int v = row[sx] * 3, level = v / 255, rest = v % 255;        // between two greys the dots decide
                b = b << 2 | (unsigned)(level + (level < 3 && rest > t[sx & 7] * 4 + 1));
            }
            *out++ = (uint8_t)b;
        }
    }
}
