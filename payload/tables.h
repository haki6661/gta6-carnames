/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Reading the game's text tables: pool, tables, lookup, entries. Shared by the probe and the
 * installer. Reads only (through rd of common.h); nothing here writes.
 * The layout is described in addresses.h and docs/name-source.md.
 */
#ifndef TABLES_H
#define TABLES_H

#define MAX_TABLES   8192
#define MAX_GROUPS   (1u << 16)      /* 65536 groups = 1 M slots; the largest table has ~37 k rows */
#define TEXT_MAX     160

/* The first bytes of the functions this project relies on. A build where they differ is not
 * the build that was disassembled, and nothing may be written to it. */
static const struct { uint64_t addr; const char *what; uint8_t bytes[16]; } FINGERPRINTS[] = {
    {TEXT_FIND,           "text_find",
     {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec}},
    {TABLE_FIND,          "table_find",
     {0x89,0xf8,0x25,0xff,0xff,0x3f,0x00,0x3d,0xff,0xff,0x3f,0x00,0x0f,0x84,0xf7,0x00}},
    {ENTRY_GET_PLAIN,     "entry get (plain)",
     {0x48,0x8b,0x47,0x08,0xc5,0xf8,0x57,0xc0,0x48,0x89,0x42,0x18,0xc5,0xf8,0x11,0x02}},
    {ENTRY_GET_VARIANT,   "entry get (variants)",
     {0x44,0x8b,0x47,0x0c,0x4d,0x85,0xc0,0x0f,0x84,0xc0,0x00,0x00,0x00,0x55,0x41,0x57}},
    {NATIVE_DISPLAY_NAME, "GET_DISPLAY_NAME_FROM_VEHICLE_MODEL",
     {0x55,0x48,0x89,0xe5,0x53,0x50,0x83,0x7f,0x10,0x00,0x48,0x89,0xfb,0x0f,0x88,0x3c}},
    {NATIVE_MAKE_NAME,    "GET_MAKE_NAME_FROM_VEHICLE_MODEL",
     {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x53,0x48,0x83,0xec,0x28,0x4c,0x8b,0x3d}},
};
#define FP_TEXT_SYSTEM 4     /* the first four are the text system itself */

/* Reads a NUL-terminated string of at most cap-1 bytes. Tabs and line breaks become spaces,
 * so a text fits on one line of the log. Returns the length, or -1 when not readable. */
__attribute__((unused)) static int rd_text(pid_t pid, uint64_t addr, char *dst, size_t cap)
{
    memset(dst, 0, cap);
    if (addr < 0x10000) return -1;
    /* A read across the end of a mapping fails as a whole, so fall back to smaller pieces. */
    size_t want = cap - 1;
    while (want >= 8 && rd(pid, addr, dst, want) != 0) want /= 2;
    if (want < 8) return -1;
    dst[want] = 0;
    for (char *c = dst; *c; ++c) if (*c == '\t' || *c == '\n' || *c == '\r') *c = ' ';
    return (int)strlen(dst);
}

/* ---------- the tables ---------- */

struct table {
    uint32_t index;      /* slot in the pool */
    uint64_t object;     /* what the slot points to */
    uint64_t map;        /* what the object points to */
    uint32_t groups;
    uint64_t group_base;
    uint32_t used;       /* entries, counted from the control bytes */
    uint8_t *copy;       /* our copy of all groups, or NULL when not kept */
};

static struct table g_tab[MAX_TABLES] __attribute__((unused));
static int g_tabs __attribute__((unused));
static uint64_t g_storage, g_alive;
static uint32_t g_stride, g_count;

static int pool_read(pid_t pid)
{
    g_storage = rd64(pid, POOL_STORAGE);
    g_alive   = rd64(pid, POOL_ALIVE);
    g_stride  = rd32(pid, POOL_STRIDE);
    g_count   = rd32(pid, POOL_COUNT);
    if (!g_storage || !g_alive || !g_stride || !g_count) return -1;
    if (g_stride > 0x1000 || g_count > (1u << 22)) return -2;   /* not a pool we understand */
    return 0;
}

/* Fills t for pool slot i. Returns 0 when the slot holds a table we can read. */
static int table_head(pid_t pid, uint32_t i, struct table *t)
{
    uint8_t bits = 0;
    memset(t, 0, sizeof(*t));
    t->index = i;
    if (rd(pid, g_alive + (i >> 3), &bits, 1) != 0 || !((bits >> (i & 7)) & 1)) return -1;
    t->object = rd64(pid, g_storage + (uint64_t)i * g_stride);
    if (!t->object) return -1;
    t->map = rd64(pid, t->object);
    if (!t->map) return -1;
    t->groups = rd32(pid, t->map);
    t->group_base = rd64(pid, t->map + 8);
    if (!t->groups || !t->group_base) return -1;
    if (t->groups > MAX_GROUPS || (t->groups & (t->groups - 1))) return -2;  /* power of two expected */
    return 0;
}

/* Copies all groups of a table in pieces of 64 KiB. */
static int table_copy(pid_t pid, struct table *t)
{
    const size_t len = (size_t)t->groups * GROUP_SIZE;
    t->copy = malloc(len);
    if (!t->copy) return -1;
    for (size_t off = 0; off < len; off += 0x10000) {
        const size_t n = len - off < 0x10000 ? len - off : 0x10000;
        if (rd(pid, t->group_base + off, t->copy + off, n) != 0) { free(t->copy); t->copy = NULL; return -1; }
    }
    t->used = 0;
    for (uint32_t g = 0; g < t->groups; ++g)
        for (int s = 0; s < GROUP_SLOTS; ++s)
            if (!(t->copy[(size_t)g * GROUP_SIZE + s] & 0x80)) ++t->used;
    return 0;
}

/* The lookup of TABLE_FIND, on our copy. Returns the entry pointer or 0. */
static uint64_t copy_find(const struct table *t, uint32_t hash)
{
    const uint8_t ctrl = (uint8_t)(hash & 0x7F);
    uint32_t g = (hash >> 7) & (t->groups - 1);
    for (uint32_t tries = 0; tries < t->groups; ++tries, g = (g + 1) & (t->groups - 1)) {
        const uint8_t *grp = t->copy + (size_t)g * GROUP_SIZE;
        int empty = 0;
        for (int s = 0; s < GROUP_SLOTS; ++s) {
            if (grp[s] & 0x80) { empty = 1; continue; }
            if (grp[s] != ctrl) continue;
            uint32_t h; uint64_t e;
            memcpy(&h, grp + 0x10 + s * 0x10, 4);
            memcpy(&e, grp + 0x18 + s * 0x10, 8);
            if (h == hash) return e;
        }
        if (empty) return 0;
    }
    return 0;
}

/* The same lookup against the live game, for the watch phase: a handful of reads per hash. */
__attribute__((unused)) static uint64_t live_find(pid_t pid, const struct table *t, uint32_t hash)
{
    const uint8_t ctrl = (uint8_t)(hash & 0x7F);
    uint32_t g = (hash >> 7) & (t->groups - 1);
    uint8_t grp[GROUP_SIZE];
    for (uint32_t tries = 0; tries < 64; ++tries, g = (g + 1) & (t->groups - 1)) {
        if (rd(pid, t->group_base + (uint64_t)g * GROUP_SIZE, grp, sizeof(grp)) != 0) return 0;
        int empty = 0;
        for (int s = 0; s < GROUP_SLOTS; ++s) {
            if (grp[s] & 0x80) { empty = 1; continue; }
            if (grp[s] != ctrl) continue;
            uint32_t h; uint64_t e;
            memcpy(&h, grp + 0x10 + s * 0x10, 4);
            memcpy(&e, grp + 0x18 + s * 0x10, 8);
            if (h == hash) return e;
        }
        if (empty) return 0;
    }
    return 0;
}

/* ---------- the entries ---------- */

struct entry {
    uint64_t vt;
    int kind;            /* 0 plain, 1 variants, -1 unknown class */
    uint32_t variants;
    uint64_t text;       /* the text pointer (first variant for kind 1) */
    uint64_t text_slot;  /* the address that holds that pointer - what a mod would rewrite */
};

__attribute__((unused)) static int entry_read(pid_t pid, uint64_t e, struct entry *o)
{
    uint8_t raw[0x18];
    memset(o, 0, sizeof(*o));
    if (rd(pid, e, raw, sizeof(raw)) != 0) return -1;
    memcpy(&o->vt, raw, 8);
    if (o->vt == VT_PLAIN) {
        o->kind = 0; o->text_slot = e + PLAIN_TEXT;
        memcpy(&o->text, raw + PLAIN_TEXT, 8);
    } else if (o->vt == VT_VARIANT) {
        uint64_t arr;
        o->kind = 1;
        memcpy(&o->variants, raw + VAR_COUNT, 4);
        memcpy(&arr, raw + VAR_ARRAY, 8);
        o->text_slot = arr;
        o->text = arr ? rd64(pid, arr) : 0;
    } else {
        o->kind = -1;
    }
    return 0;
}

#endif /* TABLES_H */
