// What main.c needs of ESP-IDF, on a PC with a clock of its own. run.sh gives this file all the names main.c includes.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef int esp_err_t;
enum { ESP_OK = 0, ESP_ERR_NVS_NO_FREE_PAGES, ESP_ERR_NVS_NEW_VERSION_FOUND };
#define ESP_ERROR_CHECK(x) do { if (x) abort(); } while (0)
extern bool g_talk;
#define ESP_LOGI(tag, f, ...) do { if (g_talk) printf(f "\n", ##__VA_ARGS__); } while (0)
#define ESP_LOGE ESP_LOGI
#define RTC_NOINIT_ATTR
enum { MALLOC_CAP_SPIRAM, MALLOC_CAP_8BIT = 0, MALLOC_CAP_INTERNAL = 0 };
#define heap_caps_malloc(n, c) malloc(n)
#define heap_caps_aligned_calloc(a, k, n, c) calloc(k, n)
#define heap_caps_get_free_size(c) 0
typedef struct { uint32_t size; int subtype; } esp_partition_t;
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, ESP_PARTITION_SUBTYPE_APP_FACTORY };
#define esp_partition_find_first(a, b, c) NULL
#define esp_ota_get_running_partition() NULL
#define esp_partition_read(p, a, b, n) ((void)(p), (void)(a), (void)(b), (void)(n), 1)
#define esp_partition_write esp_partition_read
#define esp_partition_erase_range(p, a, n) ((void)(p), (void)(a), (void)(n), 1)
typedef int nvs_handle_t;
enum { NVS_READWRITE };
extern bool g_store;                                        // NVS works, main.c keeps the world there
esp_err_t t_set(const char *key, const void *b, size_t n);
esp_err_t t_get(const char *key, void *b, size_t *n);
#define nvs_flash_init() (g_store ? 0 : 1)
#define nvs_flash_erase() 1
#define nvs_open(a, b, c) ((void)(c), g_store ? 0 : 1)
#define nvs_set_blob(h, k, b, n) t_set(k, b, n)
#define nvs_get_blob(h, k, b, n) t_get(k, b, n)
#define nvs_commit(h) (g_store ? 0 : 1)
#define esp_err_to_name(e) "none"
#define esp_random() 7u
int64_t esp_timer_get_time(void);
void vTaskDelay(int ticks);
#define pdMS_TO_TICKS(x) (x)
