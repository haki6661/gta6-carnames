/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Runs payload/probe.c on the PC against a fake game: a few regions of memory laid out the way
 * the disassembly says GTA 6 lays out its text tables. It proves that the probe's reading of
 * that layout is consistent with itself and that its report says the right things - it proves
 * nothing about the real game. Build and run: tests/run.sh
 *
 * The fake game has two tables. Table A holds every hash of names.h with the expected text,
 * except a few that are deliberately wrong (see below). Table B holds one of them a second
 * time and one hash that is not in names.h but reads like one of our names.
 */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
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
static pid_t get_game(const char *who) { (void)who; return 4711; }
#define sleep(s) ((void)(s))          /* the watch phase must not take real time */

#undef OUT_DIR
#define OUT_DIR "build/test"
#define WATCH_S 6
#define main probe_main
#include "../payload/probe.c"
#undef main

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
static void expect(const char *what)
{
    const int ok = strstr(g_report, what) != NULL;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}

int main(void)
{
    mkdir("build", 0777); mkdir("build/test", 0777);

    /* code: the fingerprints, the two call sites, the vtables */
    for (size_t i = 0; i < sizeof(FINGERPRINTS) / sizeof(FINGERPRINTS[0]); ++i)
        memcpy(region(FINGERPRINTS[i].addr, 16), FINGERPRINTS[i].bytes, 16);
    static const uint64_t calls[2] = {TABLE_FIND_CALL1, TABLE_FIND_CALL2};
    for (int i = 0; i < 2; ++i) {
        uint8_t *c = region(calls[i], 5);
        const int32_t rel = (int32_t)((int64_t)TABLE_FIND - (int64_t)(calls[i] + 5));
        c[0] = 0xE8; memcpy(c + 1, &rel, 4);
    }
    region(VT_PLAIN, 0x18); region(VT_VARIANT, 0x18);
    poke64(VT_PLAIN + VT_SLOT_GET, ENTRY_GET_PLAIN);
    poke64(VT_VARIANT + VT_SLOT_GET, ENTRY_GET_VARIANT);
    region(GAP_TEXT, GAP_TEXT_LEN); region(GAP_BSS, GAP_BSS_LEN);

    /* heap and pool: 8 slots of 0x20 bytes, slots 2 and 5 alive */
    g_heap = region(HEAP, 64 << 20);
    region(POOL_STORAGE, 0x28);
    const uint64_t storage = heap(NULL, 8 * 0x20), alive = heap(NULL, 8);
    poke64(POOL_STORAGE, storage); poke32(POOL_STRIDE, 0x20); poke32(POOL_COUNT, 8);
    poke64(POOL_ALIVE, alive);
    const uint8_t bits = (1 << 2) | (1 << 5);
    poke(alive, &bits, 1);
    uint64_t base_a, base_b;
    poke64(storage + 2 * 0x20, new_table(256, &base_a));
    poke64(storage + 5 * 0x20, new_table(4, &base_b));

    /* Table A: all names. Row 0 is left out, row 1 has another text, row 2 has variants. */
    for (size_t n = 0; n < NAMES_COUNT; ++n) {
        if (n == 0) continue;
        if (n == 1) insert(base_a, 256, NAMES[n].hash, plain_entry("Something else"));
        else if (n == 2) insert(base_a, 256, NAMES[n].hash, variant_entry(NAMES[n].was));
        else insert(base_a, 256, NAMES[n].hash, plain_entry(NAMES[n].was));
    }
    /* Table B: row 3 a second time, and a hash nobody knows with the text of row 3. */
    insert(base_b, 4, NAMES[3].hash, plain_entry(NAMES[3].was));
    uint32_t stranger = 0x12345678;
    for (size_t n = 0; n < NAMES_COUNT; ++n) if (NAMES[n].hash == stranger) ++stranger;
    insert(base_b, 4, stranger, plain_entry(NAMES[3].was));

    const int rc = probe_main();
    printf("\n---- checks ----\n");
    char want[256];
    expect("GET_DISPLAY_NAME_FROM_VEHICLE_MODEL");
    expect("vtable plain    +0x10");
    expect("calls table_find; rel32 at an address divisible by 4: yes");
    expect("calls table_find; rel32 at an address divisible by 4: no");
    snprintf(want, sizeof(want), "2 tables loaded, %zu entries in total, 0 slots", NAMES_COUNT - 1 + 2);
    expect(want);
    snprintf(want, sizeof(want), "%zu of %zu hashes found, 1 in no loaded table, 1 in more than one table",
             NAMES_COUNT - 1, NAMES_COUNT);
    expect(want);
    snprintf(want, sizeof(want), "texts: %zu as expected, 1 different; entries with variants: 1, of unknown class: 0",
             NAMES_COUNT - 1);
    expect(want);
    snprintf(want, sizeof(want), "%08x in slot 5 also reads \"%s\" and is not in names.h", stranger, NAMES[3].was);
    expect(want);
    expect("0 changes of tables/entries/texts, 0 changes in the gaps; gaps at the start: text 0, bss 0");
    printf("\nprobe returned %d, %d checks failed\n", rc, g_failed);
    return rc != 0 || g_failed != 0;
}
