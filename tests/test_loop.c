// The main loop of main.c on a PC, with a clock, a finger and a panel that takes its time. Drawing takes MS_DRAW, or in
// "times" as long as it takes this PC, times SLOWER. The panel's times are those other Sticky projects report.
#include "be_paint.h"
#include "st_app.h"
#include "st_board.h"
#include "st_scene.h"
#include "st_ui.h"
#include <setjmp.h>
#include <string.h>
#include <sys/time.h>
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
static int t_clock(struct timeval *t, void *z) { (void)z; t->tv_sec = s_us / 1000000; t->tv_usec = s_us % 1000000; return 0; }
#define gettimeofday t_clock
#include "../main/main.c"

/* storage */
bool g_store;
static struct { char key[12]; uint8_t *b; size_t n; } s_blob[4];
esp_err_t t_set(const char *key, const void *b, size_t n)
{
    int i = 0;
    while (g_store && i < 3 && s_blob[i].key[0] && strcmp(s_blob[i].key, key)) i++;
    if (!g_store) return 1;
    snprintf(s_blob[i].key, sizeof(s_blob[i].key), "%s", key);
    s_blob[i].b = realloc(s_blob[i].b, n);
    memcpy(s_blob[i].b, b, s_blob[i].n = n);
    return 0;
}
esp_err_t t_get(const char *key, void *b, size_t *n)
{
    for (int i = 0; g_store && i < 4; i++) if (!strcmp(s_blob[i].key, key) && s_blob[i].n <= *n) { memcpy(b, s_blob[i].b, *n = s_blob[i].n); return 0; }
    return 1;
}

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
    CHECK(!pic || pic >= s_pic_on);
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
static st_start_t s_how;
static int s_inputs, s_battery = 80;
static int64_t s_key_at;                                    // a button goes down
esp_err_t st_board_init(st_start_t *how) { *how = s_how; return 0; }
bool st_board_key(void) { return s_key_at && s_us >= s_key_at; }
bool st_board_launched(void) { return true; }
esp_err_t st_panel_init(void) { return 0; }
esp_err_t st_input_init(void (*f)(int, int, uint32_t)) { s_down = f; s_inputs++; return 0; }
void st_board_play(const st_tone_t *m) { (void)m; }
int st_board_battery(void) { return s_battery; }
bool st_board_powered(void) { return true; }
static bool s_may_sleep;
static uint32_t s_sleep_s;
void st_board_sleep(uint32_t seconds) { CHECK(s_may_sleep); s_sleep_s = seconds; while (!st_panel_idle()) vTaskDelay(1); longjmp(s_end, 2); }
void st_board_launcher(void) { CHECK(s_may_sleep); longjmp(s_end, 3); }

static void tap(int after_ms, int x, int y) { s_f = (finger_t){ s_us + after_ms * 1000, s_us + (after_ms + 120) * 1000, x, y, 0, false }; }

// any finger anywhere, also much faster than the panel
static bool wild(int n) { tap(20 + rand() % (n % 40 < 20 ? 400 : 3000), rand() % ST_W, rand() % ST_H); if (st_wants.sleep) st_wants.sleep = false; if (st_wants.launcher) st_wants.launcher = false; return n < 1500; }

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

// Sleep: what ends it, how long it lasts, what the world has done and which picture is on the glass.
static bool once(int n) { if (n == 0) { tap(500, 780, 100); return true; } return false; }
static bool to_sleep(int n) { if (n == 0) { tap(500, 780, 100); return true; } st_wants.sleep = true; tap(500, 780, 100); return n < 9; }
static bool to_launcher(int n) { if (n == 0) { tap(500, 780, 100); return true; } st_wants.launcher = true; tap(500, 780, 100); return n < 9; }
static int boot(st_start_t how, bool (*script)(int))          // 1: awake, 2: asleep again, 3: launcher
{
    s_how = how; s_script = script; s_n = 0; s_inputs = 0; s_ready = 0; s_next = 0; s_pic_on = s_pic_now = 0; s_sleep_s = 0;
    s_f = (finger_t){ 0 };
    int r = setjmp(s_end);
    if (!r) app_main();
    return r;
}
static void naps(void)
{
    g_store = s_may_sleep = true;
    be_init_world(&st_game, 11, 0, 0, 0);
    st_nav.speed = 1;
    store_open();
    CHECK(world_save());
    settings_save();
    CHECK(boot(ST_START, to_sleep) == 2 && s_sleep_s > 290 && s_sleep_s <= 302);
    uint32_t m0 = st_game.months, woke = 0, flips = 0;
    int64_t t0 = s_us;
    while (s_sleep_s && woke < 50) {                          // the clock wakes it again and again
        s_us += (int64_t)s_sleep_s * 1000000 + 1500000;
        uint32_t before = st_game.months;
        CHECK(boot(ST_WOKE_TIMER, NULL) == 2 && !s_inputs);
        woke++;
        CHECK(st_game.months == m0 + woke || st_game.decision);
        flips += st_game.months != before;
        CHECK(s_sleep_s <= 302);
    }
    CHECK(woke == 24 || st_game.decision || st_game.ext.ended == 1);
    CHECK(flips + 1 >= woke);
    CHECK((s_us - t0) / 1000000 < 24 * 300 + 60);              // no drift
    uint32_t m1 = st_game.months;
    s_us += 86400000000LL;
    CHECK(boot(ST_WOKE_KEY, once) == 1 && s_inputs == 1);       // a day later: the world of the last picture
    CHECK(st_game.months == m1);
    printf("asleep: %u pictures, %u months, %s\n", (unsigned)woke, (unsigned)(m1 - m0), st_game.decision ? "then a question" : "then two years were over");

    st_game.decision = 0; st_game.ext.ended = 0; world_save();
    CHECK(boot(ST_START, to_sleep) == 2 && s_sleep_s);
    s_us += 302000000; s_key_at = s_us + 900000;               // a button goes down while the panel draws
    CHECK(boot(ST_WOKE_TIMER, once) == 1 && s_inputs == 1);
    s_key_at = 0;

    st_game.decision = 0; world_save();                        // the launcher came in between: at a button, then no more clock
    CHECK(boot(ST_START, to_sleep) == 2 && s_sleep_s);
    s_us += 100000000;
    CHECK(boot(ST_WOKE_LOST, to_sleep) == 2 && s_inputs == 1 && !s_sleep_s);
    s_us += 900000000;
    CHECK(boot(ST_WOKE_LOST, once) == 1 && s_inputs == 1);
    st_game.decision = 0; world_save();                        // and at the clock
    CHECK(boot(ST_START, to_sleep) == 2 && s_sleep_s);
    s_us += (int64_t)s_sleep_s * 1000000 + 9000000;
    CHECK(boot(ST_WOKE_LOST, NULL) == 2 && !s_inputs && !s_sleep_s);

    s_battery = 5;
    CHECK(boot(ST_START, to_sleep) == 2 && !s_sleep_s);
    s_battery = 80;
    CHECK(boot(ST_START, to_sleep) == 2 && s_sleep_s);
    s_us = 5000000;                                            // the power was off: the clock starts again
    m0 = st_game.months;
    CHECK(boot(ST_WOKE_LOST, once) == 1 && s_inputs == 1);
    CHECK(st_game.months <= m0 + 1);
    CHECK(boot(ST_START, to_launcher) == 3);
}

const char *__asan_default_options(void);
const char *__asan_default_options(void) { return "detect_leaks=0"; }      // app_main never frees, and here it starts many times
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
    printf("awake: %d pictures drawn, %u numbers on the glass, %d full ones, %.0f minutes\n", (int)s_draws, (unsigned)s_pic_on, s_fulls, (double)s_us / 6e7);
    naps();
    puts(s_bad ? "loop tests FAILED" : "loop tests passed, awake and asleep");
    return s_bad != 0;
}
