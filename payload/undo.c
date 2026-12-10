/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * gta6-carnames-undo - takes back what the installer wrote, from its journal.
 *
 * NOT YET RUN ON A CONSOLE.
 *
 * It asks a resident installer to stop, waits for it, and then walks the journal backwards.
 * A place is restored only when it still holds exactly what the journal says was written
 * there; everything else is left alone and counted. The texts in the free memory are zeroed
 * last, and only when no pointer was left turned to them.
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

int main(void)
{
    mkdir(OUT_DIR, 0777);
    g_log = fopen(OUT_LOG, "a");
    out("---- gta6-carnames undo ----");

    /* stop the installer */
    FILE *f = fopen(STOPFILE, "w");
    if (f) fclose(f);
    for (int i = 0; i < STOP_WAIT_S && file_exists(RUNNING); ++i) sleep(1);
    if (file_exists(RUNNING)) {
        int other = 0;
        f = fopen(RUNNING, "r");
        if (f) { if (fscanf(f, "%d", &other) != 1) other = 0; fclose(f); }
        if (other > 0 && kill(other, 0) == 0) {
            notify("Car names undo: the installer does not stop - nothing undone");
            return 1;
        }
        remove(RUNNING);                 /* left behind by an installer that died */
    }
    remove(STOPFILE);

    long start = 0;
    const pid_t pid = find_game(&start);
    f = fopen(JOURNAL, "rb");
    if (!f) { notify("Car names undo: no journal, nothing to undo"); return 0; }
    struct j_head h;
    if (fread(&h, sizeof(h), 1, f) != 1 || h.magic != J_MAGIC) {
        fclose(f); notify("Car names undo: journal not readable - nothing undone"); return 1;
    }
    if (!pid || h.pid != (int32_t)pid || h.game_start != (int64_t)start) {
        fclose(f); rename(JOURNAL, JOURNAL ".old");
        notify("Car names undo: the journal is from an earlier run of the game - nothing to undo");
        return 0;
    }
    fseek(f, 0, SEEK_END);
    const long n = (ftell(f) - (long)sizeof(h)) / (long)sizeof(struct j_rec);
    struct j_rec *rec = n > 0 ? malloc((size_t)n * sizeof(*rec)) : NULL;
    fseek(f, (long)sizeof(h), SEEK_SET);
    if (n > 0 && (!rec || fread(rec, sizeof(*rec), (size_t)n, f) != (size_t)n)) {
        fclose(f); free(rec); notify("Car names undo: journal not readable - nothing undone"); return 1;
    }
    fclose(f);

    int texts = 0, ptrs = 0, pools = 0, gone = 0, failed = 0, ptr_left = 0;
    char cur[TEXT_MAX];
    for (long i = n - 1; i >= 0; --i) {                 /* pointers and texts, newest first */
        const struct j_rec *r = &rec[i];
        if (r->magic != J_MAGIC) { ++failed; continue; }
        if (r->type == J_PTR) {
            if (rd64(pid, r->addr) != r->new_ptr) { ++gone; continue; }        /* not ours any more */
            if (rd64(pid, r->addr - PLAIN_TEXT) != VT_PLAIN) { ++gone; continue; }
            const uint64_t p = r->old_ptr;
            if (wr(pid, r->addr, &p, 8) != 0 || rd64(pid, r->addr) != p) { ++failed; ++ptr_left; continue; }
            ++ptrs;
        } else if (r->type == J_TEXT) {
            if (rd_exact(pid, r->addr, cur, sizeof(cur)) < 0 || strcmp(cur, r->now) != 0) { ++gone; continue; }
            if (wr(pid, r->addr, r->was, strlen(r->was) + 1) != 0) { ++failed; continue; }
            ++texts;
        }
    }
    for (long i = n - 1; i >= 0 && !ptr_left; --i) {    /* then the texts of our own */
        const struct j_rec *r = &rec[i];
        if (r->magic != J_MAGIC || r->type != J_POOL || r->len == 0 || r->len > TEXT_MAX) continue;
        static const char zero[TEXT_MAX];
        if (rd(pid, r->addr, cur, r->len) != 0 || memcmp(cur, r->now, r->len) != 0) { ++gone; continue; }
        if (wr(pid, r->addr, zero, r->len) != 0) { ++failed; continue; }
        ++pools;
    }
    free(rec);
    out("undone: %d texts, %d pointers, %d texts of our own cleared; %d places were no longer ours, %d failed",
        texts, ptrs, pools, gone, failed);
    if (!failed) rename(JOURNAL, JOURNAL ".done");
    notify("Car names undo: %d names restored%s", texts + ptrs, failed ? ", some failed (see install.log)" : "");
    return failed ? 1 : 0;
}
