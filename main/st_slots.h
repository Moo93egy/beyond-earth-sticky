// Keeps one block of data in two slots of flash. Writing always goes to the slot that does not hold the newest good
// copy, so a power cut in the middle leaves the older one. Knows nothing of the board: the tests run it on a PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ST_SLOT_SECTOR 4096

typedef struct {
    bool (*read)(void *ctx, uint32_t at, void *to, size_t n);
    bool (*write)(void *ctx, uint32_t at, const void *from, size_t n);
    bool (*erase)(void *ctx, uint32_t at, size_t n);         // whole sectors
    void *ctx;
    uint32_t size;                                           // of the whole area
} st_slots_t;

size_t st_slots_room(const st_slots_t *s);                           // the largest block that fits
size_t st_slots_load(const st_slots_t *s, void *buf, size_t cap);    // newest good copy, 0 if there is none
bool st_slots_save(const st_slots_t *s, const void *data, size_t n);
