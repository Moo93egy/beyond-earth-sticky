// Beyond Earth for the reTerminal Sticky - a small drawing surface for e-paper. Plain C, no board code. MIT licence.
// The canvas holds 8-bit grey (0 = black, 255 = white). It leaves as 1 bit a pixel for fast updates or as 4 greys
// for still pictures; greys become a fixed dot pattern, so a part that did not change keeps the very same dots.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ST_W 800
#define ST_H 480
#define ST_BLACK 0
#define ST_WHITE 255
#define ST_CANVAS_BYTES ((size_t)ST_W * ST_H)
#define ST_MONO_BYTES (ST_CANVAS_BYTES / 8)
#define ST_GRAY4_BYTES (ST_CANVAS_BYTES / 4)

typedef struct { uint16_t at; uint8_t w, h; int8_t x, y; uint8_t advance; } st_glyph_t;
typedef struct { const uint8_t *bits; const st_glyph_t *glyph; uint8_t height, ascent; } st_font_t;
extern const st_font_t st_font_small, st_font_small_bold, st_font_body, st_font_bold, st_font_title, st_font_huge;

typedef struct { int x, y, w, h; } st_rect_t;

void st_canvas_use(uint8_t *pixels);                             // ST_CANVAS_BYTES
uint8_t *st_canvas_pixels(void);
void st_fill(int x, int y, int w, int h, int grey);
void st_box(int x, int y, int w, int h, int radius, int thick, int grey);        // outline
void st_round(int x, int y, int w, int h, int radius, int grey);                 // filled
void st_dashed_box(int x, int y, int w, int h);
void st_line(int x0, int y0, int x1, int y1, int thick, int grey);
void st_disc(int cx, int cy, int r, int grey);
void st_triangle(int x0, int y0, int x1, int y1, int x2, int y2, int grey);
int st_text_width(const st_font_t *f, const char *s);
int st_text(int x, int y, const st_font_t *f, const char *s, int grey);          // returns the x after the text
int st_text_fit(int x, int y, int w, const st_font_t *f, const char *s, int grey);    // cut with ".." to w
void st_text_halo(int x, int y, const st_font_t *f, const char *s);              // black with a white edge, over pictures
// Wrapped text. max_lines 0 = no limit; draws only if draw. Returns the number of lines.
int st_text_wrap(int x, int y, int w, int line_h, int max_lines, const st_font_t *f, const char *s, int grey, bool draw);

// flip turns the picture by 180 degrees
void st_canvas_to_mono(const uint8_t *px, uint8_t *out, bool flip);              // 1 = white, leftmost pixel in the top bit
void st_canvas_to_gray4(const uint8_t *px, uint8_t *out, bool flip);             // 3 = white

#ifdef ST_TEST               // the tests look at every text: where it is, and whether it had to be cut
extern void (*st_text_hook)(int x, int y, int w, int h, const char *s, int n, bool cut);
#endif
