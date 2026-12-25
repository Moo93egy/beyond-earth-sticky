// Beyond Earth for the reTerminal Sticky - brings the game (st_app) and the board (st_board) together.
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "st_app.h"
#include "st_board.h"
#include "st_scene.h"
#include "st_ui.h"
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static const char TAG[] = "beyond-earth";

/* ---------------- storage ---------------- */
static nvs_handle_t s_nvs;
static bool s_store;

static void store_open(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {     // left by another firmware
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    s_store = e == ESP_OK && nvs_open("beyondearth", NVS_READWRITE, &s_nvs) == ESP_OK;
    if (!s_store) ESP_LOGE(TAG, "no storage: %s", esp_err_to_name(e));
}

static bool world_save(void)
{
    uint8_t *buf = heap_caps_malloc(sizeof(be_game_t), MALLOC_CAP_SPIRAM);
    if (!s_store || !buf) { free(buf); return false; }
    size_t n = be_save(&st_game, buf, sizeof(be_game_t));
    esp_err_t e = nvs_set_blob(s_nvs, "world", buf, n);
    if (e == ESP_OK) e = nvs_commit(s_nvs);
    free(buf);
    ESP_LOGI(TAG, "world saved, %u bytes: %s", (unsigned)n, esp_err_to_name(e));
    return e == ESP_OK;
}

static bool world_load(void)
{
    size_t n = 0;
    if (!s_store || nvs_get_blob(s_nvs, "world", NULL, &n) != ESP_OK || !n || n > 2 * sizeof(be_game_t)) return false;
    uint8_t *buf = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    bool ok = buf && nvs_get_blob(s_nvs, "world", buf, &n) == ESP_OK && be_load(&st_game, buf, n);
    free(buf);
    ESP_LOGI(TAG, "world of %u bytes: %s", (unsigned)n, ok ? "opened" : "not readable");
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
    if (st_nav.volume && st_app_target(x, y, pic)) st_board_play(k_touch);
}

/* ---------------- main ---------------- */
// The panel sits upside down in the case, so a picture that is not turned around is sent turned.
static uint8_t *s_canvas, *s_out, *s_last;       // s_out: for the panel now, s_last: what is on the glass
RTC_DATA_ATTR static int64_t s_slept_at;         // seconds, survives deep sleep together with the clock
RTC_DATA_ATTR static uint32_t s_slept;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static int64_t seconds(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec; }
static void *big(size_t n) { return heap_caps_aligned_calloc(64, 1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void wait_panel(void) { while (!st_panel_idle()) vTaskDelay(pdMS_TO_TICKS(10)); }

static void go_sleep(void)
{
    wait_panel();
    if (st_wants.settings) settings_save();
    world_save();
    st_ui_sleep(&st_game, &st_nav);
    st_canvas_to_gray4(s_canvas, s_out, !st_nav.flip);
    st_panel_gray4(s_out, 0);
    s_slept_at = seconds();
    s_slept = 0xBE5EEDu;
    st_board_sleep();
}

static void picture(bool full)
{
    int64_t t0 = now_ms();
    uint32_t pic = st_app_draw();
    st_canvas_to_mono(s_canvas, s_out, !st_nav.flip);
    ESP_LOGI(TAG, "picture %u drawn in %d ms", (unsigned)pic, (int)(now_ms() - t0));
    if (!full && !memcmp(s_out, s_last, ST_MONO_BYTES)) { st_panel_same(pic); return; }
    uint8_t *t = s_out; s_out = s_last; s_last = t;
    st_panel_mono(s_last, pic, full);
}

void app_main(void)
{
    bool woke = false;
    ESP_ERROR_CHECK(st_board_init(&woke));
    ESP_LOGI(TAG, "Beyond Earth, world of %u bytes, %s", (unsigned)sizeof(be_game_t), woke ? "back from sleep" : "started");
    store_open();
    uint16_t *work = big(ST_SCENE_WORK_BYTES);
    uint8_t *a = big(ST_SCENE_PLANE_BYTES), *b = big(ST_SCENE_PLANE_BYTES), *map = big((size_t)ST_MAP_W * ST_MAP_H);
    s_canvas = big(ST_CANVAS_BYTES);
    s_out = big(ST_GRAY4_BYTES);
    s_last = big(ST_GRAY4_BYTES);
    if (!work || !a || !b || !map || !s_canvas || !s_out || !s_last) { ESP_LOGE(TAG, "no memory, is the PSRAM on?"); return; }
    st_canvas_use(s_canvas);
    st_scene_init(work, a, b, map);
    ESP_ERROR_CHECK(st_panel_init());

    st_app_begin();
    settings_load();
    bool loaded = world_load();
    if (!woke) {
        st_ui_splash(&st_game, loaded);
        st_canvas_to_gray4(s_canvas, s_out, !st_nav.flip);
        st_panel_gray4(s_out, 0);
    }
    ESP_ERROR_CHECK(st_input_init(finger_down));
    st_app_start(loaded, esp_random(), now_ms());
    if (woke && s_slept == 0xBE5EEDu && loaded) {
        int64_t rest = seconds() - s_slept_at;
        if (rest > 0) st_app_rested((uint32_t)(rest / 60));
    }
    s_slept = 0;
    st_nav.battery = st_board_battery();
    wait_panel();
    if (!woke) vTaskDelay(pdMS_TO_TICKS(1500));  // the title deserves a moment
    ESP_LOGI(TAG, "free: internal %u, PSRAM %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    bool first = true;
    uint32_t shown = 0;
    int64_t battery_at = now_ms();
    for (;;) {
        st_event_t e;
        bool any = st_board_event(&e, 20);
        int64_t now = now_ms();
        for (; any; any = st_board_event(&e, 0)) {
            switch (e.kind) {
            case ST_EV_TOUCH: {
                int x0 = e.x0, y0 = e.y0, x1 = e.x1, y1 = e.y1;
                turned(&x0, &y0);
                turned(&x1, &y1);
                st_app_touch(x0, y0, x1, y1, e.pic, now);
                break;
            }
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
        bool draw = st_app_tick(now);
        if (st_wants.sfx) { play(st_wants.sfx); st_wants.sfx = 0; }
        if (st_wants.sleep) go_sleep();
        if (st_panel_idle()) {
            uint32_t glass = st_panel_glass();
            if (glass != shown) { shown = glass; st_app_shown(glass, now); }
            if (draw) {
                picture(first || st_wants.clean);
                first = st_wants.clean = false;
            }
        }
        if (st_wants.save) { st_wants.save = false; if (!world_save()) st_app_toast("Could not save"); }
        if (st_wants.settings) { st_wants.settings = false; settings_save(); }
    }
}
