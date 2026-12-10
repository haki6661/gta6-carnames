/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The fake game of the host tests: a stand-in for payload/common.h whose reads and writes go
 * to a few regions of memory, and helpers that lay those regions out the way the disassembly
 * says GTA 6 lays out its text tables. Include it before the payload source under test.
 */
#ifndef FAKE_H
#define FAKE_H
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include "../payload/addresses.h"

/* ---- stand-in for payload/common.h ---- */
#define COMMON_H
static FILE *g_log;
static char g_report[1 << 20];
static void out(const char *fmt, ...)
{
    va_list a; char line[2048];
    va_start(a, fmt); vsnprintf(line, sizeof(line), fmt, a); va_end(a);
    printf("%s\n", line);
    strncat(g_report, line, sizeof(g_report) - strlen(g_report) - 2);
    strcat(g_report, "\n");
}
static void notify(const char *fmt, ...)
{
    va_list a; char line[2048];
    va_start(a, fmt); vsnprintf(line, sizeof(line), fmt, a); va_end(a);
    out("Notification: %s", line);
}

struct region { uint64_t addr; size_t len; uint8_t *mem; };
static struct region g_reg[64];
static int g_regs;
static uint8_t *region(uint64_t addr, size_t len)
{
    g_reg[g_regs] = (struct region){addr, len, calloc(1, len)};
    return g_reg[g_regs++].mem;
}
static int rd(pid_t pid, uint64_t addr, void *dst, size_t len)
{
    (void)pid;
    for (int i = 0; i < g_regs; ++i)
        if (addr >= g_reg[i].addr && addr + len <= g_reg[i].addr + g_reg[i].len) {
            memcpy(dst, g_reg[i].mem + (addr - g_reg[i].addr), len);
            return 0;
        }
    return -1;
}
static uint64_t rd64(pid_t pid, uint64_t addr) { uint64_t v = 0; return rd(pid, addr, &v, 8) == 0 ? v : 0; }
static uint32_t rd32(pid_t pid, uint64_t addr) { uint32_t v = 0; return rd(pid, addr, &v, 4) == 0 ? v : 0; }
static pid_t g_fake_pid = 4711; static long g_fake_start = 1000;
static pid_t get_game(const char *who) { (void)who; return g_fake_pid; }
__attribute__((unused)) static pid_t find_game(long *start) { *start = g_fake_start; return g_fake_pid; }
/* writing into the fake game; g_wr_fail makes every write fail */
#define HAVE_WR
static int g_wr_fail, g_writes;
__attribute__((unused)) static int wr(pid_t pid, uint64_t addr, const void *src, size_t len)
{
    (void)pid;
    if (g_wr_fail) return -1;
    for (int i = 0; i < g_regs; ++i)
        if (addr >= g_reg[i].addr && addr + len <= g_reg[i].addr + g_reg[i].len) {
            memcpy(g_reg[i].mem + (addr - g_reg[i].addr), src, len);
            ++g_writes;
            return 0;
        }
    return -1;
}
#define sleep(s) ((void)(s))          /* the watch phase must not take real time */

#undef OUT_DIR
#define OUT_DIR "build/test"

/* ---- the fake game ---- */
#define HEAP 0x200000000ULL
static uint8_t *g_heap;
static size_t g_heap_used;
static uint64_t heap(const void *src, size_t len)
{
    const uint64_t a = HEAP + g_heap_used;
    if (src) memcpy(g_heap + g_heap_used, src, len);
    g_heap_used += (len + 15) & ~(size_t)15;
    return a;
}
static void poke(uint64_t addr, const void *src, size_t len)
{
    for (int i = 0; i < g_regs; ++i)
        if (addr >= g_reg[i].addr && addr + len <= g_reg[i].addr + g_reg[i].len) {
            memcpy(g_reg[i].mem + (addr - g_reg[i].addr), src, len);
            return;
        }
    fprintf(stderr, "poke outside every region: %llx\n", (unsigned long long)addr); exit(2);
}
static void poke64(uint64_t addr, uint64_t v) { poke(addr, &v, 8); }
static void poke32(uint64_t addr, uint32_t v) { poke(addr, &v, 4); }

static uint64_t plain_entry(const char *text)
{
    uint64_t e[2] = {VT_PLAIN, heap(text, strlen(text) + 1)};
    return heap(e, sizeof(e));
}
static uint64_t variant_entry(const char *text)
{
    uint8_t var[VAR_SIZE] = {0}; uint8_t e[0x18] = {0};
    const uint64_t t = heap(text, strlen(text) + 1), vt = VT_VARIANT;
    memcpy(var, &t, 8);
    const uint64_t arr = heap(var, sizeof(var));
    const uint32_t count = 1;
    memcpy(e, &vt, 8); memcpy(e + VAR_COUNT, &count, 4); memcpy(e + VAR_ARRAY, &arr, 8);
    return heap(e, sizeof(e));
}

/* Inserts the way the game's lookup searches: first free slot from the home group on. */
static void insert(uint64_t group_base, uint32_t groups, uint32_t hash, uint64_t entry)
{
    for (uint32_t g = (hash >> 7) & (groups - 1), n = 0; n < groups; ++n, g = (g + 1) & (groups - 1)) {
        const uint64_t grp = group_base + (uint64_t)g * GROUP_SIZE;
        for (int s = 0; s < GROUP_SLOTS; ++s) {
            uint8_t c = 0; rd(0, grp + (uint64_t)s, &c, 1);
            if (!(c & 0x80)) continue;
            c = (uint8_t)(hash & 0x7F);
            poke(grp + (uint64_t)s, &c, 1);
            poke32(grp + 0x10 + (uint64_t)s * 0x10, hash);
            poke64(grp + 0x18 + (uint64_t)s * 0x10, entry);
            return;
        }
    }
    fprintf(stderr, "table full\n"); exit(2);
}
static uint64_t new_table(uint32_t groups, uint64_t *group_base)
{
    *group_base = heap(NULL, (size_t)groups * GROUP_SIZE);
    for (uint32_t g = 0; g < groups; ++g) {
        uint8_t empty[GROUP_SLOTS]; memset(empty, 0x80, sizeof(empty));
        poke(*group_base + (uint64_t)g * GROUP_SIZE, empty, sizeof(empty));
    }
    uint8_t map[16] = {0};
    memcpy(map, &groups, 4); memcpy(map + 8, group_base, 8);
    const uint64_t m = heap(map, sizeof(map));
    return heap(&m, 8);                      /* the object: its first word points to the map */
}

static int g_failed;
__attribute__((unused)) static void expect(const char *what)
{
    const int ok = strstr(g_report, what) != NULL;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}


/* The code regions every payload checks first, the pool with 8 slots (2 and 5 alive, tables
 * of 256 and 4 groups) and a heap. */
static uint64_t g_base_a, g_base_b;
static void fake_game(void)
{
    mkdir("build", 0777); mkdir("build/test", 0777);
    static const struct { uint64_t addr; uint8_t bytes[16]; } code[] = {
        {TEXT_FIND,           {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec}},
        {TABLE_FIND,          {0x89,0xf8,0x25,0xff,0xff,0x3f,0x00,0x3d,0xff,0xff,0x3f,0x00,0x0f,0x84,0xf7,0x00}},
        {ENTRY_GET_PLAIN,     {0x48,0x8b,0x47,0x08,0xc5,0xf8,0x57,0xc0,0x48,0x89,0x42,0x18,0xc5,0xf8,0x11,0x02}},
        {ENTRY_GET_VARIANT,   {0x44,0x8b,0x47,0x0c,0x4d,0x85,0xc0,0x0f,0x84,0xc0,0x00,0x00,0x00,0x55,0x41,0x57}},
        {NATIVE_DISPLAY_NAME, {0x55,0x48,0x89,0xe5,0x53,0x50,0x83,0x7f,0x10,0x00,0x48,0x89,0xfb,0x0f,0x88,0x3c}},
        {NATIVE_MAKE_NAME,    {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x53,0x48,0x83,0xec,0x28,0x4c,0x8b,0x3d}},
    };
    for (size_t i = 0; i < sizeof(code) / sizeof(code[0]); ++i)
        memcpy(region(code[i].addr, 16), code[i].bytes, 16);
    static const uint64_t calls[2] = {TABLE_FIND_CALL1, TABLE_FIND_CALL2};
    for (int i = 0; i < 2; ++i) {
        uint8_t *c = region(calls[i], 5);
        const int32_t rel = (int32_t)((int64_t)TABLE_FIND - (int64_t)(calls[i] + 5));
        c[0] = 0xE8; memcpy(c + 1, &rel, 4);
    }
    region(VT_PLAIN, 0x18); region(VT_VARIANT, 0x18);
    poke64(VT_PLAIN + VT_SLOT_GET, ENTRY_GET_PLAIN);
    poke64(VT_VARIANT + VT_SLOT_GET, ENTRY_GET_VARIANT);
    region(GAP_TEXT, GAP_TEXT_LEN);
    region(IMG_BASE + 0xE7C5000ULL, 0x3000);        /* the bss tail with all its gaps */

    g_heap = region(HEAP, 64 << 20);
    region(POOL_STORAGE, 0x28);
    const uint64_t storage = heap(NULL, 8 * 0x20), alive = heap(NULL, 8);
    poke64(POOL_STORAGE, storage); poke32(POOL_STRIDE, 0x20); poke32(POOL_COUNT, 8);
    poke64(POOL_ALIVE, alive);
    const uint8_t bits = (1 << 2) | (1 << 5);
    poke(alive, &bits, 1);
    poke64(storage + 2 * 0x20, new_table(256, &g_base_a));
    poke64(storage + 5 * 0x20, new_table(4, &g_base_b));
}
#endif /* FAKE_H */
