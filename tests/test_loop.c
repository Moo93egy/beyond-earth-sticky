// The main loop of main.c on a PC, with a clock, a finger and a panel that takes its time. Drawing takes MS_DRAW, or in
// "times" as long as it takes this PC, times SLOWER. The panel's times are those other Sticky projects report.
#include "be_paint.h"
#include "st_app.h"
#include "st_board.h"
#include "st_scene.h"
#include "st_ui.h"
#include <setjmp.h>
#include <string.h>
#include <time.h>

bool g_talk;
static int64_t s_us;                                        // the clock
static int s_bad;
#define CHECK(x) do { if (!(x)) { s_bad++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static double pc_ms(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static double s_slower;                                     // 0: MS_DRAW for each picture
#define MS_DRAW 60
static int64_t s_draws;
static void charge(double pc, int fixed) { s_us += (int64_t)((s_slower > 0 ? pc * s_slower : fixed) * 1000); }
static uint32_t slow_draw(void) { double t = pc_ms(); uint32_t p = st_app_draw(); charge(pc_ms() - t, MS_DRAW); s_draws++; return p; }
static void slow_mono(const uint8_t *px, uint8_t *out, bool flip) { double t = pc_ms(); st_canvas_to_mono(px, out, flip); charge(pc_ms() - t, 0); }
#ifndef OLD
static void slow_prepare(int64_t now) { double t = pc_ms(); st_app_prepare(now); charge(pc_ms() - t, 0); }
#define st_app_prepare slow_prepare
#endif
#define st_app_draw slow_draw
#define st_canvas_to_mono slow_mono
#include "../main/main.c"

/* the panel */
static const uint8_t *s_bits;
static uint8_t s_copy[ST_MONO_BYTES], s_glass_bits[ST_MONO_BYTES];
static uint32_t s_pic_on, s_pic_now;
static int64_t s_ready;                                     // when the panel is done, 0: idle
static int s_part, s_len, s_fulls;
static void panel_look(void)
{
    if (!s_ready || s_us < s_ready) return;
    s_ready = 0;
    if (s_len == ST_MONO_BYTES) CHECK(!memcmp(s_bits, s_copy, ST_MONO_BYTES));    // nobody drew into the picture meanwhile
    memcpy(s_glass_bits, s_copy, ST_MONO_BYTES);
    s_pic_on = s_pic_now;
}
static void show(const uint8_t *bits, uint32_t pic, bool full, int us)
{
    panel_look();
    CHECK(!s_ready);
    CHECK(pic >= s_pic_on);
    s_bits = bits;
    s_pic_now = pic;
    s_part = full ? 0 : s_part + 1;
    s_fulls += full;
    s_ready = s_us + us;
}
bool st_panel_idle(void) { panel_look(); return !s_ready; }
uint32_t st_panel_glass(void) { return s_pic_on; }
int st_panel_partials(void) { return s_part; }
void st_panel_same(uint32_t pic) { CHECK(!s_ready); s_pic_on = pic; }
void st_panel_gray4(const uint8_t *bits, uint32_t pic) { s_len = 0; show(bits, pic, true, 2000000); }
#ifdef OLD
void st_panel_mono(const uint8_t *bits, uint32_t pic, bool full)
{
    s_len = ST_MONO_BYTES;
    memcpy(s_copy, bits, ST_MONO_BYTES);
    show(bits, pic, full, full ? 1800000 : 470000 + 4 * 48000 * 8 / 10);       // both planes before and after, 10 MHz
}
#else
void st_panel_mono(const uint8_t *bits, uint32_t pic, bool full, int y0, int y1)
{
    static int old0, old1;
    if (full) { y0 = 0; y1 = ST_H; }
    CHECK(y0 >= 0 && y0 < y1 && y1 <= ST_H);
    int a = old1 > old0 ? p_min(old0, y0) : y0, b = p_max(old1, y1);
    s_len = ST_MONO_BYTES;
    memcpy(s_copy + y0 * 100, bits + y0 * 100, (size_t)(y1 - y0) * 100);
    CHECK(!memcmp(s_copy, bits, ST_MONO_BYTES));            // the other rows really are the same
    show(bits, pic, full, full ? 1800000 : 470000 + 2 * (b - a) * 100 * 8 / 20);
    old0 = full ? 0 : y0; old1 = full ? 0 : y1;
}
#endif

/* the finger: down for some time, at a place that a hit area of the picture on the glass has */
typedef struct { int64_t at, up; int x, y; uint32_t pic; bool down; } finger_t;
static finger_t s_f;
static jmp_buf s_end;
static void (*s_down)(int, int, uint32_t);
static bool (*s_script)(int n);                             // sets the next finger
static int s_n;
int64_t esp_timer_get_time(void) { return s_us; }
void vTaskDelay(int ticks) { s_us += ticks * 1000; }
bool st_board_event(st_event_t *e, int wait_ms)
{
    int64_t until = s_us + wait_ms * 1000;
    if (!s_f.down && !s_f.up) { if (!s_script(s_n++)) longjmp(s_end, 1); }
    int64_t next = s_f.down ? s_f.up : s_f.at;
    if (next > until) { s_us = until; return false; }
    if (next > s_us) s_us = next;
    if (!s_f.down) {
        panel_look();
        s_f.down = true;
        s_f.pic = s_pic_on;
        s_down(s_f.x, s_f.y, s_f.pic);
#ifdef OLD
        return st_board_event(e, 0);
#else
        *e = (st_event_t){ ST_EV_PRESS, (int16_t)s_f.x, (int16_t)s_f.y, 0, 0, s_f.pic, s_f.at / 1000, s_f.at / 1000 };
        return true;
#endif
    }
    *e = (st_event_t){ ST_EV_TOUCH, (int16_t)s_f.x, (int16_t)s_f.y, (int16_t)s_f.x, (int16_t)s_f.y, s_f.pic, s_f.at / 1000, s_f.up / 1000 };
    s_f.down = false;
    s_f.up = 0;
    return true;
}
bool st_board_finger(void) { return s_f.down; }
esp_err_t st_board_init(bool *woke) { *woke = false; return 0; }
esp_err_t st_panel_init(void) { return 0; }
esp_err_t st_input_init(void (*f)(int, int, uint32_t)) { s_down = f; return 0; }
void st_board_play(const st_tone_t *m) { (void)m; }
int st_board_battery(void) { return 80; }
bool st_board_powered(void) { return true; }
void st_board_sleep(void) { CHECK(!"sleep"); longjmp(s_end, 1); }

static void tap(int after_ms, int x, int y) { s_f = (finger_t){ s_us + after_ms * 1000, s_us + (after_ms + 120) * 1000, x, y, 0, false }; }

// any finger anywhere, also much faster than the panel
static bool wild(int n) { tap(20 + rand() % (n % 40 < 20 ? 400 : 3000), rand() % ST_W, rand() % ST_H); if (st_wants.sleep) st_wants.sleep = false; return n < 1500; }

// Into the town, its menu and back, one touch after the answer to the last one has been read. What it prints is main.c's own line.
static bool visit(int n)
{
    int x, y, home = 0;
    if (n == 0) { st_nav.depth = 0; st_nav.help_seen = ~0u; st_nav.speed = 0; be_init_world(&st_game, 7, 0, 0, 0); for (int i = 0; i < 200; i++) { be_step(&st_game); st_game.decision = 0; } }
    for (int i = 0; i < BE_CITIES; i++) if (st_game.city[i].used && st_game.city[i].owner == BE_PLAYER) { home = i; break; }
    st_scene_map_city(&st_game, home, &x, &y);
    if (n < 2) { tap(3000, 780, 100); return true; }
    if (n == 2) { g_talk = false; }
    static const char *const what[6] = { "pick a city", "open the town", "open its menu", "back to the town", "next person", "back to the map" };
    if (n > 3 && n < 9) printf("  ^ %s\n", what[n - 3]);
    if (n == 8) { tap(3000, 780, 100); return true; }
    if (n > 8) return false;
    switch (n - 2) {
    case 0: case 1: tap(3000, x, y + 52); break;
    case 2: tap(3000, 735, 420); break;
    case 4: tap(3000, 735, 240); break;
    default: tap(3000, 30, 20); break;
    }
    g_talk = true;
    return true;
}

int main(int argc, char **argv)
{
    static uint8_t none;
    (void)none;
    srand(5);
    bool times = argc > 1 && !strcmp(argv[1], "times");
    s_script = times ? visit : wild;
    if (times) s_slower = argc > 2 ? atof(argv[2]) : 160;
    if (!setjmp(s_end)) app_main();
    if (times) return 0;
    CHECK(s_draws > 300);
    printf("%s (%d pictures drawn, %u numbers on the glass, %d full ones, %.0f minutes)\n", s_bad ? "loop tests FAILED" : "loop tests passed", (int)s_draws, (unsigned)s_pic_on, s_fulls, (double)s_us / 6e7);
    return s_bad != 0;
}
