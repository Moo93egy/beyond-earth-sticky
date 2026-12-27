// Beyond Earth for the reTerminal Sticky - brings the game (st_app) and the board (st_board) together.
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "st_app.h"
#include "st_board.h"
#include "st_scene.h"
#include "st_slots.h"
#include "st_ui.h"
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static const char TAG[] = "beyond-earth";

/* ---------------- storage ---------------- */
// The world has a partition of its own. A launcher that installs several firmwares makes that partition too, but shares
// one small NVS between all of them: a world does not fit there twice, as NVS needs to replace it. NVS only gets the
// settings, and the world if there is no partition.
static nvs_handle_t s_nvs;
static bool s_store, s_own;
static st_slots_t s_slots;

static bool part_read(void *p, uint32_t at, void *to, size_t n) { return esp_partition_read(p, at, to, n) == ESP_OK; }
static bool part_write(void *p, uint32_t at, const void *from, size_t n) { return esp_partition_write(p, at, from, n) == ESP_OK; }
static bool part_erase(void *p, uint32_t at, size_t n) { return esp_partition_erase_range(p, at, n) == ESP_OK; }

static void store_open(void)
{
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "be_world");
    if (p) s_slots = (st_slots_t){ part_read, part_write, part_erase, (void *)p, p->size };
    s_own = p && st_slots_room(&s_slots) >= sizeof(be_game_t);

    const esp_partition_t *app = esp_ota_get_running_partition();
    bool alone = app && app->subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY;     // else NVS holds what is not ours
    esp_err_t e = nvs_flash_init();
    if (alone && (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND)) {   // left by another firmware
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    s_store = e == ESP_OK && nvs_open("beyondearth", NVS_READWRITE, &s_nvs) == ESP_OK;
    ESP_LOGI(TAG, "world in %s, NVS: %s", s_own ? "its partition" : "NVS", esp_err_to_name(e));
}

static bool world_save(void)
{
    uint8_t *buf = heap_caps_malloc(sizeof(be_game_t), MALLOC_CAP_SPIRAM);
    if (!buf) return false;
    size_t n = be_save(&st_game, buf, sizeof(be_game_t));
    bool ok = s_own ? st_slots_save(&s_slots, buf, n)
                    : s_store && nvs_set_blob(s_nvs, "world", buf, n) == ESP_OK && nvs_commit(s_nvs) == ESP_OK;
    free(buf);
    ESP_LOGI(TAG, "world of %u bytes: %s", (unsigned)n, ok ? "saved" : "NOT saved");
    return ok;
}

static bool world_load(void)
{
    size_t n = 2 * sizeof(be_game_t);
    uint8_t *buf = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (!buf) return false;
    if (s_own) n = st_slots_load(&s_slots, buf, n);
    else if (!s_store || nvs_get_blob(s_nvs, "world", buf, &n) != ESP_OK) n = 0;
    bool ok = n && be_load(&st_game, buf, n);
    free(buf);
    ESP_LOGI(TAG, "world of %u bytes: %s", (unsigned)n, ok ? "opened" : "none or not readable");
    return ok;
}

typedef struct { uint8_t size, speed, last_speed, volume, autosleep, flip; uint32_t help; mv_run_t runs[MV_RUNS_KEPT]; } settings_t;

static void settings_save(void)
{
    settings_t s = { sizeof(s), (uint8_t)st_nav.speed, (uint8_t)st_nav.last_speed, (uint8_t)st_nav.volume, (uint8_t)st_nav.autosleep,
                     (uint8_t)st_nav.flip, st_nav.help_seen, { { 0 } } };
    memcpy(s.runs, st_nav.runs, sizeof(s.runs));
    if (s_store && nvs_set_blob(s_nvs, "settings", &s, sizeof(s)) == ESP_OK) nvs_commit(s_nvs);
}
static void settings_load(void)
{
    settings_t s;
    size_t n = sizeof(s);
    if (!s_store || nvs_get_blob(s_nvs, "settings", &s, &n) != ESP_OK || n != sizeof(s) || s.size != sizeof(s)) return;
    st_nav.speed = s.speed & 3;
    st_nav.last_speed = s.last_speed & 3 ? s.last_speed & 3 : 1;
    st_nav.volume = s.volume != 0;
    st_nav.autosleep = s.autosleep % 3;
    st_nav.flip = s.flip != 0;
    st_nav.help_seen = s.help;
    memcpy(st_nav.runs, s.runs, sizeof(s.runs));
}

/* ---------------- sound ---------------- */
static const st_tone_t k_touch[] = { { 2400, 12 }, { 0, 0 } };           // at once, long before the picture can change
static const st_tone_t k_ok[] = { { 1319, 30 }, { 1976, 40 }, { 0, 0 } };
static const st_tone_t k_deny[] = { { 440, 120 }, { 0, 0 } };
static const st_tone_t k_event[] = { { 1047, 70 }, { 1319, 70 }, { 1568, 110 }, { 0, 0 } };
static const st_tone_t k_space[] = { { 784, 80 }, { 1047, 80 }, { 1568, 80 }, { 2093, 160 }, { 0, 0 } };
static const st_tone_t k_war[] = { { 392, 120 }, { 294, 180 }, { 0, 0 } };
static const st_tone_t k_fanfare[] = { { 1047, 90 }, { 1047, 60 }, { 1319, 90 }, { 1568, 120 }, { 0, 40 }, { 1319, 80 }, { 2093, 220 }, { 0, 0 } };
static const st_tone_t k_launch[] = { { 220, 90 }, { 262, 90 }, { 330, 90 }, { 440, 90 }, { 659, 90 }, { 988, 90 }, { 1480, 90 }, { 2217, 160 }, { 0, 0 } };

static void play(int sfx)
{
    switch (sfx) {                               // simple touches have clicked already
    case MV_SFX_OK: st_board_play(k_ok); break;
    case MV_SFX_DENY: st_board_play(k_deny); break;
    case MV_SFX_EVENT: st_board_play(k_event); break;
    case MV_SFX_SPACE: st_board_play(k_space); break;
    case MV_SFX_WAR: st_board_play(k_war); break;
    case MV_SFX_FANFARE: st_board_play(k_fanfare); break;
    case MV_SFX_LAUNCH: st_board_play(k_launch); break;
    default: break;
    }
}

static void turned(int *x, int *y) { if (st_nav.flip) { *x = ST_W - 1 - *x; *y = ST_H - 1 - *y; } }

static void finger_down(int x, int y, uint32_t pic)              // called by the input task
{
    turned(&x, &y);
    if (st_app_click(x, y, pic) && st_nav.volume) st_board_play(k_touch);
}

/* ---------------- main ---------------- */
// The panel sits upside down in the case, so a picture that is not turned around is sent turned.
static uint8_t *s_canvas, *s_out, *s_last;       // s_out: for the panel now, s_last: what is on the glass
// Survives deep sleep and the reset at its end, together with the clock. The world is not saved again while it sleeps:
// each new sleep picture steps the saved world on by all the months since then, so it always comes out the same.
#define SLEPT 0xBE5EEE5u
RTC_NOINIT_ATTR static struct { uint32_t slept, lost; int64_t at, due; } s_rest;   // seconds; lost = SLEPT: a launcher came in between

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static int64_t seconds(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec; }
static void *big(size_t n) { return heap_caps_aligned_calloc(64, 1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void wait_panel(void) { while (!st_panel_idle()) vTaskDelay(pdMS_TO_TICKS(10)); }

static void sleep_picture(void)
{
    st_ui_sleep(&st_game, &st_nav);
    st_canvas_to_gray4(s_canvas, s_out, !st_nav.flip);
    st_panel_gray4(s_out, 0);
}

static void sleep_on(void)                       // until a button is pressed or the picture is out of date
{
    int64_t rest = seconds() - s_rest.at;
    uint32_t next = st_app_rest_next((uint32_t)(rest / 60));
    if (s_rest.lost == SLEPT || (st_nav.battery >= 0 && st_nav.battery <= 5)) next = 0;     // no launcher on the glass every 5 minutes
    s_rest.due = next ? (rest / 60 + next) * 60 + 2 : 0;       // 2: the month must be over by then
    s_rest.slept = SLEPT;
    st_board_sleep(next ? (uint32_t)(s_rest.due - rest) : 0);
}

static void go_sleep(void)
{
    wait_panel();
    if (st_wants.settings) settings_save();
    world_save();
    sleep_picture();
    s_rest.at = seconds();
    sleep_on();
}

static void go_launcher(void)
{
    wait_panel();
    if (st_wants.settings) settings_save();
    world_save();
    st_board_launcher();
}

// The next picture is drawn as soon as there is something new, also while the panel still works on the one before. If
// more happens until the panel is free, it is drawn again: the panel only ever gets the newest.
static uint32_t s_next;                          // the picture that waits in s_out, 0 = none

static void draw(void)
{
    int64_t t0 = now_ms();
    s_next = st_app_draw();
    int64_t t1 = now_ms();
    st_canvas_to_mono(s_canvas, s_out, !st_nav.flip);
    ESP_LOGI(TAG, "picture %u drawn in %d ms, dots in %d ms", (unsigned)s_next, (int)(t1 - t0), (int)(now_ms() - t1));
}

static void send(bool full)                      // the panel is idle
{
    enum { ROW = ST_W / 8 };
    int y0 = 0, y1 = ST_H;
    while (y0 < y1 && !memcmp(s_out + y0 * ROW, s_last + y0 * ROW, ROW)) y0++;
    while (y1 > y0 && !memcmp(s_out + (y1 - 1) * ROW, s_last + (y1 - 1) * ROW, ROW)) y1--;
    uint32_t pic = s_next;
    s_next = 0;
    st_app_sent(pic);
    if (!full && y0 == y1) { st_panel_same(pic); return; }
    uint8_t *t = s_out; s_out = s_last; s_last = t;
    st_panel_mono(s_last, pic, full, y0, y1);
}

void app_main(void)
{
    st_start_t how = ST_START;
    ESP_ERROR_CHECK(st_board_init(&how));
    int64_t rest = s_rest.slept == SLEPT ? seconds() - s_rest.at : -1;       // the clock starts at 0 when the power was off
    s_rest.slept = 0;
    if (how == ST_START || rest < 0) { how = ST_START; rest = -1; s_rest.lost = 0; }
    if (how == ST_WOKE_LOST) { s_rest.lost = SLEPT; how = s_rest.due && rest >= s_rest.due ? ST_WOKE_TIMER : ST_WOKE_KEY; }
    bool woke = how != ST_START;
    static const char *const k_how[] = { "started", "woken by a button", "woken by the clock" };
    ESP_LOGI(TAG, "Beyond Earth, world of %u bytes, %s, slept %d s%s", (unsigned)sizeof(be_game_t), k_how[how], (int)rest, s_rest.lost ? ", came through a launcher" : "");
    store_open();
    uint16_t *work = big(ST_SCENE_WORK_BYTES);
    uint8_t *a = big(ST_SCENE_PLANE_BYTES), *b = big(ST_SCENE_PLANE_BYTES), *map = big((size_t)ST_MAP_W * ST_MAP_H);
    uint8_t *town = big(ST_SCENE_PLANE_BYTES), *shore = big((size_t)ST_MAP_W * ST_MAP_H);
    s_canvas = big(ST_CANVAS_BYTES);
    s_out = big(ST_GRAY4_BYTES);
    s_last = big(ST_GRAY4_BYTES);
    if (!work || !a || !b || !map || !town || !shore || !s_canvas || !s_out || !s_last) { ESP_LOGE(TAG, "no memory, is the PSRAM on?"); return; }
    st_canvas_use(s_canvas);
    st_scene_init(work, a, b, map, town, shore);
    ESP_ERROR_CHECK(st_panel_init());

    st_app_begin();
    settings_load();
    bool loaded = world_load();
    if (!woke) {
        st_ui_splash(&st_game, loaded);
        st_canvas_to_gray4(s_canvas, s_out, !st_nav.flip);
        st_panel_gray4(s_out, 0);
    }
    st_app_start(loaded, esp_random(), now_ms());
    st_nav.battery = st_board_battery();
    st_nav.launched = st_board_launched();
    if (rest > 0 && loaded) st_app_rested((uint32_t)(rest / 60));
    if (how == ST_WOKE_TIMER && loaded) {
        bool key = st_board_key();
        if (!key) {
            sleep_picture();
            while (!st_panel_idle() && !key) { vTaskDelay(pdMS_TO_TICKS(10)); key = st_board_key(); }
        }
        if (!key) sleep_on();
    }
    ESP_ERROR_CHECK(st_input_init(finger_down));
    wait_panel();
    if (!woke) vTaskDelay(pdMS_TO_TICKS(1500));  // the title deserves a moment
    ESP_LOGI(TAG, "free: internal %u, PSRAM %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    bool first = true;
    uint32_t shown = 0;
    int64_t battery_at = now_ms(), tap_at = 0, obeyed_at = 0, drawn_at = 0, sent_at = 0;     // of the first touch that waits for its picture
    uint32_t tap_pic = 0;
    bool prepare = false;
    for (;;) {
        st_event_t e;
        bool any = st_board_event(&e, s_next ? 3 : 20);
        int64_t now = now_ms();
        for (; any; any = st_board_event(&e, 0)) {
            int x0 = e.x0, y0 = e.y0, x1 = e.x1, y1 = e.y1;
            switch (e.kind) {
            case ST_EV_PRESS:
                turned(&x0, &y0);
                if (st_app_press(x0, y0, e.pic, now) && !tap_at) { tap_at = e.down_ms; obeyed_at = now; tap_pic = 0; }
                break;
            case ST_EV_TOUCH:
                turned(&x0, &y0);
                turned(&x1, &y1);
                if (st_app_touch(x0, y0, x1, y1, e.pic, now) && !tap_at) { tap_at = e.down_ms; obeyed_at = now; tap_pic = 0; }
                break;
            case ST_EV_AI: st_app_button(ST_BTN_AI, now); break;
            case ST_EV_UP: st_app_button(st_nav.flip ? ST_BTN_DOWN : ST_BTN_UP, now); break;
            case ST_EV_DOWN: st_app_button(st_nav.flip ? ST_BTN_UP : ST_BTN_DOWN, now); break;
            case ST_EV_AI_HOLD: st_wants.sleep = true; break;
            }
        }
        if (now - battery_at > 60000) {
            battery_at = now;
            int was = st_nav.battery;
            st_nav.battery = st_board_battery();
            if (!st_board_powered() && st_nav.battery >= 0) {
                if (st_nav.battery <= 2) st_wants.sleep = true;      // the world must not be lost
                else if (was > 10 && st_nav.battery <= 10) { st_wants.save = true; st_app_toast("Battery low, world saved"); }
            }
        }
        if (!st_board_powered() && st_app_may_sleep(now)) st_wants.sleep = true;
        if (st_board_finger()) st_app_finger(now);
        bool news = st_app_tick(now);
        if (st_wants.sfx) { play(st_wants.sfx); st_wants.sfx = 0; }
        if (st_wants.launcher) go_launcher();
        if (st_wants.sleep) go_sleep();
        bool idle = st_panel_idle();
        if (idle) {
            uint32_t glass = st_panel_glass();
            if (glass != shown) {
                shown = glass;
                st_app_shown(glass, now);
                if (tap_pic && glass >= tap_pic) {
                    ESP_LOGI(TAG, "touch to picture: %d ms = finger %d + drawing %d + waiting %d + panel %d", (int)(now - tap_at),
                             (int)(obeyed_at - tap_at), (int)(drawn_at - obeyed_at), (int)(sent_at - drawn_at), (int)(now - sent_at));
                    tap_at = tap_pic = 0;
                }
            }
        }
        if (news) {
            draw();
            drawn_at = now_ms();
            idle = st_panel_idle();
        }
        if (idle) {
            bool clean = st_app_clean(st_panel_partials(), s_next, now);
            if (s_next) {
                sent_at = now_ms();
                if (tap_at && !tap_pic) tap_pic = s_next;
                send(first || st_wants.clean || clean);
                first = st_wants.clean = false;
                prepare = true;
            } else if (clean) st_panel_mono(s_last, st_panel_glass(), true, 0, ST_H);     // the same picture again, without the ghosts
            else if (prepare) prepare = false;
        } else if (prepare && !s_next) {                    // the panel is at work: time for what may be wanted next
            prepare = false;
            st_app_prepare(now);
        }
        if (st_wants.save && !st_board_finger()) {          // writing holds up the touch sensor
            st_wants.save = false;
            if (!world_save()) st_app_toast("Could not save");
        }
        if (st_wants.settings) { st_wants.settings = false; settings_save(); }
    }
}
