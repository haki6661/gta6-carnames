/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Writing into the game, and the journal that makes every write undoable.
 * Shared by the installer and the undo payload. This is the only place that writes.
 *
 * Rule: a write is put into the journal and the journal is on disk BEFORE it is made. A journal
 * record that was never carried out is harmless for the undo, which restores a place only
 * when it still holds exactly what the record says was written there.
 *
 * Files in /data/gta6-carnames:
 *   journal.bin  header + records, for one run of the game
 *   running      locked by the resident installer while it lives
 *   stop         created by the undo payload: the installer ends at its next pass
 */
#ifndef JOURNAL_H
#define JOURNAL_H

#include <fcntl.h>
#include <sys/file.h>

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
    uint8_t  type, pad[3];      /* pad[0]: 0 for a plain entry, else the variant's index + 1 */
    uint32_t hash;
    uint32_t len;               /* bytes written, with the final NUL for texts */
    uint64_t addr;
    uint64_t old_ptr, new_ptr;  /* J_PTR */
    char     was[TEXT_MAX];     /* J_TEXT: the old text; J_POOL: empty */
    char     now[TEXT_MAX];     /* J_TEXT, J_POOL: the new text */
};

static FILE *g_journal;

/* Opens the journal for this run of the game. A journal of another run is stale - the game
 * that it describes is gone, and with it everything that was written - and is put aside.
 * A record that was cut off (payload killed, disk full) is dropped, so that the ones that
 * follow stay aligned. */
static int journal_open(pid_t pid, long game_start)
{
    struct j_head h;
    FILE *f = fopen(JOURNAL, "rb");
    if (f) {
        const int same = fread(&h, sizeof(h), 1, f) == 1 && h.magic == J_MAGIC &&
                         h.pid == (int32_t)pid && h.game_start == (int64_t)game_start;
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fclose(f);
        if (same) {
            const long whole = (long)sizeof(h) + (size - (long)sizeof(h)) / (long)sizeof(struct j_rec) * (long)sizeof(struct j_rec);
            if (whole != size && truncate(JOURNAL, whole) != 0) return -1;
            g_journal = fopen(JOURNAL, "ab");
            return g_journal ? 0 : -1;
        }
        rename(JOURNAL, JOURNAL ".old");
    }
    g_journal = fopen(JOURNAL, "wb");
    if (!g_journal) return -1;
    h = (struct j_head){J_MAGIC, (int32_t)pid, (int64_t)game_start};
    fwrite(&h, sizeof(h), 1, g_journal);
    fflush(g_journal); fsync(fileno(g_journal));
    return 0;
}

/* Appends a record. It is on disk only after journal_sync. */
static int journal_put(const struct j_rec *r)
{
    return g_journal && fwrite(r, sizeof(*r), 1, g_journal) == 1 ? 0 : -1;
}
static int journal_sync(void)
{
    if (!g_journal || fflush(g_journal) != 0) return -1;
    fsync(fileno(g_journal));
    return 0;
}

/* The exact bytes of a text in the game, without the tidying of rd_text. -1 when unreadable
 * or longer than the buffer. Reads page by page, so a short text right before the end of a
 * mapping is still read. */
static int rd_exact(pid_t pid, uint64_t addr, char *dst, size_t cap)
{
    memset(dst, 0, cap);
    if (addr < 0x10000) return -1;
    size_t have = 0;
    while (have < cap - 1) {
        size_t n = 0x1000 - (size_t)((addr + have) & 0xFFF);
        if (n > cap - 1 - have) n = cap - 1 - have;
        if (rd(pid, addr + have, dst + have, n) != 0) return -1;
        if (memchr(dst + have, 0, n)) return (int)strlen(dst);
        have += n;
    }
    dst[cap - 1] = 0;
    return -1;                          /* no NUL within the buffer: not one of our texts */
}

/* Only one installer at a time, and the undo must know whether one lives: a lock on the
 * "running" file, held as long as the installer runs. Returns the descriptor, or -1 when
 * somebody else holds it. */
static int lock_take(void)
{
    const int fd = open(RUNNING, O_CREAT | O_RDWR, 0666);
    if (fd < 0) return -1;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) { close(fd); return -1; }
    return fd;
}
static void lock_drop(int fd) { if (fd >= 0) { flock(fd, LOCK_UN); close(fd); } }

/* Is the address range one of the free pieces we may use? */
__attribute__((unused)) static int in_bss_gaps(uint64_t addr, size_t len)
{
    static const struct { uint64_t rva, len; } gaps[] = BSS_GAPS;
    for (size_t i = 0; i < sizeof(gaps) / sizeof(gaps[0]); ++i)
        if (addr >= IMG_BASE + gaps[i].rva && addr + len <= IMG_BASE + gaps[i].rva + gaps[i].len) return 1;
    return 0;
}

__attribute__((unused)) static int file_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }

#endif /* JOURNAL_H */
