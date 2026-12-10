/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Writing into the game, and the journal that makes every write undoable.
 * Shared by the installer and the undo payload. This is the only place that writes.
 *
 * Rule: a write is put into the journal and flushed to disk BEFORE it is made. A journal
 * record that was never carried out is harmless for the undo, which restores a place only
 * when it still holds exactly what the record says was written there.
 *
 * Files in /data/gta6-carnames:
 *   journal.bin  header + records, for one run of the game
 *   running      the pid of the resident installer, while it lives
 *   stop         created by the undo payload: the installer ends at its next pass
 */
#ifndef JOURNAL_H
#define JOURNAL_H

#define JOURNAL  OUT_DIR "/journal.bin"
#define RUNNING  OUT_DIR "/running"
#define STOPFILE OUT_DIR "/stop"

#ifndef HAVE_WR                 /* the host test brings its own */
static int wr(pid_t pid, uint64_t addr, const void *src, size_t len)
{
    if (pid <= 0 || addr < 0x10000) return -1;
    return kernel_proc_copyin(pid, src, (intptr_t)addr, len);
}
#endif

#define J_MAGIC 0x314A4343u     /* "CCJ1" */
enum { J_TEXT = 1,              /* new text written over the old one at addr */
       J_PTR  = 2,              /* text pointer at addr changed from old_ptr to new_ptr */
       J_POOL = 3 };            /* a text of our own written into free memory at addr */

struct j_head { uint32_t magic; int32_t pid; int64_t game_start; };
struct j_rec {
    uint32_t magic;
    uint8_t  type, pad[3];
    uint32_t hash;
    uint32_t len;               /* bytes written, with the final NUL for texts */
    uint64_t addr;
    uint64_t old_ptr, new_ptr;  /* J_PTR */
    char     was[TEXT_MAX];     /* J_TEXT: the old text; J_POOL: empty */
    char     now[TEXT_MAX];     /* J_TEXT, J_POOL: the new text */
};

static FILE *g_journal;

/* Opens the journal for this run of the game. A journal of another run is stale - the game
 * that it describes is gone, and with it everything that was written - and is put aside. */
static int journal_open(pid_t pid, long game_start)
{
    struct j_head h;
    FILE *f = fopen(JOURNAL, "rb");
    if (f) {
        const int same = fread(&h, sizeof(h), 1, f) == 1 && h.magic == J_MAGIC &&
                         h.pid == (int32_t)pid && h.game_start == (int64_t)game_start;
        fclose(f);
        if (same) { g_journal = fopen(JOURNAL, "ab"); return g_journal ? 0 : -1; }
        rename(JOURNAL, JOURNAL ".old");
    }
    g_journal = fopen(JOURNAL, "wb");
    if (!g_journal) return -1;
    h = (struct j_head){J_MAGIC, (int32_t)pid, (int64_t)game_start};
    fwrite(&h, sizeof(h), 1, g_journal);
    fflush(g_journal); fsync(fileno(g_journal));
    return 0;
}

static int journal_put(const struct j_rec *r)
{
    if (!g_journal || fwrite(r, sizeof(*r), 1, g_journal) != 1) return -1;
    if (fflush(g_journal) != 0) return -1;
    fsync(fileno(g_journal));
    return 0;
}

/* The exact bytes of a text in the game, without the tidying of rd_text. -1 when unreadable
 * or longer than the buffer. */
static int rd_exact(pid_t pid, uint64_t addr, char *dst, size_t cap)
{
    memset(dst, 0, cap);
    if (addr < 0x10000) return -1;
    size_t want = cap - 1;
    while (want >= 8 && rd(pid, addr, dst, want) != 0) want /= 2;
    if (want < 8) return -1;
    dst[want] = 0;
    const size_t n = strlen(dst);
    return n < want ? (int)n : -1;      /* no NUL inside what we could read: not a short text */
}

static int file_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }

#endif /* JOURNAL_H */
