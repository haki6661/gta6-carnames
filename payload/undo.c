/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * gta6-carnames-undo - takes back what the installer wrote, from its journal.
 *
 * NOT YET RUN ON A CONSOLE.
 *
 * It asks a resident installer to stop, waits until that one has let go of its lock, and
 * then walks the journal backwards. It does not trust the addresses in the journal: the game
 * may have dropped the table since, and the memory may hold something else by now. For every
 * record it looks the label up again in the tables that are loaded now, and restores only
 * when that entry is still the one the record describes and still holds what was written.
 * Everything else is left alone and counted. The texts in the free memory are zeroed last,
 * and only when no pointer was left turned to them.
 *
 * A journal of an earlier run of the game needs no undo: that game is gone. Restarting the
 * game is always the complete undo.
 *
 * Log: /data/gta6-carnames/install.log
 */
#define OUT_LOG OUT_DIR "/install.log"
#include "common.h"
#include "tables.h"
#include "journal.h"

#ifndef STOP_WAIT_S
#define STOP_WAIT_S 90
#endif

/* The entry that carries the hash now and matches the record, in any loaded table: its text
 * pointer - of the plain entry or of the recorded variant - must be the one the record says. */
static int find_live(pid_t pid, const struct j_rec *r)
{
    const int variant = (int)r->pad[0] - 1;
    for (int i = 0; i < g_tabs; ++i) {
        const uint64_t e = copy_find(&g_tab[i], r->hash);
        uint8_t raw[0x18]; uint64_t vt, slot, text = 0;
        if (!e || rd(pid, e, raw, sizeof(raw)) != 0) continue;
        memcpy(&vt, raw, 8);
        if (variant < 0) {
            if (vt != VT_PLAIN) continue;
            slot = e + PLAIN_TEXT; memcpy(&text, raw + PLAIN_TEXT, 8);
        } else {
            uint32_t count; uint64_t arr;
            if (vt != VT_VARIANT) continue;
            memcpy(&count, raw + VAR_COUNT, 4); memcpy(&arr, raw + VAR_ARRAY, 8);
            if ((uint32_t)variant >= count || arr < 0x10000) continue;
            slot = arr + (uint64_t)variant * VAR_SIZE; text = rd64(pid, slot);
        }
        if (r->type == J_TEXT && text == r->addr) return 1;
        if (r->type == J_PTR && slot == r->addr && text == r->new_ptr) return 1;
    }
    return 0;
}

int main(void)
{
    mkdir(OUT_DIR, 0777);
    g_log = fopen(OUT_LOG, "a");
    out("---- gta6-carnames undo ----");

    /* stop the installer and wait for its lock */
    FILE *f = fopen(STOPFILE, "w");
    if (f) fclose(f);
    int lock = -1;
    for (int i = 0; i <= STOP_WAIT_S && (lock = lock_take()) < 0; ++i) sleep(1);
    if (lock < 0) {
        remove(STOPFILE);
        notify("Car names undo: the installer does not stop - nothing undone");
        return 1;
    }
    int rc = 1;
    struct j_rec *rec = NULL;
    for (int i = 0; i < g_tabs; ++i) { free(g_tab[i].copy); g_tab[i].copy = NULL; }
    g_tabs = 0;

    long start = 0;
    const pid_t pid = find_game(&start);
    f = fopen(JOURNAL, "rb");
    if (!f) { notify("Car names undo: no journal, nothing to undo"); rc = 0; goto end; }
    struct j_head h;
    if (fread(&h, sizeof(h), 1, f) != 1 || h.magic != J_MAGIC) {
        fclose(f); notify("Car names undo: journal not readable - nothing undone"); goto end;
    }
    if (!pid || h.pid != (int32_t)pid || h.game_start != (int64_t)start) {
        fclose(f); rename(JOURNAL, JOURNAL ".old");
        notify("Car names undo: the journal is from an earlier run of the game - nothing to undo");
        rc = 0; goto end;
    }
    fseek(f, 0, SEEK_END);
    const long n = (ftell(f) - (long)sizeof(h)) / (long)sizeof(struct j_rec);   /* whole records only */
    rec = n > 0 ? malloc((size_t)n * sizeof(*rec)) : NULL;
    fseek(f, (long)sizeof(h), SEEK_SET);
    if (n > 0 && (!rec || fread(rec, sizeof(*rec), (size_t)n, f) != (size_t)n)) {
        fclose(f); notify("Car names undo: journal not readable - nothing undone"); goto end;
    }
    fclose(f);

    /* the tables as they are loaded now */
    if (pool_read(pid) != 0) { notify("Car names undo: text tables not readable - nothing undone"); goto end; }
    for (uint32_t i = 0; i < g_count && g_tabs < MAX_TABLES; ++i) {
        struct table t;
        if (table_head(pid, i, &t) != 0 || table_copy(pid, &t) != 0) continue;
        g_tab[g_tabs++] = t;
    }

    int texts = 0, ptrs = 0, pools = 0, gone = 0, failed = 0, ptr_left = 0;
    char cur[TEXT_MAX];
    for (long i = n - 1; i >= 0; --i) {                 /* pointers and texts, newest first */
        const struct j_rec *r = &rec[i];
        if (r->magic != J_MAGIC) { ++failed; continue; }
        if (r->type != J_PTR && r->type != J_TEXT) continue;
        if (!find_live(pid, r)) { ++gone; continue; }      /* dropped, reloaded or never written */
        if (r->type == J_PTR) {
            /* the old text must still be where the old pointer says, or there is nothing to go back to */
            if (rd_exact(pid, r->old_ptr, cur, sizeof(cur)) < 0 || strcmp(cur, r->was) != 0) { ++gone; ++ptr_left; continue; }
            const uint64_t p = r->old_ptr;
            if (wr(pid, r->addr, &p, 8) != 0 || rd64(pid, r->addr) != p) { ++failed; ++ptr_left; continue; }
            ++ptrs;
        } else {
            if (rd_exact(pid, r->addr, cur, sizeof(cur)) < 0 || strcmp(cur, r->now) != 0) { ++gone; continue; }
            if (wr(pid, r->addr, r->was, strlen(r->was) + 1) != 0) { ++failed; continue; }
            ++texts;
        }
    }
    for (long i = n - 1; i >= 0 && !ptr_left; --i) {    /* then the texts of our own */
        const struct j_rec *r = &rec[i];
        static const char zero[TEXT_MAX];
        if (r->magic != J_MAGIC || r->type != J_POOL || r->len == 0 || r->len > TEXT_MAX) continue;
        /* Anywhere in the bss tail, not only in today's list of gaps: a journal may have been
         * written by a build with another list. What is cleared is only what still holds
         * exactly the text the record says we put there. */
        if (r->addr < IMG_BASE + 0xE7C54E8ULL || r->addr + r->len > IMG_BASE + 0xE7C8000ULL) { ++failed; continue; }
        if (rd(pid, r->addr, cur, r->len) != 0 || memcmp(cur, r->now, r->len) != 0) continue;
        if (wr(pid, r->addr, zero, r->len) != 0) { ++failed; continue; }
        ++pools;
    }
    out("undone: %d texts, %d pointers, %d texts of our own cleared; %d places were no longer ours, "
        "%d failed%s", texts, ptrs, pools, gone, failed,
        ptr_left ? "; a pointer could not be turned back, so our texts stay in the free memory" : "");
    if (!failed) rename(JOURNAL, JOURNAL ".done");
    notify("Car names undo: %d names restored%s", texts + ptrs, failed ? ", some failed (see install.log)" : "");
    rc = failed ? 1 : 0;
end:
    for (int i = 0; i < g_tabs; ++i) { free(g_tab[i].copy); g_tab[i].copy = NULL; }
    g_tabs = 0;
    free(rec);
    remove(STOPFILE);
    lock_drop(lock);
    return rc;
}
