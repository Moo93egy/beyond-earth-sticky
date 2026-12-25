// The two save slots on a pretend flash: writing only clears bits, and the power may go at any byte.
#include "st_slots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 0x10000
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
static uint8_t s_flash[SIZE];
static long s_left = -1;                         // bytes until the power goes, -1: never

static bool rd(void *c, uint32_t at, void *to, size_t n) { (void)c; if (at + n > SIZE) return false; memcpy(to, s_flash + at, n); return true; }
static bool wr(void *c, uint32_t at, const void *from, size_t n)
{
    (void)c;
    CHECK(at + n <= SIZE);
    for (size_t i = 0; i < n; i++) {
        if (!s_left) return false;
        if (s_left > 0) s_left--;
        s_flash[at + i] &= ((const uint8_t *)from)[i];
    }
    return true;
}
static bool er(void *c, uint32_t at, size_t n)
{
    (void)c;
    CHECK(at % ST_SLOT_SECTOR == 0 && n % ST_SLOT_SECTOR == 0 && at + n <= SIZE);
    for (size_t i = 0; i < n; i++) {
        if (!s_left) return false;
        if (s_left > 0) s_left--;
        s_flash[at + i] = 0xFF;
    }
    return true;
}

int main(void)
{
    static uint8_t a[11000], b[12000], got[40000];
    st_slots_t s = { rd, wr, er, NULL, SIZE };
    for (size_t i = 0; i < sizeof(a); i++) a[i] = rand();
    for (size_t i = 0; i < sizeof(b); i++) b[i] = rand();

    for (size_t i = 0; i < SIZE; i++) s_flash[i] = rand();                  // left by another firmware
    CHECK(!st_slots_load(&s, got, sizeof(got)));
    memset(s_flash, 0xFF, SIZE);
    CHECK(!st_slots_load(&s, got, sizeof(got)));
    CHECK(!st_slots_save(&s, a, 0) && !st_slots_save(&s, got, st_slots_room(&s) + 1));

    for (int i = 0; i < 50; i++) {                                          // the newest one comes back
        a[0] = i;
        CHECK(st_slots_save(&s, a, sizeof(a) - i) && st_slots_load(&s, got, sizeof(got)) == sizeof(a) - i && !memcmp(got, a, sizeof(a) - i));
    }
    CHECK(!st_slots_load(&s, got, 100));                                    // too small a buffer
    CHECK(st_slots_save(&s, a, sizeof(a)));

    static uint8_t before[SIZE];
    memcpy(before, s_flash, SIZE);
    int cuts = 0, kept = 0;
    for (long cut = 0; cut < 12288 + 12016 + 40; cut += cut > 24200 ? 1 : 97, cuts++) {     // a power cut never loses the world
        memcpy(s_flash, before, SIZE);
        s_left = cut;
        bool ok = st_slots_save(&s, b, sizeof(b));
        s_left = -1;
        size_t n = st_slots_load(&s, got, sizeof(got));
        bool is_a = n == sizeof(a) && !memcmp(got, a, n), is_b = n == sizeof(b) && !memcmp(got, b, n);
        CHECK(ok ? is_b : is_a || is_b);
        kept += is_a;
        CHECK(st_slots_save(&s, b, sizeof(b)) && st_slots_load(&s, got, sizeof(got)) == sizeof(b));
    }
    CHECK(kept > 0 && kept < cuts);
    printf("slots: %d power cuts, no world lost\n", cuts);
    return 0;
}
