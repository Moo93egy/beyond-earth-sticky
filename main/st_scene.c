// Beyond Earth for the reTerminal Sticky - the pictures. Original code and art, MIT licence.
// Towns are painted by game/ in colour and turned into ink here; the world map is drawn as an ink map of its own,
// because a small colour map full of texture does not survive the way to black and white.
#include "st_scene.h"
#include "st_art.h"
#include "be_art.h"
#include "be_paint.h"
#include <stdio.h>
#include <string.h>

static uint16_t *s_work;
static uint8_t *s_a, *s_b, *s_base, *s_town, *s_shore;
static uint32_t s_base_id;                         // the world and the borders the base map was drawn for
static uint32_t s_town_id, s_shore_id;             // what s_town shows; the world s_shore was made for

void st_scene_init(uint16_t *work, uint8_t *plane_a, uint8_t *plane_b, uint8_t *map_base, uint8_t *town, uint8_t *shore)
{
    s_work = work;
    s_a = plane_a;
    s_b = plane_b;
    s_base = map_base;
    s_town = town;
    s_shore = shore;
    s_base_id = s_town_id = s_shore_id = 0;
}

uint32_t st_scene_day(uint32_t step)
{
    // the scenes run through a day in 108 s; these 12 moments of it lie in the full light of the whole map
    return (step / 12 + 1) * 108000u + 7000u + step % 12 * 1310u;
}

/* ---------------- the world as an ink map ---------------- */
static uint8_t s_tile[BE_MAP_H][BE_MAP_W];
static int8_t s_own[BE_MAP_H][BE_MAP_W];

static bool land_tile(int x, int y)
{
    x = p_clamp(x, 0, BE_MAP_W - 1);
    y = p_clamp(y, 0, BE_MAP_H - 1);
    return s_tile[y][x] >= BE_TER_PLAIN;
}

static void owners(const be_game_t *g)              // the nearest city within five tiles, as on the colour map
{
    for (int y = 0; y < BE_MAP_H; y++)
        for (int x = 0; x < BE_MAP_W; x++) {
            int best = -1, bd = 26;
            for (int i = 0; i < BE_CITIES; i++) {
                const be_city_t *c = &g->city[i];
                if (!c->used || c->site != BE_SITE_EARTH) continue;
                int dx = c->x - x, dy = c->y - y, d = dx * dx + dy * dy;
                if (d < bd) { bd = d; best = c->owner; }
            }
            s_own[y][x] = (int8_t)best;
        }
}

static inline void ink(int x, int y, int grey)
{
    if ((unsigned)x < ST_MAP_W && (unsigned)y < ST_MAP_H) s_base[y * ST_MAP_W + x] = (uint8_t)grey;
}
static void peak(int x, int y, int w, int h, bool snow)            // x: middle, y: foot
{
    for (int j = 0; j < h; j++) {
        int half = w * (h - j) / (2 * h);
        for (int i = -half; i <= half; i++) {
            bool side = i > half / 5 - ((j * 7) & 3), cap = snow && j > h * 3 / 5;
            ink(x + i, y - j, i <= -half + 1 || i >= half - 1 ? 0 : side && !cap ? 70 : 255);
        }
    }
}
static void tree(int x, int y, bool pine)
{
    if (pine) {
        for (int j = 0; j < 9; j++) for (int i = -(9 - j) / 2; i <= (9 - j) / 2; i++) ink(x + i, y - 2 - j, 0);
        ink(x, y, 0); ink(x, y - 1, 0);
        return;
    }
    for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) if (i * i + j * j <= 11) ink(x + i, y - 6 + j, i * i + j * j > 5 || i > 0 ? 0 : 255);
    ink(x, y - 2, 0); ink(x, y - 1, 0); ink(x, y, 0);
}

static void kelp(int x, int y, int tall)
{
    for (int j = 0; j < tall; j++) {
        int w = ((j / 3) & 3) == 1 ? 1 : ((j / 3) & 3) == 3 ? -1 : 0;
        ink(x + w, y - j, 0); ink(x + w + 1, y - j, 0);
        if (j % 4 == 2) for (int i = 2; i < 5; i++) ink(j & 4 ? x + w + i : x + w + 1 - i, y - j - i / 3, 0);
    }
}

#define LAND_BIT 128         // in s_shore, the rest is the distance to the shore
// Land and sea never change in a world, so this slow part is done once for it.
static void shore(const be_game_t *g)
{
    enum { T = ST_MAP_TILE };
    uint8_t *land = s_a, *off = s_b;
    for (int y = 0; y < BE_MAP_H; y++) for (int x = 0; x < BE_MAP_W; x++) s_tile[y][x] = (uint8_t)be_terrain(g, x, y);
    for (int y = 0; y < ST_MAP_H; y++)
        for (int x = 0; x < ST_MAP_W; x++) {
            int ax = x + T / 2, ay = y + T / 2, tx = ax / T - 1, ty = ay / T - 1, fx = ax % T, fy = ay % T;
#define LAND(i, j) (land_tile(i, j) ? 256 : 0)
            int l = ((LAND(tx, ty) * (T - fx) + LAND(tx + 1, ty) * fx) * (T - fy) + (LAND(tx, ty + 1) * (T - fx) + LAND(tx + 1, ty + 1) * fx) * fy) / (T * T);
#undef LAND
            if (l > 30) l += (p_noise(x + 11, y) - 128) * 3 / 4 + (p_noise(x * 2, y * 2 + 7) - 128) / 4;
            land[y * ST_MAP_W + x] = l >= 118;
        }
    // distance to the shore, up to 30, in two passes
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < ST_MAP_W * ST_MAP_H; k++) {
            int i = pass ? ST_MAP_W * ST_MAP_H - 1 - k : k, x = i % ST_MAP_W, y = i / ST_MAP_W, step = pass ? 1 : -1;
            int d = pass ? off[i] : 30, nx = x + step, ny = y + step;
            if (nx >= 0 && nx < ST_MAP_W) d = land[i + step] != land[i] ? 1 : p_min(d, off[i + step] + 1);
            if (ny >= 0 && ny < ST_MAP_H) d = land[i + step * ST_MAP_W] != land[i] ? 1 : p_min(d, off[i + step * ST_MAP_W] + 1);
            off[i] = (uint8_t)d;
        }
    for (int i = 0; i < ST_MAP_W * ST_MAP_H; i++) s_shore[i] = (uint8_t)(off[i] | (land[i] ? LAND_BIT : 0));
}

static bool open_sea(int cx, int cy, int r)             // nothing but water around this place, and no colony's picture
{
    if (cx < r || cy < r || cx >= ST_MAP_W - r || cy >= ST_MAP_H - 24 - r || (cx > ST_MAP_W - 60 - r && cy < 100 + r) || (cx < 240 + r && cy < 54 + r)) return false;
    for (int y = cy - r; y <= cy + r; y += 6)
        for (int x = cx - r; x <= cx + r; x += 6) if (s_shore[y * ST_MAP_W + x] >= LAND_BIT || s_shore[y * ST_MAP_W + x] < 6) return false;
    return true;
}
static void sea_line(int x, int y, int w, int h, int grey) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) ink(x + i, y + j, grey); }

// what a map maker puts where he knows nothing: a compass and a sea serpent
static void sea_signs(const be_game_t *g)
{
    int at[2][2] = { { -1, 0 }, { -1, 0 } }, r[2] = { 28, 26 };
    for (int k = 0; k < 2; k++) {
        uint32_t best = 0;
        for (int y = 30; y < ST_MAP_H - 30; y += 12)
            for (int x = 30; x < ST_MAP_W - 30; x += 12) {
                uint32_t h = p_hash((uint32_t)x, (uint32_t)y, g->map_seed + (uint32_t)k) | 1u;
                if (h <= best || (k && at[0][0] >= 0 && (x - at[0][0]) * (x - at[0][0]) + (y - at[0][1]) * (y - at[0][1]) < 120 * 120) || !open_sea(x, y, r[k])) continue;
                best = h; at[k][0] = x; at[k][1] = y;
            }
    }
    if (at[0][0] >= 0) {                                 // the compass: eight rays, half black, half white
        int cx = at[0][0], cy = at[0][1];
        for (int y = -27; y <= 27; y++) for (int x = -27; x <= 27; x++) if (x * x + y * y <= 27 * 27) ink(cx + x, cy + y, 235);
        for (int y = -25; y <= 25; y++)
            for (int x = -25; x <= 25; x++) {
                int a = x < 0 ? -x : x, b = y < 0 ? -y : y, d = x * x + y * y;
                bool ray = a * 5 + b < 25 || b * 5 + a < 25, small = (a > b ? a - b : b - a) * 3 + a + b < 20;
                if (ray) ink(cx + x, cy + y, (a > b ? (y < 0) == (x < 0) : (x < 0) != (y < 0)) ? 0 : 255);
                else if (small || (d >= 15 * 15 && d < 16 * 16)) ink(cx + x, cy + y, 0);
            }
    }
    if (at[1][0] >= 0) {                                 // the serpent: a head and two humps above the waves
        int cx = at[1][0], cy = at[1][1];
        for (int y = -27; y <= 14; y++) for (int x = -30; x <= 30; x++) if (x * x + y * y <= 30 * 30) ink(cx + x, cy + y, 240);
        for (int y = -26; y <= 8; y++)
            for (int x = -30; x <= 32; x++) {
                int hx = x + 15, hy = y + 17, h = hx * hx * 4 / 9 + hy * hy, a = x - 6, b = x - 23, c = y - 6;      // head, humps
                bool neck = x >= -15 && x <= -10 && y > -18, head = h <= 22, eye = hx >= -3 && hx <= -2 && hy >= -2 && hy <= -1;
                int d1 = a * a + c * c * 3 / 4, d2 = b * b + c * c;
                bool hump = c <= 0 && ((d1 <= 118 && d1 >= 38) || (d2 <= 48 && d2 >= 10));
                bool crest = x >= -11 && x <= -7 && y > -16 && y < 2 && (y & 3) < 2;
                if ((neck || head || hump || crest) && !eye) ink(cx + x, cy + y, 0);
            }
        for (int k = 0; k < 5; k++) sea_line(cx - 26 + k * 12, cy + 9 + (k & 1) * 2, 8, 2, 0);
    }
}

// what happened to the land: burnt woods, walls without people, holes from the sky, a mountain that smokes
static void scar(int cx, int cy, int kind, uint32_t h, bool smoke)
{
    switch (kind) {
    case BE_SC_BURNT:
        for (int k = 0; k < 4; k++) {
            int x = cx - 9 + k * 6, y = cy + 2 + (int)(h >> (k * 3) & 5), n = 6 + (int)(h >> (k + 9) & 3);
            for (int j = 0; j < n; j++) ink(x, y - j, 0);
            ink(x + 1, y, 0); ink(x - 1, y, 0); ink(x + 1, y - n + 2, 0); ink(x + 2, y - n + 1, 0); ink(x - 1, y - n + 3, 0);
        }
        break;
    case BE_SC_RUIN:
        for (int j = -9; j <= 9; j++) for (int i = -11; i <= 11; i++) ink(cx + i, cy + j, 255);
        for (int i = -10; i <= 10; i++) { ink(cx + i, cy + 8, 0); if (i % 4) ink(cx + i, cy + 9, 0); }
        for (int k = 0; k < 4; k++) { static const uint8_t tall[4] = { 13, 6, 10, 4 }; for (int j = 0; j < tall[(k + h) & 3]; j++) for (int i = 0; i < 3; i++) if (j + 1 < tall[(k + h) & 3] || i != 1) ink(cx - 9 + k * 5 + i, cy + 7 - j, 0); }
        break;
    case BE_SC_CRATER:
        for (int y = -7; y <= 7; y++) for (int x = -10; x <= 10; x++) { int d = x * x + y * y * 2; if (d <= 100) ink(cx + x, cy + y, d >= 74 ? 0 : x + y < -2 ? 60 : 255); }
        break;
    case BE_SC_VOLCANO:
        peak(cx, cy + 10, 26, 19, false);
        for (int i = -4; i <= 4; i++) for (int j = 0; j < 4; j++) ink(cx + i, cy - 5 - j, j < 2 && i > -4 && i < 4 ? 0 : 255);
        for (int k = 0; k < (smoke ? 4 : 1); k++) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) if (x * x + y * y <= 9 + k * 2) ink(cx + x + k * 3, cy - 12 - k * 5 + y, smoke || x * x + y * y > 5 ? 0 : 255);
        break;
    default: break;
    }
}
// Roads between the cities of one realm and between friends: each to its neighbours, and never over water.
static bool friends(const be_game_t *g, int a, int b)
{
    return a == b || be_twist(g, BE_TW_ROADS) || (((g->nation[a].pact | g->nation[a].ally) >> b) & 1);
}
static void roads(const be_game_t *g)
{
    for (int i = 0; i < BE_CITIES; i++) for (int j = 0; j < i; j++) {
        const be_city_t *a = &g->city[i], *b = &g->city[j];
        if (!a->used || !b->used || a->site != BE_SITE_EARTH || b->site != BE_SITE_EARTH || !friends(g, a->owner, b->owner)) continue;
        int d = (a->x - b->x) * (a->x - b->x) + (a->y - b->y) * (a->y - b->y);
        bool on = d <= 80;
        for (int k = 0; k < BE_CITIES && on; k++) {  // somebody lies between them: the road goes there
            const be_city_t *c = &g->city[k];
            if (k == i || k == j || !c->used || c->site != BE_SITE_EARTH || !friends(g, a->owner, c->owner) || !friends(g, b->owner, c->owner)) continue;
            int da = (a->x - c->x) * (a->x - c->x) + (a->y - c->y) * (a->y - c->y), db = (b->x - c->x) * (b->x - c->x) + (b->y - c->y) * (b->y - c->y);
            if (da < d && db < d) on = false;
        }
        if (!on) continue;
        int x0 = a->x * ST_MAP_TILE + 9, y0 = a->y * ST_MAP_TILE + 9, x1 = b->x * ST_MAP_TILE + 9, y1 = b->y * ST_MAP_TILE + 9;
        int bend = (int)(p_hash((uint32_t)i, (uint32_t)j, g->map_seed) % 25) - 12, len = p_max(p_max(x1 - x0, x0 - x1), p_max(y1 - y0, y0 - y1));
        int mx = (x0 + x1) / 2 + (y1 - y0) * bend / 80, my = (y0 + y1) / 2 - (x1 - x0) * bend / 80;
        for (int pass = 0; pass < 2 && on; pass++)
            for (int s = 0; s <= len && on; s++) {
                int u = len - s, x = (x0 * u * u + 2 * mx * u * s + x1 * s * s) / (len * len), y = (y0 * u * u + 2 * my * u * s + y1 * s * s) / (len * len);
                if ((unsigned)x >= ST_MAP_W || (unsigned)y >= ST_MAP_H || !(s_shore[y * ST_MAP_W + x] & LAND_BIT)) { on = false; break; }
                if (!pass) continue;
                for (int q = -2; q <= 2; q++) if (len == x1 - x0 || len == x0 - x1) ink(x, y + q, q == -2 || q == 2 ? 0 : 255); else ink(x + q, y, q == -2 || q == 2 ? 0 : 255);
            }
    }
}

static void base_map(const be_game_t *g)
{
    enum { T = ST_MAP_TILE };
    bool deep = g->era == BE_ERA_DEEP;                   // the sea is the abyss, and the land is the floor on which people live
    for (int y = 0; y < ST_MAP_H; y++)
        for (int x = 0; x < ST_MAP_W; x++) {
            int i = y * ST_MAP_W + x, d = s_shore[i] & (LAND_BIT - 1), v;
            if (!(s_shore[i] & LAND_BIT)) v = d <= 2 ? 0 : d == 8 || d == 15 ? 60 : deep ? d < 24 ? 170 : 120 : d < 24 ? 235 : 205;      // coast line and waves around it
            else {
                int o = s_own[y / T][x / T];
                v = o == 0 || d < 3 ? 255 : o < 0 ? 240 : 214;                                // our land is white paper
                // a dotted line where one nation ends and the next begins
                int o2 = x + 1 < ST_MAP_W ? s_own[y / T][(x + 1) / T] : o, o3 = y + 1 < ST_MAP_H ? s_own[(y + 1) / T][x / T] : o;
                if (o >= 0 && ((o2 >= 0 && o2 != o && y % 8 < 5) || (o3 >= 0 && o3 != o && x % 8 < 5))) v = 0;
            }
            s_base[i] = (uint8_t)v;
        }
    sea_signs(g);
    roads(g);
    // hills, woods and deserts as small signs, away from the coast and the cities
    for (int ty = 0; ty < BE_MAP_H; ty++)
        for (int tx = 0; tx < BE_MAP_W; tx++) {
            uint32_t h = p_hash((uint32_t)tx, (uint32_t)ty, g->map_seed);
            int cx = tx * T + T / 2, cy = ty * T + T / 2, t = s_tile[ty][tx];
            bool city = false;
            for (int i = 0; i < BE_CITIES; i++) {
                const be_city_t *c = &g->city[i];
                if (c->used && c->site == BE_SITE_EARTH && c->x == tx && (c->y == ty || c->y == ty - 1)) city = true;
            }
            if (city || s_shore[cy * ST_MAP_W + cx] < LAND_BIT + 6) continue;
            int jx = (int)(h % 5) - 2, jy = (int)(h >> 4) % 5 - 2, was = be_scar_at(g, tx, ty);
            if (was) { scar(cx, cy, was, h, g->ext7.smoke); continue; }
            if (s_base[cy * ST_MAP_W + cx] == 0 || s_base[(cy + 4) * ST_MAP_W + cx] == 0 || s_base[(cy - 4) * ST_MAP_W + cx] == 0 || s_base[cy * ST_MAP_W + cx - 5] == 0 || s_base[cy * ST_MAP_W + cx + 5] == 0) continue;       // a road
            if (t == BE_TER_HILL) {
                peak(cx + 5 + jx, cy + 6 + jy, 14, 10, false);
                peak(cx - 3 + jx, cy + 8 + jy, 18, 15 + (int)(h >> 8 & 3), true);
            } else if (t == BE_TER_FOREST && deep) {
                for (int k = 0; k < 3; k++) kelp(cx - 6 + k * 6, cy + (k == 1 ? 9 : 5) + jy, 11 + (int)(h >> (8 + k * 3) & 5));
            } else if (t == BE_TER_FOREST) {
                for (int k = 0; k < 3; k++) tree(cx - 6 + k * 6 + (int)(h >> (8 + k * 3) & 1), cy + (k == 1 ? 8 : 3) + jy, (h >> 20) % 3 == 0);
            } else if (t == BE_TER_DESERT) {
                for (int k = 0; k < 5; k++) { int q = (int)(p_hash(h, (uint32_t)k, 3) % 256); ink(cx - 8 + (q & 15), cy - 8 + (q >> 4), 0); }
            } else if (t == BE_TER_SNOW) {
                for (int k = 0; k < 2; k++) {
                    int q = (int)(p_hash(h, (uint32_t)k, 5) % 256), x = cx - 6 + (q & 15) * 3 / 4, y = cy - 6 + (q >> 4) * 3 / 4;
                    for (int j = -2; j <= 2; j++) { ink(x + j, y, 0); ink(x, y + j, 0); }
                }
            } else if (g->ext4.age == BE_AGE_WINTER && h % 3 == 0) {                     // snow falls on the plains too
                for (int j = -3; j <= 3; j++) { ink(cx + jx + j, cy + jy, 0); ink(cx + jx + j / 2, cy + jy + j, 0); ink(cx + jx - j / 2, cy + jy + j, 0); }
            } else if (h % 7 == 0) {
                for (int j = 0; j < 3; j++) { ink(cx + jx - 3 + j * 3, cy + jy, 0); ink(cx + jx - 3 + j * 3, cy + jy - 1 - (j == 1), 0); }    // grass
            }
        }
}

void st_scene_map_city(const be_game_t *g, int city, int *x, int *y)
{
    const be_city_t *c = &g->city[city];
    if (c->site == BE_SITE_EARTH) { *x = c->x * ST_MAP_TILE + 9; *y = c->y * ST_MAP_TILE + 9; }
    else { *x = ST_MAP_W - 26; *y = c->site == BE_SITE_MOON ? 26 : 72; }
}

void st_scene_marker(int cx, int cy, int r, int n)
{
    for (int pass = 0; pass < 2; pass++) {               // a white edge, then the sign: ours is solid, rivals are open
        int q = pass ? r : r + 2, c = pass ? ST_BLACK : ST_WHITE;
        for (int k = 0; k < (n == 0 ? 1 : 2); k++, q -= 3, c = ST_WHITE) {
            if (n == 0) st_disc(cx, cy, q, c);
            else if (n == 1) st_fill(cx - q, cy - q, q * 2 + 1, q * 2 + 1, c);
            else if (n == 2) { int e = k ? 1 : 0; st_triangle(cx, cy - q - 1 + e, cx - q - 1, cy + q - e, cx + q + 1, cy + q - e, c); }
            else { st_triangle(cx - q - 2, cy, cx, cy - q - 2, cx + q + 2, cy, c); st_triangle(cx - q - 2, cy, cx, cy + q + 2, cx + q + 2, cy, c); }
        }
    }
}

typedef struct { int x, y, w, h; } area_t;
static bool overlap(const area_t *a, const area_t *b) { return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h; }

static void swords(int x, int y)
{
    st_disc(x, y, 9, ST_WHITE);
    st_line(x - 6, y - 6, x + 6, y + 6, 2, ST_BLACK);
    st_line(x + 6, y - 6, x - 6, y + 6, 2, ST_BLACK);
    st_line(x - 6, y + 2, x - 2, y + 6, 2, ST_BLACK);
    st_line(x + 6, y + 2, x + 2, y + 6, 2, ST_BLACK);
}

// soldiers under a flag with the sign of their nation
static void army(int x, int y, int nation)
{
    st_round(x - 15, y - 21, 30, 34, 6, ST_WHITE);
    for (int k = -1; k <= 1; k++) { st_disc(x + k * 9, y + 2, 3, ST_BLACK); st_fill(x + k * 9 - 3, y + 5, 7, 6, ST_BLACK); }
    st_fill(x - 1, y - 20, 2, 20, ST_BLACK);
    st_scene_marker(x + 6, y - 12, 4, nation);
}

void st_scene_map(int x, int y, const be_game_t *g, int sel, uint32_t ms)
{
    uint8_t *px = st_canvas_pixels();
    uint32_t id = 2166136261u ^ g->map_seed ^ (uint32_t)g->map_kind << 8, world;
    id = (id ^ (uint32_t)(g->ext4.sea + 64)) * 16777619u;        // the sea can rise, and then the coast is another
    world = id | 1u;
    id = (id ^ (uint32_t)((g->ext4.age == BE_AGE_WINTER) + g->era * 2)) * 16777619u;
    for (int i = 0; i < BE_CITIES; i++) {
        const be_city_t *c = &g->city[i];
        id = (id ^ (c->used && c->site == BE_SITE_EARTH ? (uint32_t)(1 + c->owner + c->x * 4 + c->y * 128) : 0)) * 16777619u;
    }
    for (int i = 0; i < BE_SCARS; i++) id = (id ^ (uint32_t)(g->ext7.scar[i].kind + g->ext7.scar[i].x * 8 + g->ext7.scar[i].y * 256)) * 16777619u;
    for (int n = 0; n < BE_NATIONS; n++) id = (id ^ (uint32_t)(g->nation[n].pact | g->nation[n].ally)) * 16777619u;
    id = (id ^ g->ext7.smoke) * 16777619u;
    if (world != s_shore_id) { shore(g); s_shore_id = world; s_base_id = 0; }
    if (id != s_base_id) { owners(g); base_map(g); s_base_id = id; }
    for (int j = 0; j < ST_MAP_H; j++) memcpy(&px[(y + j) * ST_W + x], &s_base[j * ST_MAP_W], ST_MAP_W);

    // a ship that sails on with every picture, three of them when trade is good
    for (int k = 0; k < (g->ext4.age == BE_AGE_TRADE ? 3 : 1); k++) {
        int sx = (int)((ms / 1310 * 23 + (uint32_t)k * 70) % (ST_MAP_W + 60)) - 30, sy = ST_MAP_H - 14;
        if (sx <= 14 || sx >= ST_MAP_W - 14) continue;
        if (g->era == BE_ERA_DEEP) {                     // or a whale
            for (int e = 1; e >= 0; e--) {
                int c = e ? ST_WHITE : ST_BLACK;
                st_round(x + sx - 12 - e, y + sy - 9 - e, 21 + e * 2, 11 + e * 2, 5 + e, c);
                st_triangle(x + sx - 8, y + sy - 6 + e * 2, x + sx - 8, y + sy + e, x + sx - 14 - e, y + sy - 11 - e, c);
            }
            st_disc(x + sx + 4, y + sy - 5, 1, ST_WHITE); st_fill(x + sx - 4, y + sy - 1, 11, 2, ST_WHITE);
            continue;
        }
        st_fill(x + sx - 14, y + sy - 14, 28, 22, 225);
        st_fill(x + sx - 9, y + sy, 18, 2, 0); st_fill(x + sx - 7, y + sy + 2, 14, 2, 0);
        st_line(x + sx, y + sy - 12, x + sx, y + sy, 1, 0);
        st_triangle(x + sx + 2, y + sy - 12, x + sx + 2, y + sy - 2, x + sx + 9, y + sy - 2, 0);
    }
    int army_at[2][2] = { { -1, 0 }, { -1, 0 } };
    // Moon and Mars, once somebody of ours lives there
    for (int i = 0; i < BE_CITIES; i++) {
        if (!g->city[i].used || g->city[i].site == BE_SITE_EARTH) continue;
        int cx, cy, r = 17;
        st_scene_map_city(g, i, &cx, &cy);
        st_disc(x + cx, y + cy, r + 3, ST_WHITE);
        st_disc(x + cx, y + cy, r, ST_BLACK);
        st_disc(x + cx, y + cy, r - 2, g->city[i].site == BE_SITE_MOON ? 250 : 165);
        if (g->city[i].site == BE_SITE_MOON) { st_disc(x + cx - 6, y + cy - 5, 3, 170); st_disc(x + cx + 6, y + cy + 6, 4, 170); }
        st_scene_marker(x + cx, y + cy, 5, g->city[i].owner);
    }
    // armies on the march
    for (int k = 0; k < BE_BATTLES; k++) {
        const be_battle_t *b = &g->ext.battle[k];
        if (!b->months || !g->city[b->from].used || !g->city[b->to].used) continue;
        int x0, y0, x1, y1;
        st_scene_map_city(g, b->from, &x0, &y0);
        st_scene_map_city(g, b->to, &x1, &y1);
        for (int s = 0; s <= 20; s++) {
            int ax = x + x0 + (x1 - x0) * s / 20, ay = y + y0 + (y1 - y0) * s / 20;
            st_disc(ax, ay, 4, ST_WHITE);
        }
        for (int s = 0; s <= 20; s++) st_disc(x + x0 + (x1 - x0) * s / 20, y + y0 + (y1 - y0) * s / 20, 2, ST_BLACK);
    }
    // an army on its way, ours or theirs: a dotted road, and the flag where they are now
    for (int k = 0; k < 2; k++) {
        const be_camp_t *C = be_camp(g, k);
        if (C->state != BE_CAMP_MARCH && C->state != BE_CAMP_THERE) continue;
        if (!g->city[C->from].used || !g->city[C->target].used) continue;
        int x0, y0, x1, y1;
        st_scene_map_city(g, C->from, &x0, &y0);
        st_scene_map_city(g, C->target, &x1, &y1);
        for (int s = 1; s < 16; s++) { int ax = x + x0 + (x1 - x0) * s / 16, ay = y + y0 + (y1 - y0) * s / 16; st_disc(ax, ay, 4, ST_WHITE); st_disc(ax, ay, 2, ST_BLACK); }
        army_at[k][0] = x0 + (x1 - x0) * p_max((C->total - C->left) * 8 / p_max(C->total, 1), 2) / 10;
        army_at[k][1] = y0 + (y1 - y0) * p_max((C->total - C->left) * 8 / p_max(C->total, 1), 2) / 10;
    }
    // the way of somebody who looks at a strange place, and the places
    if (g->ext6.trip && g->ext6.trip <= BE_TR_LIGHT && g->ext6.place[g->ext6.slot % BE_PLACES].kind && g->city[g->ext6.city % BE_CITIES].used) {
        const be_place_t *p = &g->ext6.place[g->ext6.slot % BE_PLACES];
        int x0, y0, x1 = p->x * ST_MAP_TILE + 9, y1 = p->y * ST_MAP_TILE + 9;
        st_scene_map_city(g, g->ext6.city % BE_CITIES, &x0, &y0);
        for (int s = 1; s < 10; s++) { int ax = x + x0 + (x1 - x0) * s / 10, ay = y + y0 + (y1 - y0) * s / 10; st_disc(ax, ay, 4, ST_WHITE); st_disc(ax, ay, 2, ST_BLACK); }
    }
    for (int k = 0; k < BE_PLACES; k++) if (g->ext6.place[k].kind) st_art_place(x + g->ext6.place[k].x * ST_MAP_TILE + 9, y + g->ext6.place[k].y * ST_MAP_TILE + 9, g->ext6.place[k].kind);
    // cities, then their names: the picked one first, ours, the others; a name that finds no room is left out
    area_t taken[BE_CITIES * 2 + 3 + BE_PLACES];
    int n = 0;
    for (int k = 0; k < BE_PLACES; k++) if (g->ext6.place[k].kind) taken[n++] = (area_t){ g->ext6.place[k].x * ST_MAP_TILE - 6, g->ext6.place[k].y * ST_MAP_TILE - 6, 30, 30 };
    for (int i = 0; i < BE_CITIES; i++) {
        const be_city_t *c = &g->city[i];
        int cx, cy;
        if (!c->used) continue;
        st_scene_map_city(g, i, &cx, &cy);
        int r = c->pop > 4000 ? 8 : c->pop > 1800 ? 7 : 6;
        if (c->site == BE_SITE_EARTH) st_scene_marker(x + cx, y + cy, r, c->owner);
        if (c->site != BE_SITE_EARTH) r = 21;
        taken[n++] = (area_t){ cx - r - 2, cy - r - 2, r * 2 + 4, r * 2 + 4 };
        if (g->ext.burn[i] && c->site == BE_SITE_EARTH) {       // flames over a beaten city
            for (int f = -1; f <= 1; f++) st_triangle(x + cx + f * 6 - 4, y + cy - r - 1, x + cx + f * 6 + 4, y + cy - r - 1, x + cx + f * 6 + 1, y + cy - r - (f ? 10 : 15), ST_BLACK);
        } else if (c->site == BE_SITE_EARTH && be_city_wonder(g, i) >= 0) {              // a star over a great work
            int sy = cy - r - 8;
            for (int e = 0; e < 2; e++) {
                int a = e ? 6 : 8, b = e ? 2 : 4, grey = e ? ST_BLACK : ST_WHITE;
                st_triangle(x + cx - b, y + sy, x + cx + b, y + sy, x + cx, y + sy - a, grey); st_triangle(x + cx - b, y + sy, x + cx + b, y + sy, x + cx, y + sy + a, grey);
                st_triangle(x + cx, y + sy - b, x + cx, y + sy + b, x + cx - a, y + sy, grey); st_triangle(x + cx, y + sy - b, x + cx, y + sy + b, x + cx + a, y + sy, grey);
            }
        }
    }
    for (int k = 0; k < BE_BATTLES; k++) {
        const be_battle_t *b = &g->ext.battle[k];
        if (!b->months || !g->city[b->from].used || !g->city[b->to].used) continue;
        int cx, cy;
        st_scene_map_city(g, b->to, &cx, &cy);
        swords(x + p_clamp(cx + 17, 10, ST_MAP_W - 10), y + p_clamp(cy - 12, 10, ST_MAP_H - 10));
    }
    for (int k = 0; k < 2; k++) {
        const be_camp_t *C = be_camp(g, k);
        if (army_at[k][0] >= 0) {
            int ax = p_clamp(army_at[k][0], 16, ST_MAP_W - 16), ay = p_clamp(army_at[k][1], 22, ST_MAP_H - 14);
            army(x + ax, y + ay, C->nation);
            taken[n++] = (area_t){ ax - 15, ay - 21, 30, 34 };
        } else if (C->state == BE_CAMP_SIEGE && g->city[C->target].used) {
            int cx, cy;
            st_scene_map_city(g, C->target, &cx, &cy);
            for (int t = 0; t < 6; t++) {                // tents all around the walls
                static const int8_t at[6][2] = { { -23, -6 }, { 23, -6 }, { -15, 14 }, { 15, 14 }, { -13, -20 }, { 13, -20 } };
                int tx = x + p_clamp(cx + at[t][0], 9, ST_MAP_W - 9), ty = y + p_clamp(cy + at[t][1], 9, ST_MAP_H - 9);
                st_triangle(tx - 9, ty + 7, tx + 9, ty + 7, tx, ty - 8, ST_WHITE);
                st_triangle(tx - 7, ty + 5, tx + 7, ty + 5, tx, ty - 6, ST_BLACK);
                if (C->nation) st_triangle(tx - 3, ty + 4, tx + 3, ty + 4, tx, ty - 2, ST_WHITE);
            }
            taken[n++] = (area_t){ cx - 31, cy - 28, 62, 50 };
        }
    }
    if (g->ext4.age) {                                   // the age, in a corner without cities
        char t[2][40];
        snprintf(t[0], sizeof(t[0]), "%s", be_age_name(g->era, g->ext4.age));
        int years = (g->ext4.age_left + 11) / 12;
        snprintf(t[1], sizeof(t[1]), years == 1 ? "one more year" : "%d more years", years);
        int w = 48 + p_max(st_text_width(&st_font_small_bold, t[0]), st_text_width(&st_font_small, t[1])), h = 44;
        const area_t corner[6] = { { 6, 6, w, h }, { 6, ST_MAP_H - h - 26, w, h }, { ST_MAP_W - w - 6, ST_MAP_H - h - 26, w, h }, { ST_MAP_W - w - 54, 6, w, h }, { (ST_MAP_W - w) / 2, 6, w, h }, { 6, 120, w, h } };
        for (int s = 0; s < 6; s++) {
            const area_t *a = &corner[s];
            bool free = true;
            for (int k = 0; k < n && free; k++) free = !overlap(a, &taken[k]);
            if (free && sel >= 0 && g->city[sel].used) {     // nor over the name of the picked city
                int cx, cy;
                st_scene_map_city(g, sel, &cx, &cy);
                free = !overlap(a, &(area_t){ cx - 80, cy - 45, 160, 95 });
            }
            if (!free) continue;
            st_round(x + a->x, y + a->y, w, h, 8, ST_WHITE);
            st_box(x + a->x, y + a->y, w, h, 8, 2, ST_BLACK);
            st_art_age(x + a->x + 21, y + a->y + h / 2, g->ext4.age);
            st_text(x + a->x + 40, y + a->y + 3, &st_font_small_bold, t[0], ST_BLACK);
            st_text(x + a->x + 40, y + a->y + 21, &st_font_small, t[1], ST_BLACK);
            taken[n++] = *a;
            break;
        }
    }
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < BE_CITIES; i++) {
            const be_city_t *c = &g->city[i];
            if (!c->used || pass != (i == sel ? 0 : c->owner == BE_PLAYER ? 1 : 2)) continue;
            const st_font_t *f = c->owner == BE_PLAYER || i == sel ? &st_font_small_bold : &st_font_small;
            char name[BE_NAME + 8];
            snprintf(name, sizeof(name), "%s", c->name);
            be_era_text(g->era, name, sizeof(name));
            int cx, cy, w = st_text_width(f, name);
            st_scene_map_city(g, i, &cx, &cy);
            int far = c->site == BE_SITE_EARTH ? i == sel ? 16 : 10 : 28;      // from the middle of the sign, or of its frame
            const area_t spot[4] = { { cx - w / 2, cy + far, w, 17 }, { cx - w / 2, cy - far - 17, w, 17 }, { cx + far + 2, cy - 9, w, 17 }, { cx - far - 2 - w, cy - 9, w, 17 } };
            for (int s = 0; s < 4; s++) {
                area_t a = spot[s];
                a.x = p_clamp(a.x, 3, ST_MAP_W - 3 - w);
                bool free = a.y >= 1 && a.y + a.h < ST_MAP_H - 1;
                for (int k = 0; k < n && free; k++) free = !overlap(&a, &taken[k]);
                if (!free && !(i == sel && s == 0 && a.y + a.h < ST_MAP_H)) continue;
                st_text_halo(x + a.x, y + a.y - 2, f, name);
                a.x -= 4; a.w += 8;
                taken[n++] = a;
                break;
            }
        }
    if (sel >= 0 && g->city[sel].used) {
        int cx, cy;
        st_scene_map_city(g, sel, &cx, &cy);
        int r = g->city[sel].site == BE_SITE_EARTH ? 13 : 21;
        st_box(x + cx - r - 2, y + cy - r - 2, 2 * r + 5, 2 * r + 5, 4, 2, ST_WHITE);
        st_box(x + cx - r, y + cy - r, 2 * r + 1, 2 * r + 1, 4, 3, ST_BLACK);
    }
}

/* ---------------- towns ---------------- */
static int curve(int l)
{
    static const int16_t at[7] = { 0, 45, 90, 130, 165, 200, 255 }, to[7] = { 0, 25, 95, 165, 215, 250, 255 };
    int k = 0;
    while (k < 5 && l >= at[k + 1]) k++;
    return to[k] + (to[k + 1] - to[k]) * (l - at[k]) / (at[k + 1] - at[k]);
}
static int grass(int l) { return l < 50 ? l * 4 / 5 : l < 80 ? 40 + (l - 50) * 80 / 30 : l < 105 ? 120 + (l - 80) * 112 / 25 : p_min(232 + (l - 105) / 2, 250); }

static void person_seen(int citizen, int x, int y) { mv_person_drawn(citizen, x, y); }

// a small person in ink, x, y: feet
static void figure(int x, int y, bool kid, bool ours)
{
    int h = kid ? 15 : 21;
    st_round(x - 7, y - h - 2, 15, h + 4, 5, ST_WHITE);
    st_disc(x, y - h + 4, 4, ST_BLACK);
    st_disc(x, y - h + 4, 2, ST_WHITE);
    st_round(x - 4, y - h + 9, 9, h - 14, 2, ST_BLACK);
    if (!ours) st_fill(x - 2, y - h + 11, 5, h - 17, ST_WHITE);
    st_fill(x - 4, y - 6, 3, 6, ST_BLACK);
    st_fill(x + 2, y - 6, 3, 6, ST_BLACK);
}

// Everything a town picture shows, in one number: as long as it stays the same, the painted town can be used again.
static uint32_t town_id(const be_game_t *g, int city, uint32_t ms, bool fine)
{
    const be_city_t *c = &g->city[city];
    uint32_t id = 2166136261u;
#define MIX(v) (id = (id ^ (uint32_t)(v)) * 16777619u)
    MIX(g->map_seed); MIX(g->map_kind); MIX(g->months); MIX(g->era); MIX(city); MIX(ms); MIX(fine);
    MIX(c->used); MIX(c->owner); MIX(c->site); MIX(c->x); MIX(c->y); MIX(c->pop); MIX(c->unrest > 3); MIX(c->power < 0);
    for (int i = 0; i < BE_B_COUNT; i++) MIX(c->lvl[i]);
    for (int n = 0; n < BE_NATIONS; n++) { MIX(g->ext2.work[n]); MIX(g->ext2.work_city[n]); MIX(g->ext2.work_done[n]); }
    MIX(be_city_wonder(g, city)); MIX(g->nation[c->owner].food <= 0); MIX(g->nation[c->owner].war != 0); MIX(be_has_tech(g, BE_T_ROCKETRY));
    MIX(g->rockets); MIX(g->rocket_build); MIX(g->launches); MIX(g->launch_fx); MIX(g->celebrate); MIX(g->decision); MIX(g->achievements);
    MIX(g->moon_city); MIX(g->mars_city);
    for (int i = 0; i < BE_CITIZENS; i++) {
        const be_citizen_t *p = &g->cit[i];
        if (p->used && p->city == city) { MIX(i); MIX(p->role); MIX(p->age); MIX(p->family); }
    }
#undef MIX
    return id | 1u;
}

// Paints the whole town into s_town. That is by far the most work of all pictures, so it is only done when it changed.
static void town(const be_game_t *g, int city, uint32_t ms, bool fine)
{
    enum { W = ST_TOWN_W, H = ST_TOWN_H, R = 4, N = (2 * R + 1) * (2 * R + 1) };
    uint32_t id = town_id(g, city, ms, fine);
    if (id == s_town_id) return;
    s_town_id = id;
    static uint8_t five[32], six[64], tone[3][256];          // colours as 8 bits; what a brightness becomes: rest, grass, sky
    static uint16_t red[32], green[64], blue[32];            // their part of the brightness
    for (int i = 0; i < 32; i++) { five[i] = (uint8_t)(i * 255 / 31); red[i] = (uint16_t)(five[i] * 77); blue[i] = (uint16_t)(five[i] * 29); }
    for (int i = 0; i < 64; i++) { six[i] = (uint8_t)(i * 255 / 63); green[i] = (uint16_t)(six[i] * 150); }
    for (int l = 0; l < 256; l++) {
        int f = p_min(l * 3 / 2 + 20, 255);
        tone[0][l] = (uint8_t)(fine ? f : curve(l));
        tone[1][l] = (uint8_t)(fine ? f : grass(l));
        tone[2][l] = (uint8_t)(fine ? f : 250);
    }
    // The town is wider than one picture of the game: paint its two ends and put them together. Both ends show the
    // same moment, and only the sky moves with the view.
    art_person_hook = person_seen;
    mv_people_begin(city, 0);
    for (int end = 0; end < 2; end++) {
        art_town(s_work, g, city, -1, ms, end ? ART_TOWN_W - ART_W : 0);
        int from = end ? ART_OUT_W : 0, to = end ? W : ART_OUT_W, shift = end ? W - ART_OUT_W : 0;
        for (int j = 0; j < H; j++) {
            const uint16_t *in = &s_work[j * ART_OUT_W + from - shift];
            uint8_t *l8 = &s_a[j * W + from], *t8 = &s_b[j * W + from];
            for (int i = from; i < to; i++) {
                unsigned c = *in++, cr = c >> 11, cg = c >> 5 & 63, cb = c & 31;
                int r = five[cr], gr = six[cg], b = five[cb], l = (red[cr] + green[cg] + blue[cb]) >> 8;
                // the colour decides what a pixel becomes: grass and sky turn into paper, the rest keeps its weight
                int k = gr > r + 8 && gr > b + 8 ? 1 : j < 92 && b > r + 25 && l > 95 ? 2 : 0;
                *l8++ = (uint8_t)l;
                *t8++ = tone[k][l];
            }
        }
    }
    mv_people_end();
    // edges: what is darker than its surroundings gets more ink. One box blur, rows summed as they come.
    static uint16_t col[R + ST_TOWN_W + R + 1];              // with the edges repeated on both sides
    uint16_t *mid = col + R;
    int gain = fine ? 1 : 2;
    memset(col, 0, sizeof(col));
    for (int j = -R; j <= R; j++) for (int i = 0; i < W; i++) mid[i] = (uint16_t)(mid[i] + s_a[p_clamp(j, 0, H - 1) * W + i]);
    for (int j = 0; j < H; j++) {
        const uint8_t *l8 = &s_a[j * W], *t8 = &s_b[j * W];
        uint8_t *to = &s_town[j * W];
        for (int i = 0; i < R; i++) col[i] = mid[0];
        for (int i = 0; i <= R; i++) mid[W + i] = mid[W - 1];
        unsigned sum = 0;
        for (int i = -R; i <= R; i++) sum += mid[i];
        for (int i = 0; i < W; i++) {
            int v = t8[i] + (l8[i] - (int)(sum * 25891u >> 21)) * gain;      // the mean: divided by N, exact up to 255 * N
            to[i] = (uint8_t)((unsigned)v > 255 ? v < 0 ? 0 : 255 : v);
            sum += (unsigned)mid[i + R + 1] - mid[i - R];
        }
        _Static_assert(N == 81, "the factor above is for 81");
        const uint8_t *in = &s_a[p_min(j + R + 1, H - 1) * W], *out = &s_a[p_max(j - R, 0) * W];
        for (int i = 0; i < W; i++) mid[i] = (uint16_t)(mid[i] + in[i] - out[i]);
    }
}

void st_scene_town_ready(const be_game_t *g, int city, uint32_t ms) { town(g, city, ms, false); }

void st_scene_town(int x, int y, int w, int crop, const be_game_t *g, int city, int focus, uint32_t ms, bool fine)
{
    enum { W = ST_TOWN_W, H = ST_TOWN_H };
    town(g, city, ms, fine);
    uint8_t *px = st_canvas_pixels();
    for (int j = 0; j < H; j++) memcpy(&px[(y + j) * ST_W + x], &s_town[j * W + crop], (size_t)w);
    // the weather of the age lies over the painted town, so that it costs next to nothing
    if (g->city[city].site == BE_SITE_EARTH && !fine) {
        int age = g->ext4.age, t = (int)(ms / 1310);
        for (int k = 0; k < 90 && (age == BE_AGE_WINTER || age == BE_AGE_SEAS); k++) {
            uint32_t q = p_hash((uint32_t)k, 9, 4);
            int sx = (int)(q % ST_TOWN_W) - crop, sy = (int)((q >> 12) % 300 + (uint32_t)t * 17) % 300;
            if (sx < 5 || sx > w - 5) continue;
            if (age == BE_AGE_SEAS) { st_line(x + sx, y + sy, x + sx - 3, y + p_min(sy + 9, H - 1), 1, ST_BLACK); continue; }
            st_disc(x + sx, y + sy + 1, 3, ST_BLACK); st_disc(x + sx, y + sy + 1, 2, ST_WHITE);
        }
        if (age == BE_AGE_GOLDEN)                         // bunting for the good years
            for (int i = 0; i < w; i++) {
                int u = (i + crop) % 168, d = 4 + u * (168 - u) / 370;
                st_fill(x + i, y + d, 1, 2, ST_BLACK);
                int f = (i + crop) % 28;
                if (f < 14) st_fill(x + i, y + d + 2, 1, f < 7 ? 2 + f * 2 : 2 + (13 - f) * 2, (i + crop) / 28 % 2 ? ST_BLACK : 150);
            }
    }
    // the people one can meet
    int fx = -1, fy = 0;
    for (int i = 0; i < BE_CITIZENS; i++) {
        int ax, ay;
        if (!mv_person_pos(i, &ax, &ay)) continue;
        int sx = ax * 2 - crop, sy = ay * 2 + 2;
        if (sx < 8 || sx > w - 8) continue;
        if (i == focus) { fx = sx; fy = sy; }
        else if (!fine) figure(x + sx, y + sy, g->cit[i].age < 16, g->city[city].owner == BE_PLAYER);
    }
    if (fx >= 0) {                                       // the chosen one stands in front, with an arrow and a name
        const be_citizen_t *p = &g->cit[focus];
        figure(x + fx, y + fy, p->age < 16, g->city[city].owner == BE_PLAYER);
        int tw = st_text_width(&st_font_small_bold, p->first) + 12, top = fy - 56, tx = p_clamp(fx - tw / 2, 2, w - tw - 2);
        st_round(x + tx - 2, y + top - 2, tw + 4, 26, 5, ST_WHITE);
        st_round(x + tx, y + top, tw, 22, 4, ST_BLACK);
        st_text(x + tx + 6, y + top + 1, &st_font_small_bold, p->first, ST_WHITE);
        st_triangle(x + fx - 7, y + top + 22, x + fx + 7, y + top + 22, x + fx, y + top + 31, ST_BLACK);
    }
}

void st_scene_face(int x, int y, const be_game_t *g, int citizen)
{
    uint8_t *px = st_canvas_pixels();
    art_face(s_work, g, citizen, 1000);
    for (int j = 0; j < ART_FACE * 2; j++)
        for (int i = 0; i < ART_FACE * 2; i++) {
            uint16_t c = s_work[j / 2 * ART_FACE + i / 2];
            int l = ((c >> 11) * 255 / 31 * 77 + (c >> 5 & 63) * 255 / 63 * 150 + (c & 31) * 255 / 31 * 29) >> 8;
            px[(y + j) * ST_W + x + i] = (uint8_t)curve(p_min(l * 9 / 8, 255));
        }
    st_box(x - 1, y - 1, ART_FACE * 2 + 2, ART_FACE * 2 + 2, 0, 2, ST_BLACK);
}

void st_scene_title(void)
{
    enum { OUT_H = TITLE_H * ST_W / TITLE_W };           // 425
    uint8_t *px = st_canvas_pixels();
    art_title(s_work, 5000);
    for (int i = 0; i < TITLE_W * TITLE_H; i++) {
        uint16_t c = s_work[i];
        s_a[i] = (uint8_t)(((c >> 11) * 255 / 31 * 77 + (c >> 5 & 63) * 255 / 63 * 150 + (c & 31) * 255 / 31 * 29) >> 8);
    }
    st_fill(0, 0, ST_W, ST_H, ST_BLACK);
    for (int y = 0; y < OUT_H; y++)
        for (int x = 0; x < ST_W; x++) {                 // 5/3 the size, smooth
            int u = x * (TITLE_W - 1) * 256 / (ST_W - 1), v = y * (TITLE_H - 1) * 256 / (OUT_H - 1), a = u & 255, b = v & 255;
            const uint8_t *p = &s_a[(v >> 8) * TITLE_W + (u >> 8)];
            int r = u >> 8 < TITLE_W - 1, d = v >> 8 < TITLE_H - 1 ? TITLE_W : 0;
            int l = ((p[0] * (256 - a) + p[r] * a) * (256 - b) + (p[d] * (256 - a) + p[d + r] * a) * b) >> 16;
            px[y * ST_W + x] = (uint8_t)(l < 26 ? 0 : p_min((l - 26) * 3 / 2, 255));
        }
}
