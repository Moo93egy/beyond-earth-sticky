#include "st_slots.h"

typedef struct { uint32_t magic, seq, len, crc; } head_t;
#define MAGIC 0x31534542u                        // "BES1"

static uint32_t crc32(uint32_t c, const void *data, size_t n)
{
    const uint8_t *p = data;
    for (c = ~c; n--; p++) {
        c ^= *p;
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}
static uint32_t check(const head_t *h, uint32_t crc) { return crc32(crc, h, offsetof(head_t, crc)); }

static uint32_t slot_size(const st_slots_t *s) { return s->size / 2 / ST_SLOT_SECTOR * ST_SLOT_SECTOR; }
size_t st_slots_room(const st_slots_t *s) { return slot_size(s) ? slot_size(s) - sizeof(head_t) : 0; }

static bool head(const st_slots_t *s, int i, head_t *h)
{
    return s->read(s->ctx, i * slot_size(s), h, sizeof(*h)) && h->magic == MAGIC && h->len && h->len <= st_slots_room(s);
}
static bool newer(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }

// The whole slot is checked in small pieces, so no buffer is needed to find out which copy is good.
static bool good(const st_slots_t *s, int i, head_t *h)
{
    uint8_t part[256];
    uint32_t crc = 0;
    if (!head(s, i, h)) return false;
    for (uint32_t at = 0; at < h->len; at += sizeof(part)) {
        size_t n = h->len - at < sizeof(part) ? h->len - at : sizeof(part);
        if (!s->read(s->ctx, i * slot_size(s) + sizeof(*h) + at, part, n)) return false;
        crc = crc32(crc, part, n);
    }
    return check(h, crc) == h->crc;
}

static int newest(const st_slots_t *s, head_t *h)            // -1: none
{
    head_t a, b;
    bool ga = good(s, 0, &a), gb = good(s, 1, &b);
    if (!ga && !gb) return -1;
    int i = !ga || (gb && newer(b.seq, a.seq));
    *h = i ? b : a;
    return i;
}

size_t st_slots_load(const st_slots_t *s, void *buf, size_t cap)
{
    head_t h;
    int i = newest(s, &h);
    if (i < 0 || h.len > cap || !s->read(s->ctx, i * slot_size(s) + sizeof(h), buf, h.len)) return 0;
    return h.len;
}

bool st_slots_save(const st_slots_t *s, const void *data, size_t n)
{
    head_t old, h = { MAGIC, 1, (uint32_t)n, 0 }, back;
    if (!n || n > st_slots_room(s)) return false;
    int was = newest(s, &old), i = was == 0;
    if (was >= 0) h.seq = old.seq + 1;
    h.crc = check(&h, crc32(0, data, n));
    uint32_t at = i * slot_size(s);
    size_t sectors = (sizeof(h) + n + ST_SLOT_SECTOR - 1) / ST_SLOT_SECTOR;
    return s->erase(s->ctx, at, sectors * ST_SLOT_SECTOR) && s->write(s->ctx, at + sizeof(h), data, n) &&
           s->write(s->ctx, at, &h, sizeof(h)) && good(s, i, &back) && back.crc == h.crc;
}
