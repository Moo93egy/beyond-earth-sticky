// Beyond Earth for the reTerminal Sticky - ink pictures. Original code and art, MIT licence.
#include "st_art.h"
#include "be_paint.h"
#include "mv_view.h"
#include "st_canvas.h"
#include <math.h>
#include <string.h>

enum { K = ST_BLACK, WH = ST_WHITE, DK = 95, MD = 170, LT = 225 };    // ink, paper, and three greys

/* ---------------- shapes, cut at the edge of the picture ---------------- */
static int s_x0, s_y0, s_x1, s_y1;                   // the picture on the canvas
static float s_k, s_ox, s_oy;                        // from picture units (226 high) to the canvas
static float W;                                      // width in picture units
#define H 226.0f

static void span(int y, int x0, int x1, int grey)    // x1 not included
{
    if (y < s_y0 || y >= s_y1) return;
    if (x0 < s_x0) x0 = s_x0;
    if (x1 > s_x1) x1 = s_x1;
    if (x1 > x0) memset(st_canvas_pixels() + y * ST_W + x0, grey, (size_t)(x1 - x0));
}
static void box(float x, float y, float w, float h, int grey)
{
    int x0 = (int)lroundf(s_ox + x * s_k), x1 = (int)lroundf(s_ox + (x + w) * s_k), y0 = (int)lroundf(s_oy + y * s_k), y1 = (int)lroundf(s_oy + (y + h) * s_k);
    for (int j = p_max(y0, s_y0); j < p_min(y1, s_y1); j++) span(j, x0, x1, grey);
}
typedef struct { float x, y; } pt;
static void shape(const pt *p, int n, int grey)      // any polygon, even-odd
{
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < n; i++) { float y = s_oy + p[i].y * s_k; if (y < lo) lo = y; if (y > hi) hi = y; }
    for (int y = p_max((int)lo, s_y0); y <= p_min((int)hi, s_y1 - 1); y++) {
        float cy = (float)y + 0.5f, cut[16];
        int c = 0;
        for (int i = 0; i < n && c < 16; i++) {
            const pt *a = &p[i], *b = &p[(i + 1) % n];
            float ay = s_oy + a->y * s_k, by = s_oy + b->y * s_k;
            if ((ay <= cy) == (by <= cy)) continue;
            float ax = s_ox + a->x * s_k, bx = s_ox + b->x * s_k, v = ax + (cy - ay) * (bx - ax) / (by - ay);
            int k = c++;
            while (k > 0 && cut[k - 1] > v) { cut[k] = cut[k - 1]; k--; }
            cut[k] = v;
        }
        for (int i = 0; i + 1 < c; i += 2) span(y, (int)lroundf(cut[i]), (int)lroundf(cut[i + 1]), grey);
    }
}
#define SHAPE(grey, ...) do { const pt pts_[] = { __VA_ARGS__ }; shape(pts_, (int)(sizeof(pts_) / sizeof(pts_[0])), grey); } while (0)
static void oval(float cx, float cy, float rx, float ry, int grey)
{
    float px = s_ox + cx * s_k, py = s_oy + cy * s_k, ax = rx * s_k, ay = ry * s_k;
    for (int y = p_max((int)(py - ay), s_y0); y <= p_min((int)(py + ay), s_y1 - 1); y++) {
        float d = ((float)y + 0.5f - py) / ay, q = 1 - d * d;
        if (q <= 0) continue;
        q = sqrtf(q) * ax;
        span(y, (int)lroundf(px - q), (int)lroundf(px + q), grey);
    }
}
static void disc(float cx, float cy, float r, int grey) { oval(cx, cy, r, r, grey); }
static void ring(float cx, float cy, float r, float t, int grey)
{
    float px = s_ox + cx * s_k, py = s_oy + cy * s_k, a = r * s_k, b = (r - t) * s_k;
    for (int y = p_max((int)(py - a), s_y0); y <= p_min((int)(py + a), s_y1 - 1); y++) {
        float d = (float)y + 0.5f - py, q = a * a - d * d, i = b * b - d * d;
        if (q <= 0) continue;
        q = sqrtf(q);
        if (i <= 0) { span(y, (int)lroundf(px - q), (int)lroundf(px + q), grey); continue; }
        i = sqrtf(i);
        span(y, (int)lroundf(px - q), (int)lroundf(px - i), grey);
        span(y, (int)lroundf(px + i), (int)lroundf(px + q), grey);
    }
}
static void bar(float x0, float y0, float x1, float y1, float t, int grey)
{
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) return;
    dx *= t / 2 / l; dy *= t / 2 / l;
    SHAPE(grey, { x0 - dy, y0 + dx }, { x1 - dy, y1 + dx }, { x1 + dy, y1 - dx }, { x0 + dy, y0 - dx });
}
static float wave(int i) { return (float)p_sin(i & 255) / 256; }      // a full turn is 256
static float dice(int a, int b) { return (float)(p_hash((uint32_t)a, (uint32_t)b, 77) & 1023) / 1024; }

/* ---------------- things that many pictures share ---------------- */
static void sky(int grey) { box(0, 0, W, H, grey); }
static void star(float x, float y, float r, int grey)
{
    SHAPE(grey, { x, y - r }, { x + r / 5, y - r / 5 }, { x + r, y }, { x + r / 5, y + r / 5 }, { x, y + r }, { x - r / 5, y + r / 5 }, { x - r, y }, { x - r / 5, y - r / 5 });
}
static void stars(int n, float low)
{
    for (int i = 0; i < n * W / 250; i++) {
        float x = dice(i, 1) * W, y = dice(i, 2) * low;
        if (i % 5) disc(x, y, 0.8f + dice(i, 3), WH); else star(x, y, 4 + dice(i, 4) * 4, WH);
    }
}
static void sun(float x, float y, float r, int rays, int grey)
{
    for (int i = 0; i < rays; i++) {
        float a = (float)i * 256 / (float)rays, c = wave((int)a + 64), s = wave((int)a), o = i & 1 ? 1.45f : 1.8f;
        SHAPE(grey, { x + (c * 1.15f - s * 0.09f) * r, y + (s * 1.15f + c * 0.09f) * r }, { x + c * o * r, y + s * o * r }, { x + (c * 1.15f + s * 0.09f) * r, y + (s * 1.15f - c * 0.09f) * r });
    }
    disc(x, y, r, grey);
}
static void moon(float x, float y, float r, int back) { disc(x, y, r, WH); disc(x + r * 0.45f, y - r * 0.2f, r * 0.85f, back); }
static void hills(float y, float amp, int seed, int grey)
{
    pt p[20];
    for (int i = 0; i < 18; i++) p[i] = (pt){ W * (float)i / 17, y - amp * (wave(i * 23 + seed * 40) * 0.6f + wave(i * 41 + seed * 90) * 0.4f) };
    p[18] = (pt){ W, H + 2 }; p[19] = (pt){ 0, H + 2 };
    shape(p, 20, grey);
}
static void sea(float y, int grey, int line)
{
    box(0, y, W, H - y, grey);
    for (int k = 0; y + 7 + (float)(k * k) * 2.2f + (float)k * 7 < H; k++) {
        float at = y + 7 + (float)(k * k) * 2.2f + (float)k * 7;
        for (int i = 0; (float)i * 34 < W + 40; i++) {
            float x = (float)i * 34 - (float)(k % 2) * 17 - 6;
            if (dice(i, k + 9) < 0.25f) continue;
            SHAPE(line, { x, at }, { x + 8, at - 3 }, { x + 16, at }, { x + 24, at - 3 }, { x + 26, at - 1 }, { x + 16, at + 3 }, { x + 8, at }, { x, at + 2 });
        }
    }
}
static void house(float x, float y, float w, float h, int wall, int lit)
{
    box(x, y - h, w, h, wall);
    SHAPE(wall, { x - w * 0.12f, y - h }, { x + w / 2, y - h - w * 0.6f }, { x + w * 1.12f, y - h });
    if (lit >= 0) { box(x + w * 0.2f, y - h * 0.7f, w * 0.2f, h * 0.25f, lit); box(x + w * 0.6f, y - h * 0.7f, w * 0.2f, h * 0.25f, lit); }
}
// the skyline of an era, standing on y
static void town(float x, float y, float k, int era, int wall, int lit)
{
    static const uint8_t hi[9] = { 30, 46, 36, 66, 52, 84, 44, 58, 32 };
    for (int i = 0; i < 9; i++) {
        float w = 15 * k, h = (float)hi[i] * k, at = x + (float)(i - 4) * 16.5f * k - w / 2;
        if (era == BE_ERA_DRAGONS) {
            box(at, y - h, w, h, wall);
            if (i & 1) SHAPE(wall, { at - 3 * k, y - h }, { at + w / 2, y - h - 26 * k }, { at + w + 3 * k, y - h });
            else for (int j = 0; j < 3; j++) box(at + (float)j * 5.6f * k, y - h - 5 * k, 3.8f * k, 6 * k, wall);
        } else if (era == BE_ERA_SAIL) { h *= 0.75f; house(at, y, w, h, wall, -1); if (i == 5) { box(at + 5 * k, y - h - 34 * k, 5 * k, 30 * k, wall); SHAPE(wall, { at + 2 * k, y - h - 32 * k }, { at + 7.5f * k, y - h - 54 * k }, { at + 13 * k, y - h - 32 * k }); } }
        else if (era == BE_ERA_DEEP) { h *= 0.62f; if (i & 1) { disc(at + w / 2, y - h, w * 0.72f, wall); box(at + w * 0.2f, y - h, w * 0.6f, h, wall); } else { oval(at + w / 2, y, w * 0.75f, h, wall); } }
        else if (era == BE_ERA_FALL) SHAPE(wall, { at, y }, { at, y - h }, { at + w * 0.3f, y - h * 0.86f }, { at + w * 0.5f, y - h * 1.05f }, { at + w * 0.8f, y - h * 0.7f }, { at + w, y - h * 0.78f }, { at + w, y });
        else { box(at, y - h, w, h, wall); if (i & 1) box(at + 6 * k, y - h - 14 * k, 2.5f * k, 15 * k, wall); }
        if (lit >= 0) for (float j = 10 * k; j < h - 5 * k; j += 11 * k) for (int c = 0; c < 2; c++) if (dice(i * 3 + c, (int)(j / k)) < 0.6f) box(at + (3 + (float)c * 6) * k, y - j, 3 * k, 4.5f * k, lit);
    }
}
static void person(float x, float y, float h, int grey)            // from the feet up
{
    disc(x, y - h * 0.87f, h * 0.13f, grey);
    SHAPE(grey, { x - h * 0.13f, y - h * 0.72f }, { x + h * 0.13f, y - h * 0.72f }, { x + h * 0.2f, y - h * 0.3f }, { x + h * 0.13f, y }, { x + h * 0.03f, y },
          { x, y - h * 0.28f }, { x - h * 0.05f, y }, { x - h * 0.15f, y }, { x - h * 0.2f, y - h * 0.3f });
}
static void tree(float x, float y, float h, int grey)
{
    box(x - h * 0.05f, y - h * 0.4f, h * 0.1f, h * 0.4f, grey);
    disc(x, y - h * 0.68f, h * 0.3f, grey); disc(x - h * 0.2f, y - h * 0.5f, h * 0.2f, grey); disc(x + h * 0.21f, y - h * 0.52f, h * 0.2f, grey);
}
static void flag(float x, float y, float h, int grey)
{
    box(x - 1.5f, y - h, 3, h, grey);
    SHAPE(grey, { x, y - h }, { x + h * 0.45f, y - h * 0.9f }, { x + h * 0.3f, y - h * 0.8f }, { x + h * 0.45f, y - h * 0.66f }, { x, y - h * 0.62f });
}
static void smoke(float x, float y, float r, int n, float dx, float dy, int grey) { for (int i = 0; i < n; i++) disc(x + (float)i * dx + wave(i * 60) * r * 0.4f, y + (float)i * dy, r * (0.7f + (float)i * 0.12f), grey); }
static void coin(float x, float y, float r) { oval(x, y, r + 1.6f, r * 0.42f + 1.6f, K); oval(x, y, r, r * 0.42f, WH); oval(x, y, r * 0.6f, r * 0.2f, MD); }
static void crown(float x, float y, float w, int body, int edge)
{
    float h = w * 0.62f;
    for (int k = 0; k < 2; k++) {
        float e = k ? 0 : w * 0.05f;
        int c = k ? body : edge;
        SHAPE(c, { x - w / 2 - e, y + e }, { x - w * 0.58f - e, y - h * 0.8f - e * 2 }, { x - w * 0.28f, y - h * 0.38f - e }, { x, y - h - e * 2 }, { x + w * 0.28f, y - h * 0.38f - e }, { x + w * 0.58f + e, y - h * 0.8f - e * 2 }, { x + w / 2 + e, y + e });
        disc(x, y - h * 1.05f, w * 0.07f + e, c); disc(x - w * 0.58f, y - h * 0.85f, w * 0.06f + e, c); disc(x + w * 0.58f, y - h * 0.85f, w * 0.06f + e, c);
    }
    box(x - w / 2, y - h * 0.22f, w, w * 0.035f, edge);
    for (int i = -1; i <= 1; i++) star(x + (float)i * w * 0.27f, y - h * 0.4f + (i ? h * 0.1f : 0), w * 0.08f, edge);
}
static void ship(float x, float y, float k, int hull, int sail)    // y: the water
{
    SHAPE(hull, { x - 52 * k, y - 20 * k }, { x + 44 * k, y - 20 * k }, { x + 62 * k, y - 30 * k }, { x + 42 * k, y + 4 * k }, { x - 40 * k, y + 4 * k });
    bar(x + 48 * k, y - 24 * k, x + 80 * k, y - 42 * k, 2.4f * k, hull);
    for (int m = -1; m <= 1; m++) {
        float mx = x + (float)m * 30 * k, top = y - (m ? 92 : 112) * k;
        box(mx - 1.4f * k, top, 2.8f * k, y - 18 * k - top, hull);
        for (int s = 0; s < 2; s++) {
            float a = top + (6 + (float)s * 34) * k, w = (11 + (float)s * 4) * k, h = 28 * k;
            for (int e = 0; e < 2; e++) {
                float o = e ? 0 : 1.6f * k;
                SHAPE(e ? sail : hull, { mx - w - o, a - o }, { mx + w + o, a - o }, { mx + w * 1.3f + o, a + h * 0.5f }, { mx + w * 1.05f + o, a + h + o }, { mx, a + h * 0.86f + o }, { mx - w * 1.05f - o, a + h + o }, { mx - w * 0.75f - o, a + h * 0.5f });
            }
        }
        SHAPE(hull, { mx, top }, { mx + 13 * k, top - 4 * k }, { mx, top - 9 * k });
    }
}
static void rocket(float x, float y, float k, int body, int edge)  // y: the nozzle
{
    for (int e = 0; e < 2; e++) {
        float o = e ? 0 : 2.2f;
        int c = e ? body : edge;
        SHAPE(c, { x - 13 * k - o, y + o }, { x - 14 * k - o, y - 62 * k }, { x - 9 * k - o, y - 88 * k }, { x, y - 108 * k - o * 2 }, { x + 9 * k + o, y - 88 * k }, { x + 14 * k + o, y - 62 * k }, { x + 13 * k + o, y + o });
    }
    SHAPE(edge, { x - 13 * k, y - 30 * k }, { x - 30 * k, y - 4 * k }, { x - 30 * k, y + 10 * k }, { x - 13 * k, y });
    SHAPE(edge, { x + 13 * k, y - 30 * k }, { x + 30 * k, y - 4 * k }, { x + 30 * k, y + 10 * k }, { x + 13 * k, y });
    disc(x, y - 64 * k, 7 * k, edge); disc(x, y - 64 * k, 4 * k, body);
    SHAPE(edge, { x, y - 66 * k + 30 * k }, { x + 14 * k, y - 14 * k }, { x + 14 * k, y }, { x, y });
    box(x - 14 * k, y - 84 * k, 28 * k, 2.4f * k, edge);
}
static void dragon(float x, float y, float k, int c)               // flying to the right, y: the body
{
    SHAPE(c, { x - 92 * k, y + 22 * k }, { x - 78 * k, y + 8 * k }, { x - 50 * k, y + 8 * k }, { x - 22 * k, y - 8 * k }, { x + 16 * k, y - 12 * k }, { x + 38 * k, y - 28 * k }, { x + 52 * k, y - 32 * k },
          { x + 56 * k, y - 44 * k }, { x + 62 * k, y - 32 * k }, { x + 84 * k, y - 20 * k }, { x + 64 * k, y - 16 * k }, { x + 48 * k, y - 14 * k }, { x + 28 * k, y + 8 * k }, { x - 10 * k, y + 14 * k },
          { x - 44 * k, y + 20 * k }, { x - 72 * k, y + 18 * k }, { x - 82 * k, y + 32 * k });
    SHAPE(c, { x - 14 * k, y - 4 * k }, { x - 30 * k, y - 70 * k }, { x - 62 * k, y - 88 * k }, { x - 52 * k, y - 62 * k }, { x - 60 * k, y - 46 * k }, { x - 40 * k, y - 38 * k }, { x - 38 * k, y - 18 * k });
    SHAPE(c, { x + 18 * k, y - 8 * k }, { x + 18 * k, y - 62 * k }, { x + 46 * k, y - 92 * k }, { x + 6 * k, y - 76 * k }, { x - 4 * k, y - 48 * k }, { x - 8 * k, y - 20 * k });
    disc(x + 60 * k, y - 27 * k, 2 * k, c == K ? WH : K);
}
static void flame(float x, float y, float h, int outer, int inner)
{
    SHAPE(outer, { x - h * 0.3f, y }, { x - h * 0.36f, y - h * 0.34f }, { x - h * 0.2f, y - h * 0.5f }, { x - h * 0.16f, y - h * 0.8f }, { x + h * 0.02f, y - h * 0.62f }, { x + h * 0.1f, y - h }, { x + h * 0.22f, y - h * 0.55f }, { x + h * 0.36f, y - h * 0.4f }, { x + h * 0.3f, y });
    SHAPE(inner, { x - h * 0.14f, y }, { x - h * 0.17f, y - h * 0.22f }, { x - h * 0.02f, y - h * 0.5f }, { x + h * 0.12f, y - h * 0.25f }, { x + h * 0.15f, y });
}
static void gear(float x, float y, float r, int teeth, int c, int hole)
{
    for (int i = 0; i < teeth; i++) {
        int a = i * 256 / teeth;
        bar(x, y, x + wave(a + 64) * r * 1.2f, y + wave(a) * r * 1.2f, r * 0.26f, c);
    }
    disc(x, y, r, c); disc(x, y, r * 0.72f, hole); disc(x, y, r * 0.3f, c);
    for (int i = 0; i < 5; i++) bar(x, y, x + wave(i * 51 + 64) * r * 0.8f, y + wave(i * 51) * r * 0.8f, r * 0.15f, c);
    disc(x, y, r * 0.12f, hole);
}
static void burst(float x, float y, float r, int n, int c)
{
    for (int i = 0; i < n; i++) {
        float a = wave(i * 256 / n + 64), b = wave(i * 256 / n);
        bar(x + a * r * 0.3f, y + b * r * 0.3f, x + a * r * 0.8f, y + b * r * 0.8f, 1.6f, c);
        disc(x + a * r, y + b * r, 2, c);
    }
}
static void column(float x, float y, float h, int c, int line)
{
    box(x - 13, y - 6, 26, 6, c); box(x - 9, y - h, 18, h, c);
    for (int i = -1; i <= 1; i++) box(x + (float)i * 5 - 0.7f, y - h + 2, 1.4f, h - 9, line);
}
static void sword(float x, float y, float k, int side, int blade, int edge)     // point up, leaning to side
{
    float s = (float)side;
#define AT(a, b) { x + s * ((a) * 0.707f + (b) * 0.707f) * k, y + ((a) * 0.707f - (b) * 0.707f) * k }        // a across, b along
    SHAPE(edge, AT(-8, -30), AT(8, -30), AT(8, 100), AT(0, 118), AT(-8, 100));
    SHAPE(blade, AT(-5, -26), AT(5, -26), AT(5, 99), AT(0, 111), AT(-5, 99));
    SHAPE(edge, AT(0, -26), AT(1.4f, 96), AT(-1.4f, 96));
    SHAPE(edge, AT(-26, -34), AT(26, -34), AT(26, -24), AT(-26, -24));
    SHAPE(edge, AT(-5, -62), AT(5, -62), AT(5, -30), AT(-5, -30));
#undef AT
    disc(x - s * 66 * 0.707f * k, y + 66 * 0.707f * k, 9 * k, edge);
}
static void dead_tree(float x, float y, float k, int c)
{
    SHAPE(c, { x - 7 * k, y }, { x - 4 * k, y - 60 * k }, { x + 3 * k, y - 60 * k }, { x + 8 * k, y });
    bar(x, y - 50 * k, x - 30 * k, y - 92 * k, 4 * k, c); bar(x, y - 56 * k, x + 24 * k, y - 104 * k, 4 * k, c);
    bar(x - 18 * k, y - 75 * k, x - 42 * k, y - 78 * k, 2.6f * k, c); bar(x + 14 * k, y - 84 * k, x + 38 * k, y - 90 * k, 2.6f * k, c); bar(x + 10 * k, y - 76 * k, x + 2 * k, y - 112 * k, 2.4f * k, c);
}
static void snow(int n, int grey) { for (int i = 0; i < n * W / 250; i++) { float x = dice(i, 21) * W, y = dice(i, 22) * H; if (i % 4) disc(x, y, 1.3f + dice(i, 23) * 1.4f, grey); else { bar(x - 5, y, x + 5, y, 1.4f, grey); bar(x - 2.5f, y - 4.3f, x + 2.5f, y + 4.3f, 1.4f, grey); bar(x - 2.5f, y + 4.3f, x + 2.5f, y - 4.3f, 1.4f, grey); } } }

/* ---------------- the scenes ---------------- */
static void scene(int pic, int era)
{
    float c = W / 2;
    switch (pic) {
    case ST_PIC_DROUGHT:
        sky(LT); sun(c + 30, 70, 38, 20, K); disc(c + 30, 70, 32, WH);
        box(0, 160, W, 70, WH); box(0, 158, W, 3, K);
        for (int i = 0; (float)i * 30 < W + 30; i++) { float x = (float)i * 30 - dice(i, 5) * 10; bar(x, 160, x + 10, 182, 2.2f, K); bar(x + 10, 182, x - 6, 204, 2.2f, K); bar(x + 10, 182, x + 32, 190, 2.2f, K); bar(x - 6, 204, x + 6, H, 2.2f, K); bar(x + 32, 190, x + 24, 212, 2.2f, K); }
        dead_tree(c - 62, 186, 1.1f, K);
        break;
    case ST_PIC_WALKERS:
        sky(WH); disc(c + 48, 96, 50, K); disc(c + 48, 96, 46, LT);
        hills(140, 14, 3, MD); hills(178, 10, 1, K);
        for (int i = 0; i < 7; i++) {
            float x = c - 96 + (float)i * 31, h = i % 3 == 1 ? 34 : 52, y = 178 - 10 * (wave((int)(x / W * 391) + 40) * 0.6f + wave((int)(x / W * 697) + 90) * 0.4f) + 5;
            person(x, y, h, K);
            if (h > 40) { disc(x - 10, y - h * 0.62f, 9, K); bar(x + 10, y - h * 0.8f, x + 14, y, 2.4f, K); }
        }
        break;
    case ST_PIC_GEARS:
        sky(WH); gear(c - 30, 96, 58, 14, K, WH); gear(c + 60, 158, 40, 10, K, LT); gear(c + 62, 48, 26, 8, DK, WH);
        box(0, 206, W, 20, K); for (float x = 8; x < W; x += 22) disc(x, 216, 3, WH);
        break;
    case ST_PIC_SWORDS:
        sky(K); disc(c, 104, 92, DK); sword(c - 8, 128, 0.95f, 1, WH, K); sword(c + 8, 128, 0.95f, -1, WH, K);
        break;
    case ST_PIC_STORM:
        sky(DK);
        for (int i = 0; (float)i * 44 < W + 60; i++) { float x = (float)i * 44; disc(x, 24 + dice(i, 31) * 16, 34, K); disc(x + 20, 54 + dice(i, 32) * 10, 20, K); }
        SHAPE(WH, { c + 20, 56 }, { c - 22, 124 }, { c + 2, 122 }, { c - 20, 182 }, { c + 42, 104 }, { c + 16, 106 }, { c + 48, 56 });
        for (int i = 0; i < 26 * W / 250; i++) { float x = dice(i, 33) * W, y = 80 + dice(i, 34) * 90; bar(x, y, x - 7, y + 17, 1.4f, WH); }
        hills(196, 6, 2, K); town(c - 58, 200, 0.7f, era, K, WH); town(c + 80, 200, 0.55f, era, K, WH);
        break;
    case ST_PIC_DOVE:
        sky(LT); sun(c, 108, 62, 24, WH); disc(c, 108, 70, WH);
        SHAPE(K, { c - 92, 150 }, { c - 50, 116 }, { c - 20, 100 }, { c - 46, 30 }, { c + 4, 62 }, { c + 34, 96 }, { c + 52, 82 }, { c + 70, 84 }, { c + 88, 94 }, { c + 70, 98 }, { c + 60, 120 }, { c + 28, 142 }, { c - 20, 146 }, { c - 60, 152 }, { c - 84, 168 });
        SHAPE(WH, { c - 78, 151 }, { c - 48, 121 }, { c - 12, 104 }, { c - 34, 42 }, { c + 1, 67 }, { c + 34, 102 }, { c + 54, 87 }, { c + 68, 89 }, { c + 66, 96 }, { c + 56, 116 }, { c + 27, 137 }, { c - 20, 141 }, { c - 62, 147 });
        for (int i = 0; i < 3; i++) bar(c - 24 + (float)i * 10, 60 + (float)i * 6, c - 2 + (float)i * 10, 100 + (float)i * 4, 2, K);
        disc(c + 64, 91, 2.6f, K);
        bar(c + 84, 95, c + 112, 122, 2.4f, K); for (int i = 0; i < 4; i++) { oval(c + 90 + (float)i * 7, 110 + (float)i * 6, 7, 3.4f, K); oval(c + 98 + (float)i * 6, 98 + (float)i * 6, 3.4f, 7, K); }
        break;
    case ST_PIC_BOOK:
        sky(K); stars(18, 90);
        for (int i = -4; i <= 4; i++) SHAPE(i & 1 ? DK : MD, { c - 4, 150 }, { c + 4, 150 }, { c + (float)i * 30 + 9, 10 }, { c + (float)i * 30 - 9, 10 });
        SHAPE(WH, { c, 152 }, { c - 46, 132 }, { c - 104, 146 }, { c - 104, 196 }, { c - 46, 182 }, { c, 202 }, { c + 46, 182 }, { c + 104, 196 }, { c + 104, 146 }, { c + 46, 132 });
        SHAPE(K, { c - 1.5f, 152 }, { c + 1.5f, 152 }, { c + 1.5f, 202 }, { c - 1.5f, 202 });
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) { float y = 146 + (float)i * 10, d = (float)s; bar(c + d * 12, y + 10, c + d * 48, y - 4, 2, K); bar(c + d * 48, y - 4, c + d * 94, y + 8, 2, K); }
        break;
    case ST_PIC_RINGS:
        sky(WH); for (int i = 0; i < 9 * W / 250; i++) { float x = dice(i, 41) * W, y = dice(i, 42) * H, r = 5 + dice(i, 43) * 5; disc(x - r * 0.5f, y, r * 0.62f, MD); disc(x + r * 0.5f, y, r * 0.62f, MD); SHAPE(MD, { x - r * 1.06f, y + r * 0.25f }, { x + r * 1.06f, y + r * 0.25f }, { x, y + r * 1.5f }); }
        ring(c - 34, 124, 56, 13, K); ring(c - 34, 124, 53, 6, WH); ring(c + 38, 124, 56, 13, K); ring(c + 38, 124, 53, 6, WH);
        SHAPE(K, { c - 34, 70 }, { c - 58, 44 }, { c - 46, 28 }, { c - 22, 28 }, { c - 10, 44 }); SHAPE(WH, { c - 34, 64 }, { c - 50, 45 }, { c - 34, 45 }); SHAPE(LT, { c - 34, 64 }, { c - 34, 45 }, { c - 18, 45 });
        SHAPE(WH, { c - 52, 41 }, { c - 44, 32 }, { c - 24, 32 }, { c - 16, 41 });
        break;
    case ST_PIC_COMET:
        sky(K); stars(40, 170);
        SHAPE(DK, { c + 58, 56 }, { c - 125, 128 }, { c - 125, 150 }, { c + 66, 74 }); SHAPE(MD, { c + 58, 58 }, { c - 100, 122 }, { c - 90, 128 }, { c + 64, 72 }); SHAPE(WH, { c + 60, 60 }, { c - 40, 104 }, { c + 64, 70 });
        disc(c + 62, 64, 13, WH); star(c + 62, 64, 28, WH);
        hills(188, 8, 4, DK); oval(c - 40, 186, 34, 34, WH); box(c - 74, 184, 68, 40, WH); SHAPE(K, { c - 42, 154 }, { c - 26, 158 }, { c - 34, 184 }, { c - 44, 184 }); bar(c - 34, 172, c - 8, 138, 9, WH); box(c - 74, 188, 68, 2.4f, K);
        break;
    case ST_PIC_SPY:
        sky(K); SHAPE(MD, { c + 50, 34 }, { c - 40, 208 }, { c + 125, 208 }); box(c + 47, 24, 6, 184, DK); SHAPE(WH, { c + 40, 34 }, { c + 60, 34 }, { c + 56, 20 }, { c + 44, 20 }); disc(c + 50, 38, 8, WH);
        box(0, 208, W, 18, DK);
        SHAPE(K, { c - 34, 208 }, { c - 28, 104 }, { c - 14, 92 }, { c + 14, 92 }, { c + 28, 104 }, { c + 36, 208 });
        disc(c, 76, 17, K); SHAPE(K, { c - 34, 72 }, { c + 34, 72 }, { c + 26, 64 }, { c + 15, 62 }, { c + 12, 46 }, { c - 12, 46 }, { c - 15, 62 }, { c - 26, 64 });
        box(c + 2, 75, 9, 2.6f, WH); box(c - 11, 75, 9, 2.6f, WH); SHAPE(DK, { c, 96 }, { c - 14, 100 }, { c, 128 }, { c + 14, 100 });
        box(c - 32, 146, 24, 16, WH); box(c - 29, 150, 18, 2, K); box(c - 29, 155, 12, 2, K);
        break;
    case ST_PIC_FIREWORKS:
        sky(K); burst(c - 60, 56, 40, 14, WH); burst(c + 56, 48, 46, 18, WH); burst(c + 4, 104, 30, 12, MD); burst(c - 104, 112, 22, 10, MD); burst(c + 108, 118, 22, 10, WH);
        hills(204, 5, 1, DK); town(c, 206, 0.85f, era, DK, WH);
        for (int i = 0; (float)i * 16 < W; i++) person((float)i * 16 + 4, H + 6, 24 + dice(i, 51) * 8, K);
        break;
    case ST_PIC_MINE:
        sky(DK); SHAPE(K, { 0, H }, { 0, 60 }, { c - 80, 26 }, { c - 20, 8 }, { c + 50, 20 }, { c + 100, 50 }, { W, 70 }, { W, H });
        SHAPE(MD, { c - 62, 196 }, { c - 54, 70 }, { c + 54, 70 }, { c + 62, 196 }); SHAPE(K, { c - 46, 196 }, { c - 42, 84 }, { c + 42, 84 }, { c + 46, 196 });
        SHAPE(WH, { c - 66, 196 }, { c - 58, 58 }, { c - 46, 58 }, { c - 52, 196 }); SHAPE(WH, { c + 66, 196 }, { c + 58, 58 }, { c + 46, 58 }, { c + 52, 196 }); box(c - 66, 56, 132, 13, WH); box(c - 66, 60, 132, 1.6f, K);
        bar(c - 10, 130, c - 40, H, 3, WH); bar(c + 10, 130, c + 40, H, 3, WH); for (int i = 0; i < 5; i++) box(c - 18 - (float)i * 6, 146 + (float)(i * i) * 4 + (float)i * 3, 36 + (float)i * 12, 4, MD);
        disc(c, 100, 11, DK); disc(c, 100, 6, WH);
        SHAPE(WH, { c - 30, 158 }, { c + 30, 158 }, { c + 22, 194 }, { c - 22, 194 }); SHAPE(K, { c - 24, 163 }, { c + 24, 163 }, { c + 18, 189 }, { c - 18, 189 }); for (int i = 0; i < 5; i++) disc(c - 20 + (float)i * 10, 154, 7, i & 1 ? MD : WH);
        disc(c - 16, 198, 7, WH); disc(c + 16, 198, 7, WH);
        break;
    case ST_PIC_FLIGHT:
        if (era == BE_ERA_DEEP) {                        // out of the dark, up into the light
            sky(DK); SHAPE(MD, { c - 20, 0 }, { c + 50, 0 }, { c + 110, H }, { c - 80, H }); SHAPE(WH, { c, 0 }, { c + 30, 0 }, { c + 62, H }, { c - 34, H });
            for (int i = 0; i < 18; i++) ring(c - 62 + dice(i, 3) * 150, 150 + dice(i, 5) * 74, 3 + dice(i, 7) * 6, 2, K);
            box(c + 2, 60, 24, 78, K); disc(c + 14, 60, 12, K); disc(c + 14, 72, 6.5f, WH); disc(c + 14, 96, 4.5f, WH); SHAPE(K, { c + 2, 112 }, { c - 14, 146 }, { c + 42, 146 }, { c + 26, 112 });
            for (int i = 0; i < 5; i++) { float x = c - 96 + dice(i, 11) * 50, y = 40 + (float)i * 34; oval(x, y, 10, 4, WH); SHAPE(WH, { x - 8, y }, { x - 16, y - 5 }, { x - 16, y + 5 }); }
            break;
        }
        if (era == BE_ERA_SAIL) { sky(LT); sun(c + 60, 74, 30, 18, WH); sea(158, WH, K); ship(c - 4, 172, 1.15f, K, WH); break; }
        if (era == BE_ERA_DRAGONS) { sky(WH); disc(c, 84, 74, LT); hills(178, 26, 5, MD); hills(204, 10, 2, K); dragon(c, 104, 1.15f, K); person(c + 2, 96, 24, K); break; }
        sky(K); stars(34, 150); moon(c + 78, 46, 24, K); SHAPE(MD, { c - 30, 138 }, { c - 42, H }, { c + 2, H }, { c - 12, 138 }); SHAPE(WH, { c - 27, 138 }, { c - 33, 212 }, { c - 9, 212 }, { c - 14, 138 });
        rocket(c - 21, 136, 1.1f, WH, K); smoke(c - 21, 222, 22, 5, -24, -3, WH); smoke(c - 21, 222, 22, 5, 24, -3, WH);
        break;
    case ST_PIC_RAID:
        if (era == BE_ERA_DEEP) {                        // the kraken holds a dome
            sky(K); stars(14, 200); oval(c, 214, 86, 62, WH); town(c, 210, 0.75f, era, K, WH); box(0, 210, W, 18, DK);
            oval(c + 4, 70, 40, 50, MD); disc(c - 12, 88, 9, WH); disc(c + 20, 88, 9, WH); disc(c - 11, 90, 4, K); disc(c + 19, 90, 4, K);
            for (int i = 0; i < 6; i++) {
                float px = c - 26 + (float)i * 12, py = 110;
                for (int k = 1; k <= 16; k++) { float u = (float)k / 16, x = c - 26 + (float)i * 12 + ((float)i - 2.5f) * 34 * u + wave(k * 16 + i * 40) * 8 * u, y = 110 + u * 88; bar(px, py, x, y, 12 - u * 8, MD); if (k % 3 == 1) disc(x, y, 2.6f - u, WH); px = x; py = y; }
            }
            break;
        }
        if (era == BE_ERA_DRAGONS) { sky(MD); hills(196, 6, 2, K); town(c - 20, 200, 0.75f, era, K, WH); flame(c - 70, 176, 52, K, WH); flame(c + 26, 172, 40, K, WH); dragon(c + 6, 92, 1.05f, K); SHAPE(WH, { c + 92, 74 }, { c + 125, 96 }, { c + 125, 126 }, { c + 108, 104 }); break; }
        if (era == BE_ERA_SAIL) { sky(K); moon(c + 74, 44, 26, K); stars(16, 90); sea(166, DK, WH); ship(c - 14, 178, 1.1f, WH, DK); disc(c - 14, 104, 9, WH); disc(c - 18, 103, 2.6f, K); disc(c - 10, 103, 2.6f, K); box(c - 18, 110, 8, 3, K); break; }
        if (era == BE_ERA_FALL) { sky(LT); disc(c + 60, 56, 30, WH); hills(170, 8, 1, MD); town(c, 184, 1.3f, era, K, -1); box(0, 184, W, 50, K); SHAPE(WH, { c - 24, 214 }, { c - 24, 164 }, { c, 146 }, { c + 24, 164 }, { c + 24, 214 }); SHAPE(K, { c - 17, 214 }, { c - 17, 168 }, { c, 155 }, { c + 17, 168 }, { c + 17, 214 }); disc(c - 5, 186, 2.4f, WH); disc(c + 5, 186, 2.4f, WH); break; }
        sky(K); stars(20, 100); sun(c + 78, 40, 34, 22, WH);
        for (int i = 0; i < 5; i++) for (int k = 0; k < 14; k++) { float x = (float)k * W / 13; bar(x, 90 + (float)i * 9 + wave(k * 34 + i * 20) * 12, x + W / 13, 90 + (float)i * 9 + wave(k * 34 + 34 + i * 20) * 12, i == 2 ? 5 : 2, i & 1 ? DK : MD); }
        town(c - 30, 208, 0.9f, era, DK, -1); box(0, 206, W, 20, DK); SHAPE(WH, { c - 54, 120 }, { c - 70, 150 }, { c - 58, 149 }, { c - 68, 178 }, { c - 40, 142 }, { c - 52, 143 }, { c - 42, 120 });
        break;
    case ST_PIC_SHIP:
        sky(LT); disc(c - 64, 56, 24, WH); for (int i = 0; i < 3; i++) { oval(c + 60 - (float)i * 14, 44 + (float)(i % 2) * 6, 20, 9, WH); } SHAPE(DK, { W, 166 }, { W, 126 }, { W - 34, 140 }, { W - 70, 166 }); sea(164, WH, K); ship(c - 8, 180, 1.1f, K, WH);
        break;
    case ST_PIC_GOLD:
        sky(K); star(c - 70, 40, 14, WH); star(c + 78, 62, 18, WH); star(c + 26, 28, 9, WH);
        box(0, 200, W, 26, DK);
        for (int s = 0; s < 5; s++) { static const uint8_t n[5] = { 4, 9, 13, 7, 5 }; for (int i = 0; i < n[s]; i++) coin(c - 88 + (float)s * 44 + wave(i * 70 + s * 50) * 2, 202 - (float)i * 9.5f, 20); }
        break;
    case ST_PIC_MASK:
        sky(LT); for (int i = 0; i < 16; i++) { int a = i * 16 + 8; SHAPE(WH, { c, 108 }, { c + wave(a + 60) * 200, 108 + wave(a - 4) * 200 }, { c + wave(a + 68) * 200, 108 + wave(a + 4) * 200 }); }
        SHAPE(K, { c - 60, 40 }, { c - 34, 20 }, { c, 12 }, { c + 34, 20 }, { c + 60, 40 }, { c + 58, 120 }, { c + 40, 170 }, { c, 204 }, { c - 40, 170 }, { c - 58, 120 });
        SHAPE(WH, { c - 54, 44 }, { c - 32, 26 }, { c, 18 }, { c + 32, 26 }, { c + 54, 44 }, { c + 52, 118 }, { c + 36, 166 }, { c, 197 }, { c - 36, 166 }, { c - 52, 118 });
        for (int i = 0; i < 7; i++) bar(c - 36 + (float)i * 12, 24 + fabsf((float)i - 3) * 4, c - 24 + (float)i * 8, 54, 4, K);
        box(c - 53, 54, 106, 4, K);
        SHAPE(K, { c - 44, 92 }, { c - 30, 82 }, { c - 10, 92 }, { c - 28, 99 }); SHAPE(K, { c + 44, 92 }, { c + 30, 82 }, { c + 10, 92 }, { c + 28, 99 }); bar(c - 46, 76, c - 10, 80, 5, K); bar(c + 46, 76, c + 10, 80, 5, K);
        SHAPE(K, { c - 4, 90 }, { c + 4, 90 }, { c + 11, 132 }, { c - 11, 132 }); SHAPE(LT, { c, 92 }, { c + 6, 128 }, { c - 6, 128 }); SHAPE(K, { c - 20, 150 }, { c, 144 }, { c + 20, 150 }, { c, 160 });
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) disc(c + (float)s * 34, 112 + (float)i * 14, 4 - (float)i, K);
        break;
    case ST_PIC_CROWD:
        sky(LT); town(c, 150, 1.0f, era, MD, -1); box(0, 148, W, 80, WH);
        flag(c - 74, 160, 100, K); flag(c + 40, 156, 116, K);
        for (int r = 0; r < 3; r++) for (int i = 0; (float)i * 27 < W + 30; i++) {
            float x = (float)i * 27 + (float)(r & 1) * 13 - 6, y = 204 + (float)r * 18, h = 52 + dice(i, r + 60) * 10;
            int g = r == 0 ? DK : K;
            person(x, y, h + 4, WH); person(x, y, h, g);
            if (dice(i, r + 64) < 0.55f) { bar(x + 6, y - h * 0.66f, x + 12, y - h * 1.12f, 5, g); disc(x + 12, y - h * 1.14f, 4.4f, g); }
        }
        break;
    case ST_PIC_CRANE:
        sky(LT); disc(c - 70, 46, 20, WH);
        for (int i = 0; i < 4; i++) { float w = 92 - (float)i * 18; box(c - 20 - w / 2, 164 - (float)i * 34, w, 35, K); box(c - 20 - w / 2 + 3, 167 - (float)i * 34, w - 6, 29, i == 3 ? LT : WH); for (float x = c - 20 - w / 2 + 9; x < c - 26 + w / 2; x += 14) box(x, 174 - (float)i * 34, 7, 16, K); }
        for (int i = 0; i < 6; i++) box(c - 78, 82 + (float)i * 20, 26, 2, K);
        box(c - 78, 70, 2.4f, 130, K); box(c - 54, 70, 2.4f, 130, K);
        box(c + 58, 40, 8, 160, K); bar(c + 100, 34, c - 44, 34, 6, K); bar(c + 62, 14, c - 30, 32, 2, K); bar(c + 62, 14, c + 98, 32, 2, K); box(c + 60, 12, 4, 30, K); box(c + 86, 36, 16, 14, K); box(c - 21, 36, 2, 12, K);
        box(0, 198, W, 30, K); for (int i = 0; i < 4; i++) person(c - 104 + (float)i * 62, 222, 20, WH);
        break;
    case ST_PIC_WINTER:
        sky(DK); hills(128, 24, 3, MD); hills(160, 12, 6, WH); town(c + 10, 176, 0.85f, era, K, WH); hills(190, 9, 1, WH);
        for (int i = 0; i < 9; i++) if (i != 4) oval(c + 10 + (float)(i - 4) * 14, 176, 9, 5, WH);
        SHAPE(K, { c - 96, 214 }, { c - 78, 160 }, { c - 60, 214 }); SHAPE(K, { c - 92, 190 }, { c - 78, 142 }, { c - 64, 190 }); SHAPE(WH, { c - 84, 162 }, { c - 78, 142 }, { c - 71, 164 }, { c - 78, 158 });
        SHAPE(K, { c + 82, 220 }, { c + 98, 172 }, { c + 114, 220 }); SHAPE(WH, { c + 92, 190 }, { c + 98, 172 }, { c + 105, 192 }, { c + 98, 186 });
        snow(56, WH);
        break;
    case ST_PIC_FEVER:                                   // the bird mask of the fever doctors
        sky(K); moon(c + 86, 40, 20, K); stars(14, 100);
        SHAPE(DK, { c - 74, H }, { c - 60, 160 }, { c - 22, 138 }, { c + 34, 138 }, { c + 62, 166 }, { c + 74, H });
        disc(c - 6, 92, 48, WH); SHAPE(WH, { c + 14, 58 }, { c + 60, 104 }, { c + 104, 172 }, { c + 34, 134 }, { c - 6, 140 }); SHAPE(LT, { c + 30, 110 }, { c + 104, 172 }, { c + 34, 134 });
        disc(c + 8, 86, 15, K); disc(c + 8, 86, 9.5f, MD); disc(c + 12, 82, 3, WH); bar(c + 30, 106, c + 84, 152, 2, K); for (int i = 0; i < 4; i++) disc(c + 40 + (float)i * 11, 122 + (float)i * 10, 1.6f, K);
        SHAPE(K, { c - 78, 66 }, { c - 50, 48 }, { c + 44, 48 }, { c + 66, 62 }, { c - 6, 58 }); SHAPE(DK, { c - 80, 62 }, { c + 70, 58 }, { c + 70, 52 }, { c + 34, 44 }, { c + 28, 10 }, { c - 40, 12 }, { c - 46, 46 }, { c - 80, 56 }); box(c - 45, 36, 78, 6, WH);
        break;
    case ST_PIC_FLOOD:
        sky(LT); for (int i = 0; i < 34 * W / 250; i++) { float x = dice(i, 71) * W, y = dice(i, 72) * 120; bar(x, y, x - 5, y + 14, 1.4f, K); }
        house(c - 92, 190, 44, 50, K, WH); house(c - 26, 200, 52, 66, K, WH); house(c + 48, 190, 44, 46, K, WH);
        sea(150, WH, K); person(c, 98, 26, K); bar(c + 5, 80, c + 16, 64, 3, K);
        SHAPE(K, { W + 4, 150 }, { W - 40, 134 }, { W - 78, 146 }, { W - 96, 170 }, { W - 70, 158 }, { W - 40, 164 }, { W - 30, 190 }, { W + 4, 206 });
        SHAPE(WH, { W + 4, 160 }, { W - 40, 142 }, { W - 72, 152 }, { W - 40, 154 }, { W - 20, 184 }, { W + 4, 196 });
        break;
    case ST_PIC_DRUM:
        sky(DK); for (int i = 0; (float)i * 22 < W + 20; i++) { float x = (float)i * 22 + 4, t = 22 + dice(i, 81) * 28; box(x - 1.5f, t, 3, 200, K); SHAPE(K, { x - 5, t + 2 }, { x, t - 18 }, { x + 5, t + 2 }); }
        SHAPE(K, { c - 80, 112 }, { c + 80, 112 }, { c + 66, 206 }, { c - 66, 206 }); SHAPE(WH, { c - 75, 116 }, { c + 75, 116 }, { c + 62, 201 }, { c - 62, 201 });
        for (int i = 0; i < 6; i++) { float a = c - 72 + (float)i * 24; bar(a, 120, a + 14, 198, 3.4f, K); bar(a + 28, 120, a + 14, 198, 3.4f, K); }
        oval(c, 208, 68, 14, K); oval(c, 112, 82, 24, K); oval(c, 110, 76, 19, WH); oval(c, 110, 30, 7, LT);
        bar(c - 100, 30, c - 26, 98, 7, K); disc(c - 24, 100, 9, K); bar(c + 104, 40, c + 30, 90, 7, K); disc(c + 26, 92, 9, K);
        break;
    case ST_PIC_CARAVAN:
        sky(WH); sun(c - 52, 62, 26, 18, K); disc(c - 52, 62, 21, WH); hills(140, 18, 4, LT); hills(182, 12, 2, K);
        for (int i = 0; i < 3; i++) {
            float x = c - 66 + (float)i * 72, y = 178;
            SHAPE(K, { x - 24, y - 26 }, { x - 14, y - 34 }, { x - 5, y - 48 }, { x + 6, y - 34 }, { x + 18, y - 30 }, { x + 28, y - 52 }, { x + 42, y - 52 }, { x + 42, y - 45 }, { x + 34, y - 44 }, { x + 24, y - 18 }, { x + 18, y - 14 }, { x - 20, y - 12 });
            for (int l = 0; l < 4; l++) { static const int8_t at[4] = { -20, -12, 12, 20 }; box(x + (float)at[l], y - 18, 3.4f, 24, K); }
            box(x - 17, y - 40, 11, 14, K); box(x - 16, y - 38, 9, 3, WH); box(x + 2, y - 40, 10, 12, K);
            bar(x - 24, y - 26, x - 30, y - 10, 2, K);
        }
        break;
    case ST_PIC_TENT:
        sky(K); stars(24, 90); hills(206, 4, 1, DK);
        for (int i = 0; i < 8; i++) { float a = c - 84 + (float)i * 21, t = c - 6 + (float)i * 1.6f; int g = i & 1 ? K : WH; SHAPE(g, { t, 40 }, { t + 1.6f, 40 }, { a + 21, 124 }, { a, 124 }); SHAPE(i & 1 ? DK : WH, { a + 3, 124 }, { a + 20, 124 }, { a + 20, 208 }, { a + 3, 208 }); }
        for (int i = 0; i < 8; i++) disc(c - 73.5f + (float)i * 21, 124, 10.5f, i & 1 ? DK : WH);
        SHAPE(K, { c - 24, 208 }, { c, 140 }, { c + 24, 208 }); box(c - 1.5f, 14, 3, 28, WH); SHAPE(WH, { c, 14 }, { c + 28, 22 }, { c, 30 });
        for (int i = 0; i < 9; i++) { disc(c - 116 + (float)i * 13, 66 + wave(i * 14) * 14, 2.6f, WH); disc(c + 116 - (float)i * 13, 66 + wave(i * 14) * 14, 2.6f, WH); }
        person(c - 100, 220, 34, WH); person(c - 84, 220, 22, WH); person(c + 98, 220, 32, WH);
        break;
    case ST_PIC_FIRE:
        sky(K); smoke(c - 40, 70, 24, 5, 14, -16, DK); smoke(c + 50, 74, 22, 5, 14, -16, DK);
        flame(c - 66, 168, 112, WH, MD); flame(c + 4, 164, 138, WH, MD); flame(c + 74, 168, 104, WH, MD);
        house(c - 92, 208, 48, 46, K, WH); house(c - 28, 208, 56, 58, K, WH); house(c + 46, 208, 48, 42, K, WH); box(0, 206, W, 20, DK); person(c - 34, 222, 24, K); person(c + 34, 222, 24, K);
        for (int i = 0; i < 18; i++) disc(c - 110 + dice(i, 91) * 220, dice(i, 92) * 110, 1.7f, WH);
        break;
    case ST_PIC_BEAST:
        sky(LT); disc(c + 80, 44, 20, WH); sea(118, WH, K); SHAPE(LT, { 0, H }, { 0, 176 }, { W * 0.4f, 160 }, { W, 178 }, { W, H });
        SHAPE(K, { c - 104, 176 }, { c - 96, 128 }, { c - 58, 104 }, { c, 104 }, { c + 48, 126 }, { c + 82, 132 }, { c + 96, 100 }, { c + 116, 92 }, { c + 110, 116 }, { c + 122, 132 }, { c + 96, 140 }, { c + 60, 172 }, { c, 186 }, { c - 70, 186 });
        SHAPE(WH, { c - 100, 172 }, { c - 60, 160 }, { c - 10, 164 }, { c + 22, 172 }, { c - 6, 182 }, { c - 70, 182 }); for (int i = 0; i < 5; i++) bar(c - 86 + (float)i * 16, 178, c - 70 + (float)i * 18, 166, 1.8f, K);
        disc(c - 66, 142, 5, WH); disc(c - 66, 142, 2, K); SHAPE(DK, { c - 14, 168 }, { c + 10, 168 }, { c + 2, 200 }, { c - 18, 200 });
        for (int i = 0; i < 4; i++) { static const int16_t at[4] = { -40, -22, 40, 58 }; person(c + at[i], 212, 24, K); } bar(c - 34, 196, c - 28, 176, 1.8f, K);
        break;
    case ST_PIC_CROWN:
        sky(K); for (int i = 0; i < 24; i++) bar(c, 100, c + wave(i * 256 / 24 + 64) * 220, 100 + wave(i * 256 / 24) * 220, i & 1 ? 2 : 5, DK);
        disc(c, 100, 76, K); crown(c, 138, 112, WH, K);
        SHAPE(MD, { c - 82, 166 }, { c + 82, 166 }, { c + 92, 200 }, { c - 92, 200 }); SHAPE(WH, { c - 80, 160 }, { c + 80, 160 }, { c + 88, 180 }, { c - 88, 180 }); box(0, 200, W, 26, DK); disc(c - 90, 182, 5, WH); disc(c + 90, 182, 5, WH);
        break;
    case ST_PIC_BALLOT:
        sky(LT); town(c, 170, 1.1f, era, WH, -1); box(0, 168, W, 60, K);
        SHAPE(K, { c - 64, 106 }, { c + 64, 106 }, { c + 64, 204 }, { c - 64, 204 }); SHAPE(WH, { c - 59, 124 }, { c + 59, 124 }, { c + 59, 199 }, { c - 59, 199 }); SHAPE(MD, { c - 70, 122 }, { c - 54, 98 }, { c + 54, 98 }, { c + 70, 122 }); box(c - 70, 121, 140, 5, K); box(c - 30, 106, 60, 7, K);
        SHAPE(K, { c - 28, 110 }, { c - 18, 28 }, { c + 34, 34 }, { c + 26, 110 }); SHAPE(WH, { c - 24, 109 }, { c - 14, 32 }, { c + 30, 37 }, { c + 22, 109 }); bar(c - 6, 66, c + 4, 78, 5, K); bar(c + 3, 78, c + 20, 50, 5, K);
        star(c, 162, 24, K);
        break;
    case ST_PIC_CRADLE:
        sky(K); stars(36, 200); disc(c, 214, 104, WH); disc(c, 214, 100, DK); box(0, 200, W, 26, WH);
        ring(c, 160, 58, 6, WH); box(c - 62, 96, 124, 66, DK); disc(c, 120, 6, WH);
        SHAPE(WH, { c - 54, 150 }, { c + 54, 150 }, { c + 40, 190 }, { c - 40, 190 }); SHAPE(K, { c - 46, 157 }, { c + 46, 157 }, { c + 35, 184 }, { c - 35, 184 }); for (int i = -2; i <= 2; i++) box(c + (float)i * 15 - 2, 156, 4, 30, WH);
        disc(c - 24, 144, 12, WH); disc(c - 28, 143, 1.8f, K); disc(c - 20, 143, 1.8f, K); SHAPE(MD, { c - 12, 150 }, { c - 8, 136 }, { c + 34, 138 }, { c + 48, 150 }); star(c + 30, 62, 20, WH); star(c - 50, 50, 12, WH);
        break;
    case ST_PIC_SUNRISE:
        sky(WH); sun(c, 138, 46, 30, K); disc(c, 138, 40, WH); hills(150, 10, 3, LT); town(c - (W > 400 ? 170 : 56), 176, 0.75f, era, K, WH); town(c + (W > 400 ? 170 : 62), 178, 0.6f, era, K, WH); hills(182, 7, 1, K);
        for (int i = 0; i < 5 * W / 250; i++) { float x = 20 + dice(i, 95) * (W - 40), y = 26 + dice(i, 96) * 50; bar(x - 8, y - 4, x, y, 2, K); bar(x, y, x + 8, y - 4, 2, K); }
        person(c - 12, 192, 34, K); person(c + 12, 192, 32, K); person(c + 1, 192, 20, K);
        break;
    case ST_PIC_RUIN:
        sky(DK); disc(c + 60, 62, 36, MD); hills(180, 8, 2, K);
        column(c - 78, 190, 120, WH, K); SHAPE(DK, { c - 90, 74 }, { c - 66, 60 }, { c - 66, 82 }, { c - 74, 76 }, { c - 80, 90 }); column(c - 34, 192, 60, WH, K); SHAPE(K, { c - 44, 130 }, { c - 24, 130 }, { c - 24, 144 }, { c - 34, 136 }); column(c + 86, 190, 88, WH, K); SHAPE(DK, { c + 74, 98 }, { c + 98, 98 }, { c + 98, 116 }, { c + 84, 108 });
        crown(c + 22, 198, 58, WH, K); SHAPE(K, { c + 26, 160 }, { c + 34, 160 }, { c + 26, 178 }, { c + 34, 186 }, { c + 24, 200 }, { c + 20, 186 }, { c + 28, 180 });
        SHAPE(K, { c - 92, 72 }, { c - 86, 58 }, { c - 74, 54 }, { c - 66, 60 }, { c - 60, 60 }, { c - 68, 64 }, { c - 74, 72 }); bar(c - 98, 78, c - 88, 68, 4, K);
        break;
    case ST_PIC_LETTER:
        sky(DK); SHAPE(K, { c - 80, 34 }, { c + 72, 20 }, { c + 90, 178 }, { c - 64, 196 }); SHAPE(WH, { c - 76, 38 }, { c + 69, 25 }, { c + 85, 174 }, { c - 60, 191 });
        for (int i = 0; i < 7; i++) bar(c - 58 + (float)i * 1.7f, 62 + (float)i * 16, c + (i == 6 ? 0 : 52) + (float)i * 1.7f, 52 + (float)i * 16 + (i == 6 ? 5 : 0), 2.6f, K);
        disc(c + 54, 158, 18, K); disc(c + 54, 158, 13, MD); star(c + 54, 158, 11, K);
        SHAPE(K, { c + 112, 30 }, { c + 86, 60 }, { c + 46, 128 }, { c + 40, 144 }, { c + 54, 134 }, { c + 100, 74 }); SHAPE(WH, { c + 107, 38 }, { c + 86, 66 }, { c + 54, 122 }, { c + 94, 76 }); bar(c + 106, 40, c + 48, 132, 1.8f, K);
        break;
    case ST_PIC_DOME:
        sky(K); stars(40, 140); disc(c - 74, 50, 26, WH); disc(c - 82, 44, 8, MD); disc(c - 66, 58, 6, MD); disc(c - 66, 42, 4, MD); hills(156, 12, 4, DK); hills(188, 6, 2, WH);
        for (int i = 0; i < 3; i++) { float x = c - 52 + (float)i * 66, r = i == 1 ? 46 : 28; oval(x, 188, r + 3, r + 3, WH); oval(x, 188, r, r, K); for (int k = -1; k <= 1; k++) bar(x + (float)k * r * 0.5f, 188 - r * 0.86f, x + (float)k * r * 0.62f, 188, 1.6f, DK); if (i == 1) { tree(x - 14, 188, 26, WH); tree(x + 16, 188, 32, WH); person(x, 188, 16, WH); } else for (int k = 0; k < 3; k++) box(x - 14 + (float)k * 11, 172, 6, 8, WH); }
        box(0, 188, W, 40, WH); for (int i = 0; i < 7 * W / 250; i++) oval(dice(i, 101) * W, 200 + dice(i, 102) * 22, 9 + dice(i, 103) * 8, 3.4f, MD); box(c - 118, 166, 2, 24, WH); SHAPE(WH, { c - 118, 166 }, { c - 98, 171 }, { c - 118, 178 });
        break;
    case ST_PIC_TREE:
        sky(LT); disc(c, 96, 86, WH); hills(190, 10, 3, K); SHAPE(K, { c - 24, 200 }, { c - 10, 160 }, { c - 12, 110 }, { c + 12, 110 }, { c + 11, 160 }, { c + 26, 200 }); bar(c, 130, c - 44, 92, 7, K); bar(c, 124, c + 46, 84, 7, K);
        { static const int8_t at[8][3] = { { 0, -56, 40 }, { -44, -34, 34 }, { 46, -36, 34 }, { -70, -4, 24 }, { 72, -8, 24 }, { -22, -14, 28 }, { 24, -12, 28 }, { 0, -86, 26 } };
          for (int i = 0; i < 8; i++) disc(c + at[i][0], 118 + at[i][1], at[i][2], K);
          for (int i = 0; i < 8; i++) { ring(c + at[i][0] - 3, 114 + at[i][1], (float)at[i][2] * 0.66f, 2, WH); } }
        for (int i = 0; i < 12; i++) disc(c - 80 + dice(i, 105) * 160, 40 + dice(i, 106) * 84, 4, WH);
        person(c - 58, 206, 26, WH); person(c + 54, 208, 20, WH);
        break;
    case ST_PIC_TOWER:
        sky(K); stars(30, 160); moon(c - 72, 48, 22, K); SHAPE(DK, { c + 6, 58 }, { W + 10, 8 }, { W + 10, 84 }); SHAPE(DK, { c - 6, 58 }, { -10, 84 }, { -10, 120 }); hills(190, 12, 2, DK); sea(202, K, WH);
        SHAPE(WH, { c - 26, 200 }, { c - 14, 74 }, { c + 14, 74 }, { c + 26, 200 }); for (int i = 0; i < 3; i++) SHAPE(K, { c - 17 - (float)i * 3.4f, 100 + (float)i * 34 }, { c + 17 + (float)i * 3.2f, 100 + (float)i * 34 }, { c + 18.6f + (float)i * 3.4f, 117 + (float)i * 34 }, { c - 18.6f - (float)i * 3.4f, 117 + (float)i * 34 });
        box(c - 22, 70, 44, 6, WH); box(c - 12, 46, 24, 25, WH); box(c - 8, 50, 16, 16, K); disc(c, 58, 6, WH); SHAPE(WH, { c - 18, 47 }, { c, 24 }, { c + 18, 47 });
        break;
    case ST_PIC_TABLE:                                   // three swords on one table, around our crown
        sky(K); disc(c, 112, 100, DK); disc(c, 112, 92, LT); ring(c, 112, 84, 2, K);
        for (int i = 0; i < 3; i++) {
            float a = wave(i * 85 + 64), b = -wave(i * 85), x = c + a * 84, y = 112 + b * 84, u = c + a * 36, v = 112 + b * 36;
            bar(x, y, u, v, 9, K); bar(x, y, u, v, 5, WH);
            bar(x - b * 13, y + a * 13, x + b * 13, y - a * 13, 7, K); bar(x, y, x + a * 24, y + b * 24, 7, K); disc(x + a * 26, y + b * 26, 6, K);
        }
        crown(c, 128, 44, K, K);
        break;
    case ST_PIC_GATE:                                    // a city that keeps its gates shut
        sky(DK); moon(c + 78, 40, 18, DK); box(0, 92, W, 140, LT); box(0, 90, W, 4, K);
        for (float x = -4; x < W; x += 30) { box(x, 74, 18, 18, LT); box(x, 72, 18, 3, K); box(x - 2, 74, 2, 18, K); box(x + 18, 74, 2, 18, K); }
        for (int r = 0; r < 6; r++) for (float x = (float)(r & 1) * 18 - 6; x < W; x += 36) { box(x, 108 + (float)r * 19, 22, 1.8f, K); }
        disc(c, 128, 56, K); box(c - 56, 128, 112, 100, K); disc(c, 128, 49, MD); box(c - 49, 128, 98, 100, MD);
        for (int i = -3; i <= 3; i++) box(c + (float)i * 15 - 1, 80, 2, 150, K);
        box(c - 60, 140, 120, 11, K); box(c - 58, 142, 116, 7, WH); box(c - 60, 176, 120, 11, K); box(c - 58, 178, 116, 7, WH);
        box(c - 16, 152, 32, 22, K); box(c - 13, 154, 26, 18, WH); bar(c - 8, 157, c + 8, 169, 3, K); bar(c + 8, 157, c - 8, 169, 3, K);
        box(0, 214, W, 14, K);
        break;
    case ST_PIC_WHEAT:
        sky(WH); sun(c, 74, 40, 22, K); disc(c, 74, 34, LT); hills(150, 10, 5, MD);
        for (int i = 0; (float)i * 21 < W + 20; i++) {
            float x = (float)i * 21 - 4, h = 84 + dice(i, 121) * 34, lean = dice(i, 122) * 16 - 8, y = 228 - h;
            bar(x, 230, x + lean, y, 2.6f, K);
            for (int k = 0; k < 5; k++) { float gy = y + (float)k * 9, gx = x + lean * (1 - (float)k * 9 / h); oval(gx - 5, gy, 4.6f, 6, K); oval(gx + 5, gy, 4.6f, 6, K); }
            oval(x + lean, y - 8, 4, 8, K);
        }
        break;
    case ST_PIC_COLUMNS:                                 // old walls in the hills, one traveller in front
        sky(LT); disc(c + 66, 52, 26, WH); hills(140, 26, 5, MD); hills(166, 10, 2, WH);
        for (int i = 0; i < 6; i++) { static const uint8_t h[6] = { 96, 60, 112, 34, 104, 72 }; float x = c - 92 + (float)i * 34, t = (float)h[i]; box(x - 10, 184 - t, 20, t, K); box(x - 7, 184 - t + 3, 14, t - 6, WH); for (int k = -1; k <= 1; k++) box(x + (float)k * 4 - 0.8f, 184 - t + 6, 1.6f, t - 12, K); box(x - 13, 178, 26, 8, K); if (i % 2 == 0) box(x - 13, 178 - t, 26, 8, K); }
        SHAPE(K, { c - 104, 80 }, { c - 14, 64 }, { c - 14, 54 }, { c - 104, 70 }); SHAPE(K, { 0, 188 }, { W, 180 }, { W, H }, { 0, H }); person(c + 14, 214, 40, WH); bar(c + 24, 212, c + 28, 172, 2, WH);
        break;
    case ST_PIC_WRECK:
        sky(K); stars(20, 80); moon(c - 84, 38, 18, K); hills(170, 14, 3, DK);
        SHAPE(WH, { c - 80, 196 }, { c - 66, 142 }, { c - 10, 86 }, { c + 66, 46 }, { c + 100, 44 }, { c + 96, 74 }, { c + 60, 128 }, { c + 10, 196 });
        SHAPE(K, { c - 74, 196 }, { c - 61, 146 }, { c - 8, 92 }, { c + 66, 52 }, { c + 94, 50 }, { c + 90, 72 }, { c + 55, 125 }, { c + 4, 196 });
        SHAPE(MD, { c - 60, 196 }, { c - 50, 152 }, { c, 100 }, { c + 60, 66 }, { c + 30, 110 }, { c - 20, 196 });
        for (int i = 0; i < 5; i++) { disc(c - 34 + (float)i * 22, 142 - (float)i * 17, 6, K); disc(c - 34 + (float)i * 22, 142 - (float)i * 17, 4, i == 1 ? WH : DK); }
        bar(c - 30, 118, c + 26, 178, 2, K); bar(c + 8, 86, c + 58, 128, 2, K);
        SHAPE(WH, { 0, 188 }, { c - 60, 176 }, { c, 190 }, { c + 60, 180 }, { W, 192 }, { W, H }, { 0, H }); person(c - 92, 212, 30, K); for (int i = 0; i < 6; i++) oval(c - 80 + (float)i * 13, 210 - (float)i * 2.4f, 2.6f, 1.4f, K);
        break;
    case ST_PIC_LIGHT:
        sky(K); stars(12, 60);
        for (int i = 0; i < 24; i += 1) { float a = (float)i * 256 / 24, r = i & 1 ? 88 : 108; bar(c + wave((int)a + 64) * 54, 88 + wave((int)a) * 54, c + wave((int)a + 64) * r, 88 + wave((int)a) * r, 2.4f, i & 1 ? MD : WH); }
        disc(c, 88, 46, DK); disc(c, 88, 38, MD); disc(c, 88, 28, WH);
        hills(196, 7, 4, DK); for (int i = 0; i < 7; i++) if (i != 3) { float x = c - 105 + (float)i * 35; SHAPE(K, { x - 17, 212 }, { x, 124 + dice(i, 91) * 26 }, { x + 17, 212 }); } box(0, 210, W, 20, K);
        person(c, 214, 40, WH);
        break;
    case ST_PIC_MARCH:                                   // a long line of soldiers winds towards the hills
        sky(LT); sun(c + 64, 60, 26, 16, WH); hills(128, 22, 3, MD); hills(156, 10, 6, WH); box(0, 168, W, 60, WH);
        SHAPE(LT, { c - 100, H }, { c + 10, 166 }, { c + 30, 166 }, { c + 40, H });
        for (int i = 7; i >= 0; i--) { float u = (float)i / 7, x = c + 24 - u * u * 96, y = 172 + u * 46, h = 16 + u * 44; person(x, y, h, K); bar(x + h * 0.22f, y - h * 0.2f, x + h * 0.3f, y - h * 1.35f, 1 + u * 2, K); }
        bar(c - 30, 218, c - 30, 92, 4, K); SHAPE(K, { c - 28, 92 }, { c + 34, 100 }, { c + 22, 114 }, { c + 34, 130 }, { c - 28, 126 }); disc(c - 8, 110, 7, WH);
        break;
    case ST_PIC_SIEGE:                                   // tents in front of a wall
        sky(DK); stars(18, 60); moon(c + 78, 38, 18, DK); town(c, 118, 0.7f, era, K, WH);
        box(c - 96, 112, 192, 48, MD); for (int i = 0; i < 9; i++) box(c - 96 + (float)i * 22.5f, 102, 13, 12, MD); box(c - 14, 126, 28, 34, K);
        box(0, 158, W, 70, WH);
        for (int i = 0; i < 5; i++) { float x = c - 92 + (float)i * 46, y = i & 1 ? 184 : 200; SHAPE(K, { x - 24, y }, { x, y - 36 }, { x + 24, y }); SHAPE(WH, { x - 5, y }, { x, y - 18 }, { x + 5, y }); bar(x, y - 34, x, y - 48, 2, K); SHAPE(K, { x, y - 48 }, { x + 12, y - 44 }, { x, y - 40 }); }
        flame(c - 22, 216, 22, K, WH); flame(c + 70, 214, 18, K, WH);
        break;
    case ST_PIC_CONQUEST:                                // a new flag over the roofs
        sky(LT); smoke(c - 70, 120, 14, 5, 4, -16, MD); hills(150, 10, 4, MD); town(c - 34, 198, 0.8f, era, DK, -1); town(c + 70, 198, 0.6f, era, DK, -1);
        box(0, 196, W, 32, K); box(c + 6, 84, 34, 114, K); for (int i = 0; i < 3; i++) box(c + 2 + (float)i * 15, 74, 11, 12, K); box(c + 18, 110, 9, 18, WH);
        bar(c + 23, 78, c + 23, 14, 4, K); SHAPE(K, { c + 25, 14 }, { c + 86, 22 }, { c + 72, 36 }, { c + 86, 54 }, { c + 25, 48 }); disc(c + 48, 33, 8, WH);
        person(c - 66, 220, 34, WH); person(c - 46, 220, 28, WH); person(c + 78, 220, 32, WH);
        break;
    case ST_PIC_CAMP:
        sky(K); stars(34, 110); moon(c + 82, 40, 20, K); hills(150, 22, 6, DK); hills(196, 5, 1, K);
        SHAPE(WH, { c - 102, 196 }, { c - 62, 112 }, { c - 22, 196 }); SHAPE(MD, { c - 62, 112 }, { c - 22, 196 }, { c - 40, 196 }); SHAPE(K, { c - 74, 196 }, { c - 62, 140 }, { c - 50, 196 });
        oval(c + 30, 200, 60, 11, DK); bar(c + 10, 202, c + 50, 192, 6, WH); bar(c + 10, 192, c + 50, 202, 6, WH); flame(c + 30, 196, 52, WH, K); smoke(c + 32, 132, 6, 6, 5, -14, DK);
        person(c + 82, 212, 44, WH); person(c - 8, 214, 36, MD);
        break;
    case ST_PIC_BRIDGE:
        sky(LT); disc(c, 46, 24, WH); hills(120, 20, 2, MD); SHAPE(K, { 0, 104 }, { c - 70, 100 }, { c - 60, 134 }, { c - 74, 176 }, { c - 54, H }, { 0, H }); SHAPE(K, { W, 92 }, { c + 72, 98 }, { c + 60, 136 }, { c + 76, 180 }, { c + 52, H }, { W, H }); 
        for (int i = 0; i < 16; i++) { float u = (float)i / 15, x = c - 72 + u * 146, y = 101 + (1 - (2 * u - 1) * (2 * u - 1)) * 30, u1 = (float)(i + 1) / 15, x1 = c - 72 + u1 * 146, y1 = 101 + (1 - (2 * u1 - 1) * (2 * u1 - 1)) * 30; if (i < 15) { bar(x, y, x1, y1, 2, K); bar(x, y - 22, x1, y1 - 22, 1.8f, K); } if (i % 3 == 0) bar(x, y - 22, x, y, 1.4f, K); if (i % 2 == 0 && i != 8) box(x - 4, y - 1, 8, 5, K); }
        box(c - 75, 66, 5, 38, K); box(c + 72, 62, 5, 38, K); person(c - 30, 123, 34, K);
        for (int i = 0; i < 5; i++) bar(c - 34 + (float)i * 15, 200 + (float)(i & 1) * 8, c - 22 + (float)i * 15, 203 + (float)(i & 1) * 8, 2, WH);
        break;
    case ST_PIC_DOOR:
        sky(DK); for (int j = 0; j < 8; j++) for (int i = -5; i < 6; i++) box(c + (float)i * 30 + (float)(j & 1) * 15 - 14, (float)j * 28 + 2, 28, 26, (i + j * 3) % 5 ? MD : LT);
        SHAPE(K, { c - 58, H }, { c - 58, 80 }, { c - 42, 40 }, { c, 20 }, { c + 42, 40 }, { c + 58, 80 }, { c + 58, H }); SHAPE(DK, { c - 48, H }, { c - 48, 84 }, { c - 35, 50 }, { c, 32 }, { c + 35, 50 }, { c + 48, 84 }, { c + 48, H });
        SHAPE(WH, { c - 7, H }, { c - 4, 34 }, { c + 4, 34 }, { c + 7, H }); SHAPE(WH, { c - 7, H }, { c - 30, H }, { c - 7, 200 }); SHAPE(WH, { c + 7, H }, { c + 30, H }, { c + 7, 200 });
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) { float x = c + (float)s * 28, y = 90 + (float)i * 38; disc(x, y, 7, i == 1 && s > 0 ? WH : K); for (int k = -2; k <= 2; k++) bar(x, y, x + (float)k * 4.4f, y - 14 + (float)(k * k), 3, i == 1 && s > 0 ? WH : K); }
        person(c + 74, H, 58, K);
        break;
    case ST_PIC_CAVE:
        sky(K); SHAPE(DK, { c - 90, 0 }, { c + 90, 0 }, { c + 70, 90 }, { c + 100, H }, { c - 100, H }, { c - 70, 96 }); SHAPE(MD, { c - 60, 30 }, { c - 20, 12 }, { c + 40, 20 }, { c + 62, 70 }, { c + 50, 160 }, { c - 50, 160 }, { c - 64, 80 }); SHAPE(LT, { c - 34, 56 }, { c, 36 }, { c + 34, 60 }, { c + 28, 150 }, { c - 30, 150 });
        for (int i = 0; i < 7; i++) { float x = c - 96 + (float)i * 32, l = 26 + dice(i, 95) * 40; SHAPE(K, { x - 10, 0 }, { x + 10, 0 }, { x, l }); }
        for (int i = 0; i < 6; i++) box(c - 34 - (float)i * 9, 146 + (float)i * 9, 68 + (float)i * 18, 5, WH);
        oval(c, 214, 104, 16, K); for (int i = 0; i < 3; i++) ring(c + 30, 214, 12 + (float)i * 9, 1.6f, WH); person(c - 6, 148, 40, K); disc(c + 8, 124, 4, WH);
        break;
    case ST_PIC_DECK:                                    // looking out, at the wheel
        sky(K); stars(40, 130); SHAPE(DK, { 0, 0 }, { W, 0 }, { W, 24 }, { 0, 24 }); disc(c + 58, 70, 22, MD); disc(c + 52, 64, 17, LT);
        box(c - 40, 20, 5, 130, DK); box(c + 24, 20, 5, 130, DK); SHAPE(DK, { 0, 150 }, { W, 150 }, { W, H }, { 0, H }); box(0, 148, W, 4, WH);
        for (int i = 0; i < 8; i++) { float x = c - 108 + (float)i * 31; if (x > c - 40 && x < c + 40) continue; disc(x, 178, 10, WH); disc(x, 178, 8, K); bar(x, 178, x + wave(i * 37) * 7, 178 - 6, 1.8f, WH); box(x - 9, 198, 18, 4, i & 1 ? WH : MD); }
        ring(c, 180, 40, 8, WH); for (int i = 0; i < 8; i++) bar(c, 180, c + wave(i * 32 + 64) * 50, 180 + wave(i * 32) * 50, 4, WH); disc(c, 180, 9, WH);
        person(c, H + 8, 92, K); 
        break;
    case ST_PIC_LANDING:
        sky(K); stars(30, 90); disc(c - 74, 44, 26, LT); disc(c - 66, 38, 24, MD);
        if (era == BE_ERA_DRAGONS) dragon(c + 6, 96, 1.0f, WH); else if (era == BE_ERA_SAIL) { sea(150, DK, WH); ship(c + 4, 164, 0.95f, WH, MD); }
        else { rocket(c + 10, 128, 0.82f, WH, K); flame(c + 10, 132, -46, WH, K); bar(c - 4, 122, c - 20, 142, 3, WH); bar(c + 24, 122, c + 40, 142, 3, WH); }
        for (int i = 0; i < 9; i++) { float x = c - 118 + (float)i * 29, h = 20 + dice(i, 97) * 32; SHAPE(i & 1 ? MD : WH, { x - 18, 214 }, { x - 8, 214 - h }, { x + 6, 214 - h * 0.8f }, { x + 20, 214 }); } box(0, 210, W, 20, WH);
        break;
    case ST_PIC_ROCKS:
        sky(K); stars(36, H);
        for (int i = 0; i < 9; i++) {
            static const int16_t at[9][3] = { { -78, 60, 38 }, { 70, 48, 28 }, { 84, 150, 42 }, { -60, 172, 30 }, { 2, 34, 13 }, { -8, 200, 16 }, { 30, 96, 11 }, { -108, 122, 14 }, { 112, 90, 12 } };
            float x = c + at[i][0], y = at[i][1], r = at[i][2]; pt p[10], q[10];
            for (int k = 0; k < 10; k++) { float d = r * (0.78f + dice(i * 11, k) * 0.34f), a = wave(k * 26 + 64), b = wave(k * 26); p[k] = (pt){ x + a * d, y + b * d }; q[k] = (pt){ x - r * 0.12f + a * d * 0.72f, y - r * 0.14f + b * d * 0.72f }; }
            shape(p, 10, MD); shape(q, 10, LT); disc(x + r * 0.2f, y + r * 0.1f, r * 0.17f, DK); disc(x - r * 0.3f, y - r * 0.2f, r * 0.12f, DK); if (i % 4 == 0) star(x - r * 0.2f, y + r * 0.35f, r * 0.42f, WH);
        }
        if (era == BE_ERA_DRAGONS) dragon(c - 4, 122, 0.36f, WH); else if (era == BE_ERA_SAIL) ship(c - 4, 136, 0.36f, WH, WH); else rocket(c - 4, 142, 0.34f, WH, K);
        break;
    case ST_PIC_ICE:
        sky(K); stars(24, 90); disc(c + 62, 58, 44, MD); for (int i = 0; i < 4; i++) box(c + 62 - 42, 38 + (float)i * 12, 84, 3, DK); ring(c + 62, 58, 60, 20, K); disc(c - 80, 40, 7, WH);
        SHAPE(LT, { 0, 124 }, { c - 80, 96 }, { c - 50, 116 }, { c - 14, 84 }, { c + 20, 118 }, { c + 70, 100 }, { W, 126 }, { W, 150 }, { 0, 150 }); box(0, 138, W, 90, WH);
        SHAPE(DK, { c - 96, 196 }, { c - 60, 176 }, { c - 4, 172 }, { c + 48, 182 }, { c + 78, 172 }, { c + 100, 160 }, { c + 92, 186 }, { c + 104, 208 }, { c + 74, 194 }, { c + 30, 206 }, { c - 40, 208 }); disc(c - 70, 190, 3, WH);
        bar(c - 110, 150, c - 60, 160, 1.8f, K); bar(c - 60, 160, c - 40, 152, 1.8f, K); bar(c - 40, 152, c + 20, 166, 1.8f, K); bar(c + 20, 166, c + 60, 154, 1.8f, K); person(c + 4, 158, 32, K); person(c + 24, 156, 28, K);
        break;
    case ST_PIC_SILENT:
        sky(DK); for (int i = 0; i < 50; i++) disc(dice(i, 31) * W, dice(i, 32) * H, 1.1f, WH);
        SHAPE(WH, { -4, 150 }, { c - 70, 92 }, { c + 20, 62 }, { W + 4, 52 }, { W + 4, 122 }, { c + 40, 146 }, { c - 40, 168 }); SHAPE(K, { -4, 148 }, { c - 69, 95 }, { c + 21, 65 }, { W + 4, 55 }, { W + 4, 119 }, { c + 39, 143 }, { c - 40, 165 });
        for (int i = 0; i < 4; i++) { float x = c - 30 + (float)i * 34; SHAPE(DK, { x, 80 - (float)i * 5 }, { x + 10, 77 - (float)i * 5 }, { x + 16, 140 - (float)i * 4 }, { x + 8, 143 - (float)i * 4 }); }
        SHAPE(K, { c + 30, 66 }, { c + 44, 24 }, { c + 60, 58 }); SHAPE(K, { c + 10, 146 }, { c + 30, 186 }, { c + 40, 138 });
        disc(c - 34, 122, 7, WH); SHAPE(LT, { c - 34, 122 }, { c - 96, 206 }, { c - 74, 214 }); disc(c - 34, 122, 5, WH);
        if (era == BE_ERA_DRAGONS) dragon(c - 82, 206, 0.24f, WH); else if (era == BE_ERA_SAIL) ship(c - 84, 214, 0.26f, WH, WH); else rocket(c - 84, 216, 0.26f, WH, K);
        break;
    case ST_PIC_THRONE:                                  // an empty chair, and light from a high window
        sky(DK); for (int s = -1; s <= 1; s += 2) { float x = c + (float)s * 92; column(x, 196, 170, MD, K); box(x - 15, 20, 30, 8, MD); }
        SHAPE(MD, { c - 34, 0 }, { c + 34, 0 }, { c + 82, 200 }, { c - 82, 200 }); SHAPE(LT, { c - 18, 0 }, { c + 18, 0 }, { c + 48, 200 }, { c - 48, 200 });
        box(c - 88, 196, 176, 10, WH); box(c - 104, 206, 208, 20, K); box(c - 88, 194, 176, 2.4f, K);
        SHAPE(K, { c - 38, 196 }, { c - 38, 78 }, { c - 26, 50 }, { c, 38 }, { c + 26, 50 }, { c + 38, 78 }, { c + 38, 196 }); SHAPE(MD, { c - 30, 138 }, { c - 30, 82 }, { c - 20, 58 }, { c, 48 }, { c + 20, 58 }, { c + 30, 82 }, { c + 30, 138 });
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) disc(c - 16 + (float)i * 16, 76 + (float)j * 18, 2.4f, K);
        box(c - 50, 130, 14, 66, K); box(c + 36, 130, 14, 66, K); disc(c - 43, 128, 9, K); disc(c + 43, 128, 9, K); box(c - 36, 150, 72, 14, WH); box(c - 32, 168, 64, 26, DK);
        crown(c, 150, 34, WH, K);
        break;
    case ST_PIC_VOLCANO:
        sky(DK); for (int i = 0; i < 8; i++) disc(c - 60 + (float)i * 17 + wave(i * 77) * 8, 30 + wave(i * 50) * 12, 24 - (float)(i & 1) * 5, K);
        for (int i = 0; i < 5; i++) { bar(c + 4, 78, c - 66 + (float)i * 34, 8 + fabsf((float)i - 2) * 16, 4.4f, WH); disc(c - 66 + (float)i * 34, 8 + fabsf((float)i - 2) * 16, 5, WH); }
        SHAPE(K, { 0, 206 }, { c - 86, 170 }, { c - 22, 74 }, { c + 28, 74 }, { c + 92, 172 }, { W, 204 }, { W, H }, { 0, H });
        SHAPE(WH, { c - 18, 76 }, { c + 24, 76 }, { c + 16, 96 }, { c + 30, 132 }, { c + 22, 170 }, { c + 36, 200 }, { c + 14, 200 }, { c + 8, 160 }, { c + 14, 130 }, { c + 2, 100 }, { c - 10, 128 }, { c - 22, 160 }, { c - 34, 168 }, { c - 18, 122 });
        town(c - 74, 212, 0.5f, era, MD, WH); town(c + 82, 212, 0.45f, era, MD, WH); box(0, 211, W, 16, K);
        break;
    case ST_PIC_MOONS:
        sky(K); stars(40, 130); moon(c - 48, 62, 38, K); disc(c + 58, 46, 20, WH); disc(c + 52, 42, 5, LT); disc(c + 64, 54, 4, LT);
        hills(150, 16, 2, DK); hills(184, 8, 5, K); town(c + 10, 190, 0.72f, era, K, WH); box(0, 189, W, 40, K); for (int i = 0; i < 6; i++) box(c - 70 + (float)(i % 3) * 14 - (float)i * 2, 196 + (float)i * 5, 40, 1.8f, WH);
        break;
    case ST_PIC_VOW:                                     // a hand raised over a crowd, under a banner
        sky(LT); sun(c + 10, 60, 40, 18, WH); disc(c + 10, 60, 44, WH); bar(c - 64, 150, c - 64, 12, 4, K); SHAPE(K, { c - 62, 14 }, { c - 6, 24 }, { c - 22, 40 }, { c - 6, 58 }, { c - 62, 52 }); star(c - 42, 34, 11, WH);
        SHAPE(K, { c - 6, 160 }, { c - 4, 116 }, { c + 6, 100 }, { c + 24, 100 }, { c + 34, 116 }, { c + 36, 160 }); disc(c + 15, 84, 14, K); crown(c + 15, 74, 22, WH, K); bar(c + 30, 112, c + 58, 58, 11, K); disc(c + 60, 50, 8, K); for (int i = -2; i <= 2; i++) bar(c + 60, 50, c + 60 + (float)i * 4.4f, 34 + (float)(i * i), 3, K);
        for (int r = 0; r < 3; r++) for (int i = 0; i < 9; i++) { float x = c - 128 + (float)i * 32 + (float)(r & 1) * 16, y = 168 + (float)r * 22; disc(x, y, 11, WH); disc(x, y, 9.4f, r & 1 ? DK : K); SHAPE(r & 1 ? DK : K, { x - 14, y + 26 }, { x - 11, y + 11 }, { x + 11, y + 11 }, { x + 14, y + 26 }); if (r == 0 && i % 3 == 1) { bar(x + 10, y + 12, x + 15, y - 18, 5, K); } }
        break;
    case ST_PIC_STATUE:
        sky(LT); disc(c - 58, 50, 22, WH); hills(170, 10, 3, MD); town(c + 84, 186, 0.6f, era, MD, -1); town(c - 88, 186, 0.5f, era, MD, -1); box(0, 184, W, 44, WH); box(0, 184, W, 2.4f, K);
        box(c - 34, 144, 68, 60, K); box(c - 30, 150, 60, 50, WH); box(c - 40, 200, 80, 9, K); box(c - 38, 140, 76, 8, K); for (int i = 0; i < 3; i++) box(c - 20, 162 + (float)i * 10, i == 2 ? 26 : 40, 3, K);
        SHAPE(K, { c - 26, 140 }, { c - 18, 72 }, { c - 6, 62 }, { c + 10, 62 }, { c + 20, 74 }, { c + 28, 140 }); SHAPE(DK, { c - 4, 140 }, { c, 66 }, { c + 8, 66 }, { c + 18, 78 }, { c + 22, 140 }); disc(c + 2, 46, 14, K); crown(c + 2, 36, 22, K, WH); bar(c + 18, 80, c + 48, 62, 9, K); bar(c + 48, 90, c + 48, 22, 3.4f, K); star(c + 48, 20, 9, K); 
        for (int i = 0; i < 3; i++) { float x = c - 6 + (float)i * 9; bar(x, 33 - (float)(i & 1) * 4, x + 3, 26, 2, K); } person(c - 74, 214, 34, K); person(c - 60, 214, 22, K); disc(c - 26, 140, 5, WH);
        break;
    case ST_PIC_CHILD:                                   // somebody small before a very big door
        sky(MD); for (int j = 0; j < 8; j++) for (int i = -5; i < 6; i++) box(c + (float)i * 34 + (float)(j & 1) * 17 - 16, (float)j * 28 + 2, 32, 26, LT);
        SHAPE(K, { c - 66, 200 }, { c - 66, 60 }, { c - 44, 22 }, { c, 4 }, { c + 44, 22 }, { c + 66, 60 }, { c + 66, 200 }); SHAPE(DK, { c - 58, 200 }, { c - 58, 62 }, { c - 38, 28 }, { c - 3, 13 }, { c - 3, 200 }); SHAPE(DK, { c + 58, 200 }, { c + 58, 62 }, { c + 38, 28 }, { c + 3, 13 }, { c + 3, 200 });
        for (int s = -1; s <= 1; s += 2) { for (int i = 0; i < 3; i++) box(c + (float)s * 32 - 20, 62 + (float)i * 44, 40, 5, K); ring(c + (float)s * 13, 116, 8, 3, WH); }
        box(0, 200, W, 28, WH); box(0, 199, W, 2.4f, K); SHAPE(DK, { c - 8, 214 }, { c + 10, 214 }, { c + 60, H }, { c + 26, H }); disc(c + 1, 168, 9, WH); SHAPE(WH, { c - 13, 218 }, { c - 8, 176 }, { c + 10, 176 }, { c + 15, 218 }); person(c + 1, 216, 48, K); disc(c + 15, 198, 6.5f, K); disc(c + 15, 198, 3, WH);
        break;
    default: sky(LT); break;
    }
}

static void view(int x, int y, int w, int h)         // everything after this is cut to this part of the canvas
{
    s_x0 = p_clamp(x, 0, ST_W); s_y0 = p_clamp(y, 0, ST_H); s_x1 = p_clamp(x + w, 0, ST_W); s_y1 = p_clamp(y + h, 0, ST_H);
}
void st_art(int x, int y, int w, int h, int pic, int era)
{
    st_fill(x, y, w, h, K);
    view(x + 3, y + 3, w - 6, h - 6);
    s_k = (float)(h - 6) / H;
    s_ox = (float)(x + 3); s_oy = (float)(y + 3);
    W = (float)(w - 6) / s_k;
    scene(pic, era);
}

/* ---------------- faces of the rulers ---------------- */
void st_art_ruler(int x, int y, int size, const be_game_t *g, int n)
{
    const be_nation_t *N = &g->nation[n];
    uint32_t h = 2166136261u ^ (uint32_t)n;
    for (const char *c = N->leader; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    h ^= h >> 13;
    int trait = N->leader_trait % 3, hair = (int)(h % 5), beard = (int)(h >> 4 & 3), old = N->leader_age > 52, brow = (int)(h >> 8 & 1);
    int dark = h >> 10 & 1 ? K : DK, tone = old ? LT : dark, era = g->era;
    st_fill(x, y, size, size * 9 / 8, K);
    view(x + 2, y + 2, size - 4, size * 9 / 8 - 4);
    s_k = (float)(size - 4) / 100; s_ox = (float)(x + 2); s_oy = (float)(y + 2);
    W = 100;
    // behind them the pattern of their nation
    box(0, 0, 100, 113, n == 1 ? DK : n == 2 ? LT : MD);
    for (int i = 0; i < 7; i++) {
        if (n == 1) for (int j = 0; j < 7; j++) box((float)i * 16 + (float)(j & 1) * 8 - 4, (float)j * 16, 6, 6, K);
        else if (n == 2) for (int j = 0; j < 7; j++) SHAPE(K, { (float)i * 18 - 4, (float)j * 18 + 10 }, { (float)i * 18 + 1, (float)j * 18 + 1 }, { (float)i * 18 + 6, (float)j * 18 + 10 });
        else bar((float)i * 22 - 20, 113, (float)i * 22 + 20, 0, 4, WH);
    }
    if (hair == 1 || hair == 4) {                    // long hair falls behind the shoulders
        SHAPE(K, { 23, 36 }, { 77, 36 }, { 86, 96 }, { 14, 96 }); SHAPE(tone, { 25, 38 }, { 75, 38 }, { 83, 94 }, { 17, 94 });
    }
    // shoulders and what they wear
    SHAPE(K, { 2, 113 }, { 8, 92 }, { 32, 82 }, { 68, 82 }, { 92, 92 }, { 98, 113 });
    if (trait == 0) {                                // a soldier: plates on the shoulders, medals
        SHAPE(DK, { 40, 113 }, { 38, 86 }, { 62, 86 }, { 60, 113 });
        oval(17, 96, 14, 9, WH); oval(83, 96, 14, 9, WH); oval(17, 97, 11, 6, MD); oval(83, 97, 11, 6, MD);
        for (int i = 0; i < 3; i++) disc(66 + (float)i * 6, 106, 2, WH);
    } else if (trait == 1) {                         // a trader: a wide collar and a chain
        SHAPE(WH, { 32, 84 }, { 50, 104 }, { 26, 108 }, { 16, 92 }); SHAPE(WH, { 68, 84 }, { 50, 104 }, { 74, 108 }, { 84, 92 });
        for (int i = 0; i < 7; i++) disc(32 + (float)i * 6, 100 + wave(i * 21) * 9, 2.4f, i == 3 ? WH : MD);
        disc(50, 111, 5, WH); disc(50, 111, 2.4f, K);
    } else {                                         // a scholar: a robe with a light edge
        SHAPE(MD, { 10, 113 }, { 16, 92 }, { 34, 84 }, { 46, 113 }); SHAPE(MD, { 90, 113 }, { 84, 92 }, { 66, 84 }, { 54, 113 });
        bar(34, 84, 47, 113, 4, WH); bar(66, 84, 53, 113, 4, WH);
    }
    // neck, ears, face
    box(39, 70, 22, 20, K); box(41, 70, 18, 18, LT);
    disc(26, 54, 6, K); disc(26, 54, 4, WH); disc(74, 54, 6, K); disc(74, 54, 4, WH);
    oval(50, 50, 25, 32, K); oval(50, 50, 23, 30, WH);
    SHAPE(LT, { 64, 30 }, { 72, 44 }, { 70, 62 }, { 58, 79 }, { 66, 58 });
    // eyes, brows, nose, mouth
    for (int s = -1; s <= 1; s += 2) {
        float e = 50 + (float)s * 10;
        oval(e, 50, 5.4f, 3.2f, K); oval(e, 50.4f, 4, 2, WH); disc(e + 0.6f, 50.2f, 2, K);
        bar(e - 6, brow ? 43.5f + (float)s * 1.6f : 43, e + 6, brow ? 43.5f - (float)s * 1.6f : 43, 2.6f, old ? DK : K);
        if (old) { bar(e - 5, 56, e + 5, 57, 1, DK); bar(50 + (float)s * 13, 62, 50 + (float)s * 10, 70, 1.2f, DK); }
    }
    bar(50, 50, 47, 62, 1.8f, K); bar(47, 62, 52, 63, 1.8f, K);
    bar(43, 70, 57, h >> 12 & 1 ? 69 : 70.5f, 2.2f, K);
    if (trait == 2 && (h >> 14 & 1)) { ring(40, 50, 8, 1.6f, K); ring(60, 50, 8, 1.6f, K); box(47, 49, 6, 1.8f, K); }
    if (trait == 0 && (h >> 14 & 1)) bar(60, 38, 66, 60, 1.8f, K);           // a scar
    if (hair != 1 && hair != 4 && beard) {
        int bt = tone == LT ? MD : tone;
        SHAPE(bt, { 27, 56 }, { 32, 64 }, { 42, 65 }, { 50, 63 }, { 58, 65 }, { 68, 64 }, { 73, 56 }, { 70, 72 }, { beard == 1 ? 60 : 58, beard == 1 ? 84 : 92 }, { 50, beard == 1 ? 86 : 100 }, { beard == 1 ? 40 : 42, beard == 1 ? 84 : 92 }, { 30, 72 });
        SHAPE(WH, { 43, 68 }, { 57, 68 }, { 55, 73 }, { 45, 73 }); bar(44, 70, 56, 70, 1.8f, K);
    } else if (hair != 1 && hair != 4 && trait == 1) { SHAPE(K, { 50, 65 }, { 38, 69 }, { 34, 66 }, { 42, 64 }); SHAPE(K, { 50, 65 }, { 62, 69 }, { 66, 66 }, { 58, 64 }); }
    // hair
    if (hair != 3) {
        SHAPE(K, { 23, 52 }, { 22, 34 }, { 32, 18 }, { 50, 13 }, { 68, 18 }, { 78, 34 }, { 77, 52 }, { 72, 40 }, { 60, 32 }, { hair == 2 ? 36 : 44, hair == 2 ? 27 : 33 }, { 30, 38 });
        if (tone != K) SHAPE(tone, { 25, 46 }, { 24, 35 }, { 33, 20 }, { 50, 15 }, { 67, 20 }, { 76, 35 }, { 75, 46 }, { 71, 38 }, { 60, 30 }, { hair == 2 ? 37 : 44, hair == 2 ? 25 : 31 }, { 31, 36 });
        if (hair == 0) for (int i = 0; i < 6; i++) disc(28 + (float)i * 9, 22 - wave(i * 25) * 6, 7, tone == LT ? MD : tone);
    }
    // what they wear on the head
    if (era == BE_ERA_SPACE) {
        if (trait == 0) { SHAPE(K, { 20, 32 }, { 18, 18 }, { 50, 6 }, { 82, 18 }, { 80, 32 }); SHAPE(DK, { 24, 26 }, { 23, 20 }, { 50, 10 }, { 77, 20 }, { 76, 26 }); SHAPE(K, { 22, 32 }, { 78, 32 }, { 70, 38 }, { 30, 38 }); star(50, 20, 7, WH); }
        else if (trait == 2) { bar(24, 50, 24, 34, 3, K); disc(24, 54, 5, K); bar(26, 60, 38, 70, 2, K); }      // a headset
    } else if (era == BE_ERA_DRAGONS) {
        if (trait == 0) { SHAPE(K, { 20, 46 }, { 22, 22 }, { 50, 6 }, { 78, 22 }, { 80, 46 }, { 70, 34 }, { 54, 34 }, { 52, 60 }, { 48, 60 }, { 46, 34 }, { 30, 34 }); SHAPE(MD, { 24, 38 }, { 26, 24 }, { 50, 10 }, { 74, 24 }, { 76, 38 }, { 70, 30 }, { 30, 30 }); SHAPE(WH, { 20, 26 }, { 6, 4 }, { 26, 18 }); SHAPE(WH, { 80, 26 }, { 94, 4 }, { 74, 18 }); }
        else if (trait == 1) crown(50, 24, 46, WH, K);
        else { SHAPE(K, { 14, 34 }, { 40, 24 }, { 58, 0 }, { 60, 24 }, { 86, 34 }, { 50, 38 }); SHAPE(DK, { 42, 26 }, { 56, 5 }, { 58, 26 }); star(50, 28, 5, WH); }
    } else if (era == BE_ERA_DEEP) {                      // the ring of a diving helmet, thrown back
        ring(50, 47, 39, 4.5f, K); for (int i = 0; i < 7; i++) { int a = 128 + i * 21; disc(50 + wave(a + 64) * 37, 47 + wave(a) * 37, 3, K); disc(50 + wave(a + 64) * 37, 47 + wave(a) * 37, 1.3f, WH); }
    } else if (era == BE_ERA_SAIL) {
        if (trait == 0) { SHAPE(K, { 6, 34 }, { 22, 14 }, { 50, 4 }, { 78, 14 }, { 94, 34 }, { 50, 26 }); bar(10, 32, 50, 24, 2, WH); bar(90, 32, 50, 24, 2, WH); disc(50, 16, 5, WH); }
        else if (trait == 1) { oval(50, 24, 31, 13, K); oval(46, 18, 26, 12, MD); SHAPE(WH, { 72, 22 }, { 90, 4 }, { 96, 8 }, { 86, 20 }); }
        else { oval(50, 18, 24, 11, K); box(26, 20, 48, 8, K); box(28, 22, 44, 3, WH); }
    } else {
        if (trait == 0) { for (int i = 0; i < 7; i++) SHAPE(K, { 44 + (float)i * 2 - 6, 18 }, { 26 + (float)i * 8, -2 + fabsf((float)i - 3) * 3 }, { 50 + (float)i * 2 - 6, 18 }); }
        else if (trait == 1) { box(22, 28, 56, 11, K); disc(38, 33, 8.5f, K); disc(62, 33, 8.5f, K); disc(38, 33, 6, MD); disc(62, 33, 6, MD); disc(36, 31, 2, WH); disc(60, 31, 2, WH); }
        else { SHAPE(K, { 14, 60 }, { 18, 24 }, { 50, 4 }, { 82, 24 }, { 86, 60 }, { 88, 92 }, { 74, 84 }, { 76, 40 }, { 50, 20 }, { 24, 40 }, { 26, 84 }, { 12, 92 }); SHAPE(DK, { 18, 58 }, { 22, 27 }, { 50, 8 }, { 50, 17 }, { 22, 38 }); }
    }
    view(0, 0, ST_W, ST_H);
}

/* ---------------- which picture ---------------- */
static const uint8_t k_trip[BE_TP_COUNT] = {
    ST_PIC_NONE, ST_PIC_COLUMNS, ST_PIC_WRECK, ST_PIC_LIGHT, ST_PIC_CAMP, ST_PIC_BRIDGE, ST_PIC_BEAST, ST_PIC_STORM, ST_PIC_CAMP, ST_PIC_DOOR, ST_PIC_CAVE, ST_PIC_GEARS, ST_PIC_BOOK,
    ST_PIC_TREE, ST_PIC_SWORDS, ST_PIC_DECK, ST_PIC_LANDING, ST_PIC_ROCKS, ST_PIC_ICE, ST_PIC_SILENT };
int st_art_place_pic(const be_game_t *g, int target) { return k_trip[be_place_pic(target >= BE_FAR ? be_far_kind(target - BE_FAR) : g->ext6.place[target % BE_PLACES].kind) % BE_TP_COUNT]; }
static const uint8_t k_memory[BE_MP_COUNT] = {
    ST_PIC_LETTER, ST_PIC_GATE, ST_PIC_BOOK, ST_PIC_LETTER, ST_PIC_SPY, ST_PIC_CROWD, ST_PIC_STATUE, ST_PIC_LIGHT, ST_PIC_CHILD, ST_PIC_RUIN, ST_PIC_SWORDS, ST_PIC_CRANE, ST_PIC_MASK, ST_PIC_CAMP, ST_PIC_TREE,
    ST_PIC_GEARS, ST_PIC_CARAVAN, ST_PIC_TABLE, ST_PIC_DOVE, ST_PIC_RINGS, ST_PIC_CROWN, ST_PIC_THRONE, ST_PIC_WHEAT, ST_PIC_GOLD, ST_PIC_MOONS };
static const uint8_t k_twist[BE_TW_COUNT] = { ST_PIC_TREE, ST_PIC_MINE, ST_PIC_MOONS, ST_PIC_CROWN, ST_PIC_VOLCANO, ST_PIC_WHEAT, ST_PIC_COLUMNS, ST_PIC_CARAVAN, ST_PIC_TREE, ST_PIC_STORM, ST_PIC_CROWD, ST_PIC_COMET, ST_PIC_TABLE };
int st_art_twist(int k) { return k_twist[p_clamp(k, 0, BE_TW_COUNT - 1)]; }
int st_art_decision(const be_game_t *g)
{
    static const uint8_t of[BE_D_COUNT] = {
        [BE_D_DROUGHT] = ST_PIC_DROUGHT, [BE_D_REFUGEES] = ST_PIC_WALKERS, [BE_D_INVENTOR] = ST_PIC_GEARS, [BE_D_LEAK] = ST_PIC_DOME, [BE_D_TRIBUTE] = ST_PIC_GOLD, [BE_D_PEACE_OFFER] = ST_PIC_DOVE, [BE_D_RACE] = ST_PIC_FLIGHT, [BE_D_STRIKE] = ST_PIC_CROWD,
        [BE_D_DUST_STORM] = ST_PIC_STORM, [BE_D_PRODIGY] = ST_PIC_GEARS, [BE_D_FEUD] = ST_PIC_SWORDS, [BE_D_VOLUNTEER] = ST_PIC_FLIGHT, [BE_D_EPIDEMIC] = ST_PIC_FEVER,
        [BE_D_COMET] = ST_PIC_COMET, [BE_D_SPY] = ST_PIC_SPY, [BE_D_FESTIVAL] = ST_PIC_FIREWORKS, [BE_D_COLLAPSE] = ST_PIC_MINE, [BE_D_MARS_BABY] = ST_PIC_CRADLE, [BE_D_ERA_RAID] = ST_PIC_RAID,
        [BE_D_EXPLORERS] = ST_PIC_SHIP, [BE_D_GOLD_RUSH] = ST_PIC_GOLD, [BE_D_ARTIST] = ST_PIC_MASK, [BE_D_EXCHANGE] = ST_PIC_BOOK, [BE_D_TAX_REVOLT] = ST_PIC_CROWD, [BE_D_WORKS] = ST_PIC_CRANE,
        [BE_D_SETTLERS] = ST_PIC_WALKERS, [BE_D_CIRCUS] = ST_PIC_TENT, [BE_D_RELIC] = ST_PIC_MASK, [BE_D_FLOOD] = ST_PIC_FLOOD, [BE_D_SCHOOL] = ST_PIC_BOOK, [BE_D_FIRE] = ST_PIC_FIRE, [BE_D_BEAST] = ST_PIC_BEAST,
        [BE_D_HEIR] = ST_PIC_CROWN, [BE_D_BANKERS] = ST_PIC_GOLD, [BE_D_PILGRIMS] = ST_PIC_WALKERS, [BE_D_CIVIL_WAR] = ST_PIC_CROWD, [BE_D_FREEDOM] = ST_PIC_CROWD, [BE_D_REPUBLIC] = ST_PIC_BALLOT, [BE_D_RETURN] = ST_PIC_SUNRISE,
        [BE_D_ROUTE] = ST_PIC_MARCH, [BE_D_CITY] = ST_PIC_CONQUEST, [BE_D_DEFEND] = ST_PIC_SIEGE,
    };
    static const uint8_t age[BE_AGE_COUNT] = { ST_PIC_NONE, ST_PIC_WINTER, ST_PIC_FEVER, ST_PIC_SUNRISE, ST_PIC_CARAVAN, ST_PIC_DRUM, ST_PIC_FLOOD };
    static const uint8_t echo[BE_E_COUNT] = { ST_PIC_LETTER, ST_PIC_GEARS, ST_PIC_WALKERS, ST_PIC_BOOK, ST_PIC_GOLD, ST_PIC_SPY, ST_PIC_FEVER, ST_PIC_SWORDS, ST_PIC_RINGS, ST_PIC_CROWD, ST_PIC_CROWD, ST_PIC_GEARS,
                                              ST_PIC_CARAVAN, ST_PIC_LETTER, ST_PIC_BOOK, ST_PIC_CROWD, ST_PIC_LIGHT };
    static const uint8_t tale[BE_ERA_COUNT][BE_TALES] = {
        { ST_PIC_DOME, ST_PIC_COMET, ST_PIC_SPY, ST_PIC_GEARS, ST_PIC_STORM }, { ST_PIC_FLIGHT, ST_PIC_TOWER, ST_PIC_TREE, ST_PIC_SUNRISE, ST_PIC_COMET },
        { ST_PIC_LETTER, ST_PIC_TOWER, ST_PIC_CARAVAN, ST_PIC_RAID, ST_PIC_SHIP }, { ST_PIC_LETTER, ST_PIC_TREE, ST_PIC_SUNRISE, ST_PIC_TREE, ST_PIC_MINE },
        { ST_PIC_ICE, ST_PIC_DOME, ST_PIC_DOOR, ST_PIC_TREE, ST_PIC_LIGHT },
    };
    static const uint8_t plot[BE_ERA_COUNT][BE_CHAPTERS] = {
        { ST_PIC_GEARS, ST_PIC_COMET, ST_PIC_SPY, ST_PIC_FLIGHT, ST_PIC_FLIGHT, ST_PIC_BOOK }, { ST_PIC_WALKERS, ST_PIC_COMET, ST_PIC_SPY, ST_PIC_FLIGHT, ST_PIC_FLIGHT, ST_PIC_BOOK },
        { ST_PIC_SHIP, ST_PIC_LETTER, ST_PIC_SPY, ST_PIC_FLIGHT, ST_PIC_TOWER, ST_PIC_SUNRISE }, { ST_PIC_WALKERS, ST_PIC_MINE, ST_PIC_SPY, ST_PIC_LETTER, ST_PIC_RAID, ST_PIC_SUNRISE },
        { ST_PIC_LIGHT, ST_PIC_TREE, ST_PIC_SPY, ST_PIC_LETTER, ST_PIC_FLIGHT, ST_PIC_SUNRISE },
    };
    static const uint8_t crisis[BE_CRISIS_COUNT][6] = {      // the warning, the choice after a good and a bad start, the three ends
        { ST_PIC_NONE }, { ST_PIC_DROUGHT, ST_PIC_CARAVAN, ST_PIC_WALKERS, ST_PIC_RUIN, ST_PIC_TREE, ST_PIC_WHEAT },
        { ST_PIC_FEVER, ST_PIC_GATE, ST_PIC_FIRE, ST_PIC_GATE, ST_PIC_TREE, ST_PIC_FIREWORKS }, { ST_PIC_CROWD, ST_PIC_BALLOT, ST_PIC_GATE, ST_PIC_CROWD, ST_PIC_LETTER, ST_PIC_DOVE },
    };
    static const uint8_t won[BE_AIM_COUNT] = { ST_PIC_LETTER, ST_PIC_FLIGHT, ST_PIC_CRANE, ST_PIC_CARAVAN };
    int era = g->era % BE_ERA_COUNT, t;
    switch (g->decision) {
    case BE_D_AGE: return age[g->d_a % BE_AGE_COUNT];
    case BE_D_CRISIS: return crisis[g->ext5.crisis % BE_CRISIS_COUNT][be_crisis_part(g)];
    case BE_D_PLAN_DONE: return won[g->d_b % BE_AIM_COUNT];
    case BE_D_LEAGUE: return ST_PIC_TABLE;
    case BE_D_BATTLE: { static const uint8_t wait[3] = { ST_PIC_GATE, ST_PIC_DRUM, ST_PIC_RUIN }; return wait[be_camp(g, 0)->stance % 3]; }
    case BE_D_TWISTS: return k_twist[g->d_a % BE_TW_COUNT];
    case BE_D_THRONE: return ST_PIC_THRONE;
    case BE_D_VOW: return ST_PIC_VOW;
    case BE_D_VOW_END: return g->d_a ? ST_PIC_FIREWORKS : ST_PIC_CROWD;
    case BE_D_MEMORY: return k_memory[be_memory_pic(g) % BE_MP_COUNT];
    case BE_D_VOLCANO: return ST_PIC_VOLCANO;
    case BE_D_PLACE: return st_art_place_pic(g, g->d_a);
    case BE_D_LOAD: return ST_PIC_FLIGHT;
    case BE_D_TRIP: return k_trip[be_trip_pic(g) % BE_TP_COUNT];
    case BE_D_ECHO: return echo[g->ext.echo[g->d_a % BE_ECHOES].kind % BE_E_COUNT];
    case BE_D_PLOT: return plot[era][g->d_a % BE_CHAPTERS];
    case BE_D_TALE: t = be_tale_current(g); return t < 0 ? ST_PIC_LETTER : tale[era][t % BE_TALES];
    default: return g->decision < BE_D_COUNT ? of[g->decision] : ST_PIC_NONE;
    }
}
int st_art_ending(int era, int end)
{
    static const uint8_t of[BE_END_COUNT] = { ST_PIC_RUIN, ST_PIC_DOME, ST_PIC_CROWN, ST_PIC_DOVE, ST_PIC_CRANE, ST_PIC_CARAVAN, ST_PIC_CROWN, ST_PIC_FLIGHT, ST_PIC_BALLOT };
    if (end == BE_END_COLONY && (era == BE_ERA_SAIL || era == BE_ERA_DRAGONS || era == BE_ERA_DEEP)) return ST_PIC_SUNRISE;
    if (end == BE_END_WONDERS) return ST_PIC_FIREWORKS;
    return of[end > 0 && end < BE_END_COUNT ? end : 0];
}

void st_art_place(int cx, int cy, int kind)
{
    view(0, 0, ST_W, ST_H);
    s_k = 1; s_ox = (float)cx; s_oy = (float)cy; W = 30;
    disc(0, 0, 15, WH); ring(0, 0, 14, 2, K);
    if (kind == BE_TR_RUIN) { box(-9, 6, 18, 2.6f, K); box(-7, -6, 3.4f, 12, K); box(-1.4f, -1, 3.4f, 7, K); box(4, -7, 3.4f, 13, K); box(-8.5f, -8, 6.4f, 2.4f, K); }
    else if (kind == BE_TR_WRECK) { SHAPE(K, { -9, 7 }, { -7, 0 }, { 4, -9 }, { 9, -8 }, { 8, -3 }, { -1, 7 }); disc(3.5f, -4, 1.8f, WH); box(-11, 6.4f, 22, 2, K); }
    else { star(0, 0, 11, K); disc(0, 0, 3, WH); }
}

void st_art_age(int cx, int cy, int age)
{
    view(0, 0, ST_W, ST_H);
    s_k = 1; s_ox = (float)cx; s_oy = (float)cy; W = 26;
    switch (age) {
    case BE_AGE_WINTER: for (int i = 0; i < 3; i++) { float a = wave(i * 43 + 64) * 12, b = wave(i * 43) * 12; bar(-a, -b, a, b, 2.4f, K); disc(a, b, 2.4f, K); disc(-a, -b, 2.4f, K); } break;
    case BE_AGE_FEVER: disc(0, -2, 9, K); box(-5, 4, 10, 7, K); disc(-3.5f, -2, 2.6f, WH); disc(3.5f, -2, 2.6f, WH); box(-0.8f, 6, 1.6f, 5, WH); break;
    case BE_AGE_GOLDEN: sun(0, 0, 7, 12, K); break;
    case BE_AGE_TRADE: disc(0, 0, 11, K); disc(0, 0, 8.5f, WH); disc(0, 0, 6, K); box(-1.2f, -4, 2.4f, 8, WH); break;
    case BE_AGE_DRUMS: bar(-9, -9, 9, 9, 3, K); bar(9, -9, -9, 9, 3, K); bar(-9, 3, -3, 9, 3, K); bar(9, 3, 3, 9, 3, K); break;
    case BE_AGE_SEAS: for (int i = 0; i < 3; i++) { float y = -7 + (float)i * 7; for (int k = 0; k < 2; k++) { float x = -12 + (float)k * 12; bar(x, y + 2, x + 6, y - 2, 2.4f, K); bar(x + 6, y - 2, x + 12, y + 2, 2.4f, K); } } break;
    default: break;
    }
}

void st_art_icon(int x, int y, int size, int icon, bool white)
{
    int c = white ? WH : K, p = white ? K : WH;          // ink and paper
    view(x, y, size, size);
    s_k = (float)size / 40; s_ox = (float)x; s_oy = (float)y; W = 40;
    switch (icon) {
    case MV_I_COIN:
        for (int i = 0; i < 3; i++) { oval(14, 34 - (float)i * 6, 12, 5, p); oval(14, 33 - (float)i * 6, 12, 5, c); oval(14, 32 - (float)i * 6, 9.5f, 3.2f, p); }
        disc(28, 14, 11, c); disc(28, 14, 8.5f, p); star(28, 14, 7, c); break;
    case MV_I_GIFT:
        box(5, 17, 30, 20, c); box(3, 11, 34, 8, c); box(5.5f, 13.5f, 29, 3, p); box(8, 21, 24, 13, p); box(17, 11, 6, 26, c);
        ring(14, 7, 6, 2.6f, c); ring(26, 7, 6, 2.6f, c); break;
    case MV_I_SCROLL:
        box(9, 5, 22, 30, c); box(11.5f, 8, 17, 24, p); box(4, 2, 28, 7, c); box(9, 31, 28, 7, c); for (int i = 0; i < 4; i++) box(14, 13 + (float)i * 4.5f, i == 3 ? 7 : 12, 2, c);
        disc(26, 28, 4.5f, c); break;
    case MV_I_SWORDS:
        for (int d = -1; d <= 1; d += 2) {
            float s = (float)d;
            bar(20 - s * 12, 32, 20 + s * 15, 5, 4.6f, c); bar(20 - s * 14, 24, 20 - s * 5, 33, 3.4f, c); bar(20 - s * 16, 36, 20 - s * 9, 28, 4, c);
        }
        break;
    case MV_I_ROCKET: rocket(20, 31, 0.29f, p, c); SHAPE(c, { 16, 32 }, { 24, 32 }, { 20, 40 }); break;
    case MV_I_BOOK:
        SHAPE(c, { 20, 10 }, { 12, 6 }, { 2, 8 }, { 2, 33 }, { 12, 31 }, { 20, 36 }, { 28, 31 }, { 38, 33 }, { 38, 8 }, { 28, 6 });
        SHAPE(p, { 18.8f, 12.5f }, { 12, 9 }, { 4.5f, 10.4f }, { 4.5f, 30 }, { 12, 28.4f }, { 18.8f, 32 }); SHAPE(p, { 21.2f, 12.5f }, { 28, 9 }, { 35.5f, 10.4f }, { 35.5f, 30 }, { 28, 28.4f }, { 21.2f, 32 });
        for (int i = 0; i < 3; i++) { bar(7, 15 + (float)i * 5, 16, 17 + (float)i * 5, 1.8f, c); bar(33, 15 + (float)i * 5, 24, 17 + (float)i * 5, 1.8f, c); }
        break;
    case MV_I_TEMPLE:
        SHAPE(c, { 2, 14 }, { 20, 3 }, { 38, 14 }); for (int i = 0; i < 4; i++) box(6 + (float)i * 8, 16, 4.4f, 15, c); box(3, 32, 34, 5, c); disc(20, 10, 2, p); break;
    case MV_I_CUP:
        ring(9, 12, 7, 2.6f, c); ring(31, 12, 7, 2.6f, c); SHAPE(c, { 9, 4 }, { 31, 4 }, { 29, 17 }, { 23, 24 }, { 17, 24 }, { 11, 17 }); box(18, 23, 4, 8, c); box(11, 31, 18, 6, c); star(20, 12, 6, p); break;
    case MV_I_CHART:
        box(3, 4, 3, 33, c); box(3, 34, 34, 3, c); box(10, 24, 6, 10, c); box(19, 17, 6, 17, c); box(28, 9, 6, 25, c); break;
    case MV_I_HOUSE:
        SHAPE(c, { 1, 20 }, { 20, 3 }, { 39, 20 }, { 34, 20 }, { 34, 37 }, { 6, 37 }, { 6, 20 }); box(16, 24, 8, 13, p); break;
    case MV_I_PERSON:
        disc(20, 11, 8.5f, c); SHAPE(c, { 4, 38 }, { 6, 27 }, { 14, 21 }, { 26, 21 }, { 34, 27 }, { 36, 38 }); star(20, 31, 6, p); break;
    case MV_I_STAR:
        SHAPE(c, { 8, 1 }, { 17, 1 }, { 20, 9 }, { 23, 1 }, { 32, 1 }, { 25, 17 }, { 15, 17 }); disc(20, 26, 12.5f, c); disc(20, 26, 10, p); star(20, 26, 9, c); break;
    case MV_I_SCALES:
        box(18.6f, 4, 2.8f, 30, c); box(10, 33, 20, 4, c); box(5, 8, 30, 2.8f, c); disc(20, 6, 3.4f, c);
        for (int d = 0; d < 2; d++) { float a = d ? 32 : 8; bar(a, 9, a - 6, 22, 1.6f, c); bar(a, 9, a + 6, 22, 1.6f, c); SHAPE(c, { a - 8, 21 }, { a + 8, 21 }, { a + 4, 27 }, { a - 4, 27 }); }
        break;
    case MV_I_SPEED: disc(20, 21, 17, c); disc(20, 21, 13.6f, p); box(17, 0, 6, 5, c); bar(20, 21, 20, 11, 2.8f, c); bar(20, 21, 27, 24, 2.8f, c); break;
    case MV_I_GEAR: gear(20, 20, 15, 8, c, p); break;
    case MV_I_LIST: box(6, 2, 28, 36, c); box(8.6f, 4.6f, 22.8f, 30.8f, p); for (int i = 0; i < 5; i++) { box(12, 9 + (float)i * 5.4f, 2.6f, 2.6f, c); box(17, 9 + (float)i * 5.4f, 11, 2.4f, c); } break;
    case MV_I_CROWN: crown(20, 31, 30, c, c); box(5, 32, 30, 5, c); disc(20, 25, 2.6f, p); disc(11, 26, 2, p); disc(29, 26, 2, p); break;
    default: break;
    }
    view(0, 0, ST_W, ST_H);
}
