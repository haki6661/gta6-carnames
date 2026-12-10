/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Runs payload/install.c and payload/undo.c on the PC against the fake game of fake.h.
 * It proves that the installer writes what install.h says, where it says, that it leaves
 * alone what it must leave alone, and that the undo brings every byte back. It proves
 * nothing about the real game. Build and run: tests/run.sh
 */
#include "fake.h"
#define MAX_PASSES 2
static void (*g_between)(void);
#define BETWEEN_PASSES(n) do { if ((n) == 1 && g_between) g_between(); } while (0)
#define STOP_WAIT_S 1
#define main install_main
#include "../payload/install.c"
#undef main
#define main undo_main
#include "../payload/undo.c"
#undef main

static struct table g_ta;
/* The text the game would show for a hash, looked up in table A the way the game does. */
static const char *shown(uint32_t hash, uint64_t *ptr)
{
    static char text[TEXT_MAX];
    struct entry en;
    const uint64_t e = live_find(0, &g_ta, hash);
    if (ptr) *ptr = 0;
    if (!e || entry_read(0, e, &en) != 0) return "(no entry)";
    if (ptr) *ptr = en.text;
    return rd_exact(0, en.text, text, sizeof(text)) < 0 ? "(unreadable)" : text;
}
static int in_gaps(uint64_t p)
{
    static const struct { uint64_t rva, len; } gaps[] = BSS_GAPS;
    for (size_t i = 0; i < sizeof(gaps) / sizeof(gaps[0]); ++i)
        if (p >= IMG_BASE + gaps[i].rva && p < IMG_BASE + gaps[i].rva + gaps[i].len) return 1;
    return 0;
}
/* A third table (pool slot 6) with one of our rows, appearing between two passes. */
static void late_table(void)
{
    uint64_t base;
    const uint64_t storage = rd64(0, POOL_STORAGE), alive = rd64(0, POOL_ALIVE);
    poke64(storage + 6 * 0x20, new_table(4, &base));
    insert(base, 4, INSTALL[5].hash, plain_entry(INSTALL[5].was));
    uint8_t bits; rd(0, alive, &bits, 1); bits |= 1 << 6; poke(alive, &bits, 1);
}
static void check(int ok, const char *what)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}
/* How many rows from 3 on show which text; rows 0-2 are the special ones. */
static void count(int *now, int *was, int *own_ok, int own_rows_only)
{
    *now = *was = *own_ok = 0;
    for (size_t n = 3; n < INSTALL_COUNT; ++n) {
        if (own_rows_only >= 0 && (INSTALL[n].own != 0) != own_rows_only) continue;
        uint64_t p; const char *t = shown(INSTALL[n].hash, &p);
        if (strcmp(INSTALL[n].now, INSTALL[n].was) == 0) continue;   /* nothing to tell apart */
        if (strcmp(t, INSTALL[n].now) == 0) ++*now;
        else if (strcmp(t, INSTALL[n].was) == 0) ++*was;
        if (INSTALL[n].own && p == INSTALL[n].own && in_gaps(p)) ++*own_ok;
    }
}
static int bss_dirty(void)
{
    uint8_t b[0x3000]; int n = 0;
    rd(0, IMG_BASE + 0xE7C5000ULL, b, sizeof(b));
    for (size_t i = 0; i < sizeof(b); ++i) n += b[i] != 0;
    return n;
}

int main(void)
{
    fake_game();
    remove(JOURNAL); remove(JOURNAL ".old"); remove(JOURNAL ".done"); remove(RUNNING); remove(STOPFILE);

    /* Table A: every row. Row 0 is not there, row 1 has another text, row 2 has variants. */
    for (size_t n = 1; n < INSTALL_COUNT; ++n) {
        if (n == 1) insert(g_base_a, 256, INSTALL[n].hash, plain_entry("Something else"));
        else if (n == 2) insert(g_base_a, 256, INSTALL[n].hash, variant_entry(INSTALL[n].was));
        else insert(g_base_a, 256, INSTALL[n].hash, plain_entry(INSTALL[n].was));
    }
    insert(g_base_b, 4, INSTALL[3].hash, plain_entry(INSTALL[3].was));   /* a second table */
    pool_read(0); table_head(0, 2, &g_ta);

    int total = (int)INSTALL_COUNT - 3, own_rows = 0, now, was, own_ok;
    for (size_t n = 3; n < INSTALL_COUNT; ++n) {
        if (strcmp(INSTALL[n].now, INSTALL[n].was) == 0) { --total; continue; }
        own_rows += INSTALL[n].own != 0;
    }
    char line[256];

    uint8_t *snap = malloc(g_heap_used); const size_t snap_n = g_heap_used; memcpy(snap, g_heap, snap_n);
    printf("---- 1. install ----\n");
    int rc = install_main();
    count(&now, &was, &own_ok, -1);
    snprintf(line, sizeof(line), "installer returned 0, all %d ordinary rows show the new text (%d do)", total, now);
    check(rc == 0 && now == total, line);
    snprintf(line, sizeof(line), "all %d longer texts are reached by a pointer into the bss gaps (%d are)", own_rows, own_ok);
    check(own_ok == own_rows && own_rows > 0, line);
    check(strcmp(shown(INSTALL[1].hash, NULL), "Something else") == 0, "a row with an unexpected text is left alone");
    check(strcmp(shown(INSTALL[2].hash, NULL), INSTALL[2].was) == 0, "a row with variants is left alone");
    { const int l = lock_take(); check(l >= 0, "the lock is free after the installer ended"); lock_drop(l); }

    printf("---- 2. install again: nothing left to do ----\n");
    const int writes = g_writes;
    rc = install_main();
    check(rc == 0 && g_writes == writes, "a second run writes nothing");

    printf("---- 3. undo ----\n");
    rc = undo_main();
    count(&now, &was, &own_ok, -1);
    snprintf(line, sizeof(line), "undo returned 0, all %d rows show the old text again (%d do)", total, was);
    check(rc == 0 && was == total && now == 0, line);
    check(bss_dirty() == 0, "the bss gaps are all zero again");
    check(memcmp(snap, g_heap, snap_n) == 0, "every byte of the game's heap is as it was before the install");
    free(snap);
    check(file_exists(JOURNAL ".done") && !file_exists(JOURNAL), "the journal is put aside");

    printf("---- 4. somebody else lives in the free memory ----\n");
    poke(POOL[0].addr + 1, "X", 1);
    rc = install_main();
    count(&now, &was, &own_ok, 1);
    snprintf(line, sizeof(line), "no pointer is changed: %d of %d longer rows keep the old text", was, own_rows);
    check(rc == 0 && was == own_rows && own_ok == 0, line);
    count(&now, &was, &own_ok, 0);
    snprintf(line, sizeof(line), "the %d rows that fit over the old text are still written (%d are)", total - own_rows, now);
    check(now == total - own_rows, line);
    check(bss_dirty() == 1, "the free memory was not touched");
    rc = undo_main();
    count(&now, &was, &own_ok, -1);
    check(rc == 0 && was == total, "undo brings everything back");
    poke(POOL[0].addr + 1, "", 1);

    printf("---- 5. writes fail ----\n");
    g_wr_fail = 1;
    rc = install_main();
    count(&now, &was, &own_ok, -1);
    check(was == total && now == 0 && bss_dirty() == 0, "nothing changed, nothing half-written");
    g_wr_fail = 0;
    undo_main();

    printf("---- 6. another build of the game ----\n");
    uint8_t other = 0xE9; poke(TEXT_FIND, &other, 1);          /* another mod's hook on text_find */
    rc = install_main();
    count(&now, &was, &own_ok, -1);
    check(rc == 0 && now == total, "a hooked text_find does not keep the installer out");
    undo_main();
    const int before = g_writes;
    other = 0x90; poke(TABLE_FIND + 3, &other, 1);
    rc = install_main();
    check(rc == 1 && g_writes == before, "with another table_find the installer refuses and writes nothing");
    other = 0xff; poke(TABLE_FIND + 3, &other, 1);

    printf("---- 7. a table is loaded while the installer runs ----\n");
    g_between = late_table;
    rc = install_main();
    g_between = NULL;
    {
        struct table tc; struct entry en; char text[TEXT_MAX];
        pool_read(0); table_head(0, 6, &tc);
        const uint64_t e = live_find(0, &tc, INSTALL[5].hash);
        entry_read(0, e, &en); rd_exact(0, en.text, text, sizeof(text));
        check(rc == 0 && strcmp(text, INSTALL[5].now) == 0, "its rows are written in the next pass");
    }

    printf("---- 8. undo after the game dropped a table ----\n");
    /* Row 4 of table A: its entry now points to another buffer that happens to hold the same
     * new text, exactly that long. The undo must not write the longer old text there. */
    {
        const uint64_t e = live_find(0, &g_ta, INSTALL[4].hash);
        const uint64_t fresh = heap(INSTALL[4].now, strlen(INSTALL[4].now) + 1);
        const uint64_t guard = heap("GUARD", 6);
        poke64(e + PLAIN_TEXT, fresh);
        rc = undo_main();
        char g[8]; rd(0, guard, g, 6);
        uint64_t p; const char *t = shown(INSTALL[4].hash, &p);
        check(strcmp(g, "GUARD") == 0 && p == fresh && strcmp(t, INSTALL[4].now) == 0,
              "a place that is no longer ours is left alone");
        count(&now, &was, &own_ok, -1);
        snprintf(line, sizeof(line), "everything else is restored (%d of %d)", was, total - 1);
        check(was >= total - 1, line);
    }

    printf("---- 9. the journal ----\n");
    g_wr_fail = 1;
    install_main();                                          /* 2 passes of failing writes */
    g_wr_fail = 0;
    {
        struct stat st; stat(JOURNAL, &st);
        const long recs = ((long)st.st_size - (long)sizeof(struct j_head)) / (long)sizeof(struct j_rec);
        snprintf(line, sizeof(line), "failing writes are journalled once, not once per pass (%ld records)", recs);
        check(recs <= (long)INSTALL_COUNT + (long)POOL_TEXTS, line);
        FILE *f = fopen(JOURNAL, "ab"); fwrite("torn", 1, 4, f); fclose(f);      /* a cut-off record */
        rc = install_main();
        stat(JOURNAL, &st);
        check(rc == 0 && ((long)st.st_size - (long)sizeof(struct j_head)) % (long)sizeof(struct j_rec) == 0,
              "a cut-off record is dropped and the journal stays aligned");
        rc = undo_main();
        check(rc == 0, "and the undo still works on it");
    }

    printf("\n%d checks failed\n", g_failed);
    return g_failed != 0;
}
