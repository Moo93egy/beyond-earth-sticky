// The reTerminal Sticky's hardware for this game.
// Pins, start-up order, panel settings, touch coordinates and the deep sleep sequence follow Seeed's open example
// "dashboard" (Seeed-Projects/OSHW-reTerminal-Sticky, MIT licence, see components/LICENSE-Seeed.txt).
#include "st_board.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>

#include "bq27220.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "epaper_panel.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_wake_stub.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gt911.h"
#include "soc/rtc.h"
#include "st_touch.h"

namespace {

constexpr char TAG[] = "board";
constexpr int W = 800, H = 480;

constexpr gpio_num_t AI = GPIO_NUM_4, UP = GPIO_NUM_5, DOWN = GPIO_NUM_6;
constexpr gpio_num_t POWER_HOLD = GPIO_NUM_45, POWER_LOCK = GPIO_NUM_46, CHARGER_OFF = GPIO_NUM_39, USB_POWER = GPIO_NUM_9;
constexpr gpio_num_t SENSOR_SCL = GPIO_NUM_0, SENSOR_SDA = GPIO_NUM_1;
constexpr gpio_num_t TOUCH_SCL = GPIO_NUM_2, TOUCH_SDA = GPIO_NUM_3, TOUCH_EN = GPIO_NUM_42, TOUCH_INT = GPIO_NUM_21, TOUCH_RST = GPIO_NUM_41;
constexpr gpio_num_t EPD_MOSI = GPIO_NUM_14, EPD_CLK = GPIO_NUM_13, EPD_MISO = GPIO_NUM_12, EPD_CS = GPIO_NUM_15, EPD_DC = GPIO_NUM_16,
                     EPD_RST = GPIO_NUM_17, EPD_BUSY = GPIO_NUM_18, EPD_EN = GPIO_NUM_47;
constexpr gpio_num_t SD_CS = GPIO_NUM_8, SD_EN = GPIO_NUM_10, MIC_EN = GPIO_NUM_38, BUZZER = GPIO_NUM_48;

esp_err_t output(gpio_num_t pin, int level)
{
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << pin;
    c.mode = GPIO_MODE_OUTPUT;
    ESP_RETURN_ON_ERROR(gpio_config(&c), TAG, "pin %d", pin);
    return gpio_set_level(pin, level);
}
esp_err_t input(gpio_num_t pin, bool pull_up)
{
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << pin;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = pull_up ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    return gpio_config(&c);
}
esp_err_t i2c_bus(i2c_port_num_t port, gpio_num_t sda, gpio_num_t scl, i2c_master_bus_handle_t *bus)
{
    i2c_master_bus_config_t c = {};
    c.i2c_port = port;
    c.sda_io_num = sda;
    c.scl_io_num = scl;
    c.clk_source = I2C_CLK_SRC_DEFAULT;
    c.glitch_ignore_cnt = 7;
    c.flags.enable_internal_pullup = 1;
    return i2c_new_master_bus(&c, bus);
}
esp_err_t i2c_device(i2c_master_bus_handle_t bus, uint8_t address, uint32_t hz, i2c_master_dev_handle_t *dev)
{
    i2c_device_config_t c = {};
    c.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    c.device_address = address;
    c.scl_speed_hz = hz;
    return i2c_master_bus_add_device(bus, &c, dev);
}

i2c_master_bus_handle_t s_sensors;
i2c_master_dev_handle_t s_gauge;

/* ---------------- buzzer ---------------- */
QueueHandle_t s_melodies;

void buzzer_task(void *)
{
    const st_tone_t *t;
    for (;;) {
        if (xQueueReceive(s_melodies, &t, portMAX_DELAY) != pdTRUE) continue;
        for (; t->ms; t++) {
            if (t->hz) {
                ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, t->hz);
                ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 256);
            } else ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
            vTaskDelay(pdMS_TO_TICKS(t->ms));
        }
        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    }
}

esp_err_t buzzer_init()
{
    ledc_timer_config_t t = {};
    t.speed_mode = LEDC_LOW_SPEED_MODE;
    t.timer_num = LEDC_TIMER_0;
    t.duty_resolution = LEDC_TIMER_10_BIT;
    t.freq_hz = 2400;
    t.clk_cfg = LEDC_AUTO_CLK;
    ESP_RETURN_ON_ERROR(ledc_timer_config(&t), TAG, "buzzer timer");
    ledc_channel_config_t c = {};
    c.gpio_num = BUZZER;
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = LEDC_CHANNEL_0;
    c.timer_sel = LEDC_TIMER_0;
    ESP_RETURN_ON_ERROR(ledc_channel_config(&c), TAG, "buzzer channel");
    s_melodies = xQueueCreate(3, sizeof(const st_tone_t *));
    return s_melodies && xTaskCreate(buzzer_task, "buzzer", 2560, nullptr, 4, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

/* ---------------- panel ---------------- */
seeed_epaper_panel_handle_t s_panel;
seeed_epaper_panel_model_t s_model = SEEED_EPAPER_PANEL_SSD1677;
TaskHandle_t s_panel_task;
std::atomic<bool> s_busy{false};
std::atomic<uint32_t> s_glass{0};
std::atomic<int> s_partials{0};
struct { const uint8_t *bits; uint32_t pic; bool full, gray4; int y0, y1; } s_job;
enum : uint32_t { JOB = 1, WAKE = 2 };            // what the panel task is told
constexpr int STANDBY_MS = 3000;

// The room's temperature chooses how the panel is driven. Without the sensor the controller uses its own.
bool temperature(float *celsius)
{
    i2c_master_dev_handle_t dev = nullptr;
    if (!s_sensors || i2c_device(s_sensors, 0x44, 100000, &dev) != ESP_OK) return false;
    const uint8_t measure = 0xFD;
    uint8_t d[6] = {};
    bool ok = i2c_master_transmit(dev, &measure, 1, 100) == ESP_OK;
    if (ok) {
        vTaskDelay(pdMS_TO_TICKS(12));
        ok = i2c_master_receive(dev, d, sizeof(d), 100) == ESP_OK;
    }
    i2c_master_bus_rm_device(dev);
    uint8_t crc = 0xFF;
    for (int i = 0; i < 2; i++) {
        crc ^= d[i];
        for (int k = 0; k < 8; k++) crc = static_cast<uint8_t>(crc & 0x80 ? crc << 1 ^ 0x31 : crc << 1);
    }
    if (!ok || crc != d[2]) return false;
    *celsius = -45.0f + 175.0f * static_cast<float>(d[0] << 8 | d[1]) / 65535.0f;
    return true;
}

void panel_task(void *)
{
    bool need_full = true, standby = false, was_gray4 = false, resting = false;
    int64_t warm_at = 0;
    const seeed_epaper_area_t all = { 0, 0, W, H };
    int old0 = 0, old1 = 0;                          // rows of the last quick picture: the controller still has to forget what was there before
    for (;;) {
        uint32_t told = 0;
        if (xTaskNotifyWait(0, UINT32_MAX, &told, standby ? pdMS_TO_TICKS(STANDBY_MS) : portMAX_DELAY) != pdTRUE) {
            // nothing new for a while: switch the panel's high voltage off. The SSD1677 does it by itself after four greys.
            standby = false;
            if (s_model == SEEED_EPAPER_PANEL_SSD1677 && was_gray4) continue;
            if (seeed_epaper_panel_standby(s_panel) == ESP_OK) resting = true;
            else need_full = true;
            continue;
        }
        // The high voltage takes a while to come back. A finger went down, so there will soon be a picture to show.
        if (resting && !need_full) {
            const int64_t w0 = esp_timer_get_time();
            if (seeed_epaper_panel_resume(s_panel) != ESP_OK) need_full = true;
            ESP_LOGI(TAG, "panel awake in %d ms", static_cast<int>((esp_timer_get_time() - w0) / 1000));
        }
        resting = false;
        standby = true;
        if (!(told & JOB)) continue;
        int64_t t0 = esp_timer_get_time();
        float c;
        if ((!warm_at || t0 - warm_at > 300000000LL) && temperature(&c)) { seeed_epaper_panel_set_external_temperature(s_panel, c); warm_at = t0; }
        esp_err_t e;
        bool full = s_job.full || need_full;
        if (s_job.gray4) {
            e = seeed_epaper_panel_write_bitmap_gray4(s_panel, &all, s_job.bits, W / 4);
            if (e == ESP_OK) e = seeed_epaper_panel_commit(s_panel, &all, SEEED_EPAPER_REFRESH_GRAY4);
        } else {
            auto show = [&](bool f) {
                const int y0 = f ? 0 : old1 > old0 ? std::min(old0, s_job.y0) : s_job.y0, y1 = f ? H : std::max(old1, s_job.y1);
                const seeed_epaper_area_t rows = { 0, static_cast<uint16_t>(y0), W, static_cast<uint16_t>(y1 - y0) };
                return seeed_epaper_panel_refresh_area(s_panel, &rows, s_job.bits + y0 * (W / 8), W / 8, SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB,
                                                       f ? SEEED_EPAPER_REFRESH_FULL : SEEED_EPAPER_REFRESH_PARTIAL);
            };
            e = show(full);
            if (e == ESP_OK) { old0 = full ? 0 : s_job.y0; old1 = full ? 0 : s_job.y1; }
            if (e != ESP_OK) { ESP_LOGW(TAG, "picture failed (%s), once more", esp_err_to_name(e)); e = show(full = true); old0 = old1 = 0; }
        }
        if (e != ESP_OK) ESP_LOGE(TAG, "panel: %s", esp_err_to_name(e));
        s_partials = s_job.gray4 || full ? 0 : s_partials + 1;
        was_gray4 = s_job.gray4;
        need_full = e != ESP_OK || s_job.gray4;
        ESP_LOGI(TAG, "picture %u: %s, rows %d to %d, %d ms", static_cast<unsigned>(s_job.pic), s_job.gray4 ? "greys" : full ? "full" : "partial", s_job.y0, s_job.y1,
                 static_cast<int>((esp_timer_get_time() - t0) / 1000));
        if (e == ESP_OK) s_glass = s_job.pic;
        s_busy = false;
    }
}

void panel_show(const uint8_t *bits, uint32_t pic, bool full, bool gray4, int y0 = 0, int y1 = H)
{
    s_job = { bits, pic, full, gray4, y0, y1 };
    s_busy = true;
    xTaskNotify(s_panel_task, JOB, eSetBits);
}

/* ---------------- touch and buttons ---------------- */
QueueHandle_t s_events;
i2c_master_bus_handle_t s_touch_bus;
GT911 s_touch;
std::atomic<bool> s_finger{false};
void (*s_finger_down)(int, int, uint32_t);

void post(const st_event_t &e) { xQueueSend(s_events, &e, 0); }

// The touch sensor reports upright coordinates of its own; this gives the pixel of the picture.
void to_picture(const GTPoint &p, int *x, int *y)
{
    const int tx = p.x > W ? W : p.x, ty = p.y > H ? H : p.y;
    *x = ((H - ty) * (W - 1) + H / 2) / H;
    *y = H - 1 - (tx * (H - 1) + W / 2) / W;
}

struct Key {
    gpio_num_t pin;
    st_event_kind_t click;
    bool hold;
    bool ready, down, held;                        // ready: released once, so the press that woke the board does not count
    int other, pressed;                            // ticks of 10 ms: level differs from down; held down
};

void input_task(void *)
{
    Key keys[] = { { AI, ST_EV_AI, true, false, false, false, 0, 0 }, { UP, ST_EV_UP, false, false, false, false, 0, 0 }, { DOWN, ST_EV_DOWN, false, false, false, false, 0, 0 } };
    for (Key &k : keys) { k.down = !gpio_get_level(k.pin); k.ready = !k.down; }
    const bool touch_ok = s_touch.isReady();
    st_touch_t t = {};
    int x = 0, y = 0, bad = 0;
    uint32_t pic = 0;
    TickType_t next = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&next, pdMS_TO_TICKS(10));
        for (Key &k : keys) {
            const bool on = !gpio_get_level(k.pin);
            if (on == k.down) k.other = 0;
            else if (++k.other >= 3) {             // 30 ms the same: not a bounce
                k.down = on;
                k.other = 0;
                if (!on && k.ready && !k.held) post({ k.click, 0, 0, 0, 0, 0, 0, 0 });
                if (!on) k.ready = true;
                k.held = false;
                k.pressed = 0;
            }
            if (k.down && k.hold && k.ready && !k.held && ++k.pressed >= 200) { k.held = true; post({ ST_EV_AI_HOLD, 0, 0, 0, 0, 0, 0, 0 }); }
        }
        if (!touch_ok) continue;
        GTPoint p = {};
        int count = s_touch.read_points(&p, 1);
        if (count > 0) to_picture(p, &x, &y);
        if (count >= 0) bad = 0;
        else if (count != GT911::kNoUpdate && (++bad == 1 || bad % 500 == 0)) ESP_LOGW(TAG, "touch: read failed (%d)", bad);
        const int64_t now = esp_timer_get_time() / 1000;
        const st_touch_news_t news = st_touch_report(&t, count < 0 ? ST_TOUCH_NEWS_NONE : count, x, y, now);
        s_finger = t.on && now - t.down_at < 10000;      // longer than that is a drop of water, not a finger
        if (news == ST_TOUCH_DOWN) {
            pic = s_glass;
            xTaskNotify(s_panel_task, WAKE, eSetBits);
            if (s_finger_down) s_finger_down(t.x0, t.y0, pic);
            post({ ST_EV_PRESS, static_cast<int16_t>(t.x0), static_cast<int16_t>(t.y0), 0, 0, pic, now, now });
        } else if (news == ST_TOUCH_UP)
            post({ ST_EV_TOUCH, static_cast<int16_t>(t.x0), static_cast<int16_t>(t.y0), static_cast<int16_t>(t.x), static_cast<int16_t>(t.y), pic, t.down_at, now });
    }
}

esp_err_t hold(gpio_num_t pin, int level)
{
    gpio_hold_dis(pin);
    ESP_RETURN_ON_ERROR(gpio_set_direction(pin, GPIO_MODE_OUTPUT), TAG, "hold %d", pin);
    ESP_RETURN_ON_ERROR(gpio_set_level(pin, level), TAG, "hold %d", pin);
    return gpio_hold_en(pin);
}

/* ---------------- deep sleep ---------------- */
// Waking from deep sleep is a reset. bmorcelli's Launcher has a bootloader that starts the Launcher after power on and
// after deep sleep, which takes it about 10 seconds, and starts the last firmware after any other reset. So the code that
// the ROM runs first, before any bootloader, notes what ended the sleep and makes it an ordinary software reset.
constexpr uint32_t ARMED = 0x57A5EE9u;
RTC_NOINIT_ATTR struct { uint32_t armed, cause; } s_nap;

void RTC_IRAM_ATTR wake_stub(void)
{
    esp_default_wake_deep_sleep();
    s_nap.cause = esp_wake_stub_get_wakeup_cause();
    esp_rom_software_reset_cpu(0);
    for (;;) { }
}

void rails_for_sleep(void)
{
    while (s_busy) vTaskDelay(pdMS_TO_TICKS(20));
    vTaskDelay(pdMS_TO_TICKS(50));
    if (s_panel) seeed_epaper_panel_sleep(s_panel);
    while (st_board_key()) vTaskDelay(pdMS_TO_TICKS(20));        // or the press that sends it to sleep wakes it again
    vTaskDelay(pdMS_TO_TICKS(60));
    hold(POWER_HOLD, 1);
    hold(POWER_LOCK, 1);
    hold(EPD_EN, 1);
    for (gpio_num_t pin : { TOUCH_EN, TOUCH_RST, MIC_EN, SD_EN, BUZZER }) hold(pin, 0);
}

void deep_sleep(void)
{
    gpio_deep_sleep_hold_en();
    std::fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(50));
    esp_deep_sleep_start();
}

}  // namespace

esp_err_t st_board_init(st_start_t *how)
{
    *how = s_nap.armed != ARMED ? ST_START : s_nap.cause & RTC_EXT1_TRIG_EN ? ST_WOKE_KEY : s_nap.cause & RTC_TIMER_TRIG_EN ? ST_WOKE_TIMER : ST_WOKE_LOST;
    s_nap.armed = s_nap.cause = 0;
    for (gpio_num_t pin : { POWER_HOLD, POWER_LOCK }) {       // set before a hold ends, or the board drops its own power
        gpio_set_level(pin, 1);
        gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    }
    gpio_deep_sleep_hold_dis();
    for (gpio_num_t pin : { POWER_HOLD, POWER_LOCK, AI, UP, DOWN, EPD_EN, TOUCH_EN, TOUCH_RST, MIC_EN, SD_EN, BUZZER }) gpio_hold_dis(pin);
    ESP_RETURN_ON_ERROR(output(POWER_HOLD, 1), TAG, "power");
    ESP_RETURN_ON_ERROR(output(POWER_LOCK, 1), TAG, "power");
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_err_t e = gpio_install_isr_service(0);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
    output(SD_CS, 1);                               // the card shares the panel's bus: powered but not selected
    output(SD_EN, 1);
    output(MIC_EN, 0);
    output(CHARGER_OFF, 0);
    input(USB_POWER, false);
    for (gpio_num_t pin : { AI, UP, DOWN }) input(pin, true);
    ESP_ERROR_CHECK_WITHOUT_ABORT(buzzer_init());
    if (i2c_bus(I2C_NUM_1, SENSOR_SDA, SENSOR_SCL, &s_sensors) == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (i2c_device(s_sensors, 0x55, 400000, &s_gauge) == ESP_OK && !bq27220_probe(s_gauge)) {
            ESP_LOGW(TAG, "no battery gauge");
            i2c_master_bus_rm_device(s_gauge);
            s_gauge = nullptr;
        }
    }
    return ESP_OK;
}

esp_err_t st_panel_init(void)
{
    ESP_RETURN_ON_ERROR(output(EPD_EN, 1), TAG, "panel power");
    vTaskDelay(pdMS_TO_TICKS(100));
    spi_bus_config_t bus = {};
    bus.mosi_io_num = EPD_MOSI;
    bus.miso_io_num = EPD_MISO;
    bus.sclk_io_num = EPD_CLK;
    bus.quadwp_io_num = bus.quadhd_io_num = -1;     // 0 would be a real pin, the clock of the sensors
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = W * H / 8;
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI");
    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = 2 * 1000 * 1000;           // to ask which controller it is: they answer more slowly than they listen
    dev.spics_io_num = EPD_CS;
    dev.flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE;
    dev.queue_size = 4;
    spi_device_handle_t spi;
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &dev, &spi), TAG, "SPI device");
    seeed_epaper_panel_config_t c = {};
    c.spi_handle = spi;
    c.pin_cs = EPD_CS;
    c.pin_dc = EPD_DC;
    c.pin_rst = EPD_RST;
    c.pin_busy = EPD_BUSY;
    c.pin_enable = GPIO_NUM_NC;
    c.busy_timeout_ms = 30000;
    c.reset_low_ms = 20;
    c.reset_high_ms = 10;
    c.busy_level = 0;
    c.busy_level_valid = true;
    c.enable_level = 1;
    c.enable_level_valid = true;
    c.mirror_x = true;
    ESP_RETURN_ON_ERROR(seeed_epaper_new_panel(SEEED_EPAPER_PANEL_SSD1677, &c, &s_panel), TAG, "panel");
    seeed_epaper_panel_get_model(s_panel, &s_model);
    // 20 MHz is the SSD1677's limit for writing. The SSD2677 is also read later; Seeed's example does that at 10 MHz.
    dev.clock_speed_hz = (s_model == SEEED_EPAPER_PANEL_SSD2677 ? 10 : 20) * 1000 * 1000;
    ESP_RETURN_ON_ERROR(spi_bus_remove_device(spi), TAG, "SPI device");
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &dev, &spi), TAG, "SPI device");
    seeed_epaper_panel_set_spi(s_panel, spi);
    seeed_epaper_panel_set_partial_sync(s_panel, false);      // panel_task sends those rows again with the next picture
    ESP_LOGI(TAG, "panel controller %s", s_model == SEEED_EPAPER_PANEL_SSD2677 ? "SSD2677" : "SSD1677");
    return xTaskCreatePinnedToCore(panel_task, "panel", 6144, nullptr, 5, &s_panel_task, 0) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t st_input_init(void (*finger_down)(int, int, uint32_t))
{
    s_finger_down = finger_down;
    s_events = xQueueCreate(16, sizeof(st_event_t));
    if (!s_events) return ESP_ERR_NO_MEM;
    ESP_RETURN_ON_ERROR(output(TOUCH_EN, 1), TAG, "touch power");
    vTaskDelay(pdMS_TO_TICKS(250));
    if (i2c_bus(I2C_NUM_0, TOUCH_SDA, TOUCH_SCL, &s_touch_bus) != ESP_OK || !s_touch.begin(TOUCH_INT, TOUCH_RST, W, H, s_touch_bus))
        ESP_LOGE(TAG, "no touch, only the buttons work");
    return xTaskCreatePinnedToCore(input_task, "input", 4096, nullptr, 6, nullptr, 0) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool st_board_event(st_event_t *e, int wait_ms) { return xQueueReceive(s_events, e, pdMS_TO_TICKS(wait_ms)) == pdTRUE; }

bool st_panel_idle(void) { return !s_busy; }
void st_panel_mono(const uint8_t *bits, uint32_t pic, bool full, int y0, int y1) { panel_show(bits, pic, full, false, y0, y1); }
void st_panel_gray4(const uint8_t *bits, uint32_t pic) { panel_show(bits, pic, true, true); }
int st_panel_partials(void) { return s_partials; }
bool st_board_finger(void) { return s_finger; }
uint32_t st_panel_glass(void) { return s_glass; }
void st_panel_same(uint32_t pic) { s_glass = pic; }

void st_board_play(const st_tone_t *melody) { if (s_melodies && melody) xQueueSend(s_melodies, &melody, 0); }

int st_board_battery(void)
{
    uint16_t percent;
    if (!s_gauge || !bq27220_read_state_of_charge(s_gauge, percent)) return -1;
    return percent > 100 ? 100 : percent;
}
bool st_board_powered(void) { return gpio_get_level(USB_POWER) != 0; }

bool st_board_key(void) { return !gpio_get_level(AI) || !gpio_get_level(UP) || !gpio_get_level(DOWN); }

bool st_board_launched(void)
{
    const esp_partition_t *app = esp_ota_get_running_partition();
    return app && app->subtype != ESP_PARTITION_SUBTYPE_APP_FACTORY;      // our own image is a factory app
}

void st_board_sleep(uint32_t seconds)
{
    rails_for_sleep();
    for (gpio_num_t pin : { AI, UP, DOWN }) {
        gpio_hold_dis(pin);
        gpio_set_direction(pin, GPIO_MODE_INPUT);
        gpio_pullup_en(pin);
        gpio_pulldown_dis(pin);
        gpio_hold_en(pin);
    }
    ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(1ULL << AI | 1ULL << UP | 1ULL << DOWN, ESP_EXT1_WAKEUP_ANY_LOW));
    if (seconds) ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(seconds * 1000000ULL));
    s_nap.cause = 0;
    s_nap.armed = ARMED;
    esp_set_deep_sleep_wake_stub(wake_stub);
    ESP_LOGI(TAG, "deep sleep, %u s", static_cast<unsigned>(seconds));
    deep_sleep();
    for (;;) { }
}

void st_board_launcher(void)
{
    rails_for_sleep();
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(100000));               // a plain deep sleep ends in the launcher
    deep_sleep();
    for (;;) { }
}
