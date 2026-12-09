/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Shared scaffolding of this project's payloads: log, notifications, finding GTA 6,
 * the addresses in the game and **reading** from game memory.
 *
 * There is deliberately no write function here. A payload that includes only this header
 * cannot change the game, not even by accident. Whoever wants to write brings their own.
 *
 * Each program sets its own OUT_LOG before including and opens g_log itself.
 *
 * Same pattern as gemein.h in gta6-blinker.
 */
#ifndef COMMON_H
#define COMMON_H

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>
#include <ps5/kernel.h>

#define TITLE_ID "PPSA38500"
#define COMM     "eboot.bin"
#define OUT_DIR  "/data/gta6-carnames"

/* All addresses absolute. GTA 6 01.002.001 loads at a fixed 0x400000; that is checked. */
#define IMG_BASE 0x00400000ULL

/* ---- The text system, read from the disassembly of eboot.bin 01.002.001 (docs/name-source.md).
 * Nothing of this was measured on a console yet; the probe checks every one of them. ---- */

/* entry *text_find(u32 slot[2], u32 hash, bool flag, void *opt): walks the loaded text tables,
 * returns the entry object of the first table that has the hash. 144 call sites. */
#define TEXT_FIND        (IMG_BASE + 0x1F6B340ULL)
/* entry *table_find(u32 table_handle, u32 hash): one table. Called from TEXT_FIND only. */
#define TABLE_FIND       (IMG_BASE + 0x8BE9B30ULL)
#define TABLE_FIND_CALL1 (IMG_BASE + 0x1F6B60FULL) /* the two calls of TABLE_FIND inside TEXT_FIND */
#define TABLE_FIND_CALL2 (IMG_BASE + 0x1F6B6B6ULL)
/* bool entry->get(this, u8 selector, out *o): fills o, the text pointer goes to o+0x18.
 * Slot +0x10 of the two entry classes. */
#define ENTRY_GET_PLAIN   (IMG_BASE + 0x8BCDBE0ULL)
#define ENTRY_GET_VARIANT (IMG_BASE + 0x8BCDC00ULL)
#define VT_PLAIN          (IMG_BASE + 0xA3B7D20ULL) /* vtable of the plain entry: {vt, char *text} */
#define VT_VARIANT        (IMG_BASE + 0xA3B7D80ULL) /* vtable of the entry with variants */
#define VT_SLOT_GET       0x10

/* The pool of loaded text tables, as TABLE_FIND reads it. */
#define POOL_STORAGE (IMG_BASE + 0xE76B238ULL) /* u64: base of the slots */
#define POOL_STRIDE  (IMG_BASE + 0xE76B240ULL) /* u32: bytes per slot; a slot starts with a pointer */
#define POOL_COUNT   (IMG_BASE + 0xE76B244ULL) /* u32: number of slots */
#define POOL_ALIVE   (IMG_BASE + 0xE76B258ULL) /* u64: bitmap, one bit per slot */

/* A table is an open-addressing map in groups of 16 ("swiss table"):
 *   slot -> object -> map { u32 groups (power of two); u32 ?; u64 group_base }
 *   group (0x110 bytes): 16 control bytes, then 16 x { u32 hash; u32 ?; u64 entry }
 *   control byte = hash & 0x7F when used, sign bit set when empty
 *   start group = (hash >> 7) & (groups - 1), then +1 until a group has an empty control byte */
#define GROUP_SIZE   0x110
#define GROUP_SLOTS  16
#define PLAIN_TEXT   0x08  /* plain entry: char *text */
#define VAR_COUNT    0x0C  /* variant entry: u32 count */
#define VAR_ARRAY    0x10  /* variant entry: pointer to count x 0x20 bytes, each starting with char *text */
#define VAR_SIZE     0x20

/* The two vehicle natives. Read: both look the model up and take the u32 at +0x120 of its
 * model info - a label hash, not a string. Kept here so the probe can fingerprint them. */
#define NATIVE_DISPLAY_NAME (IMG_BASE + 0x6DC1510ULL)
#define NATIVE_MAKE_NAME    (IMG_BASE + 0x6DC6680ULL)

/* Free memory this mod would use if it ever needs code in the game (shared map: src/caves.map
 * in ZiZc3/VI-Patch). The probe only looks whether it is zero and stays zero. */
#define GAP_TEXT     (IMG_BASE + 0x8F6B3B1ULL)
#define GAP_TEXT_LEN 0x34F                       /* up to 0x8F6B700, 847 bytes */
#define GAP_BSS      (IMG_BASE + 0xE7C56D0ULL)
#define GAP_BSS_LEN  0x930                       /* up to 0xE7C6000, 2352 bytes */

/* Do not touch a freshly started GTA 6: in gta6-phone it died three times about 37 s after
 * start when memory was read too early. */
#define GRACE_S 120

static FILE *g_log;
static void out(const char *fmt, ...)
{
    va_list a; char ts[32]; time_t t = time(NULL); struct tm tm;
    localtime_r(&t, &tm); strftime(ts, sizeof(ts), "%H:%M:%S", &tm);
    if (g_log) {
        fprintf(g_log, "%s ", ts);
        va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
        fputc('\n', g_log); fflush(g_log);
    }
}

typedef struct { char pad[45]; char message[3075]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
static void notify(const char *fmt, ...)
{
    notify_request_t r; va_list a;
    memset(&r, 0, sizeof(r));
    va_start(a, fmt); vsnprintf(r.message, sizeof(r.message), fmt, a); va_end(a);
    out("Notification: %s", r.message);
    sceKernelSendNotificationRequest(0, &r, sizeof(r), 0);
}

typedef struct { uint8_t raw[256]; } app_info_buf_t;
int sceKernelGetAppInfo(pid_t pid, app_info_buf_t *info);
static int has_title(pid_t pid)
{
    app_info_buf_t info; const size_t n = strlen(TITLE_ID);
    memset(&info, 0, sizeof(info));
    if (sceKernelGetAppInfo(pid, &info) != 0) return 0;
    for (size_t i = 0; i + n <= sizeof(info.raw); ++i)
        if (memcmp(info.raw + i, TITLE_ID, n) == 0) return 1;
    return 0;
}

/* Finds GTA 6 and returns via start when it was started. */
static pid_t find_game(long *start)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0; pid_t found = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) != 0) return 0;
    size += size / 4;
    uint8_t *buf = malloc(size);
    if (!buf) return 0;
    if (sysctl(mib, 4, buf, &size, NULL, 0) != 0) { free(buf); return 0; }
    for (uint8_t *p = buf; p + sizeof(struct kinfo_proc) <= buf + size;) {
        const struct kinfo_proc *ki = (const struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid == getpid() || strcmp(ki->ki_comm, COMM) != 0) continue;
        if (!has_title(ki->ki_pid)) continue;
        found = ki->ki_pid; *start = (long)ki->ki_start.tv_sec; break;
    }
    free(buf);
    return found;
}

/* Reading goes through the kernel and does not hook into the game - that is safe. */
static int rd(pid_t pid, uint64_t addr, void *dst, size_t len)
{
    if (pid <= 0 || addr < 0x10000) return -1;
    return kernel_proc_copyout(pid, (intptr_t)addr, dst, len);
}

static uint64_t rd64(pid_t pid, uint64_t addr)
{
    uint64_t v = 0;
    return rd(pid, addr, &v, 8) == 0 ? v : 0;
}

static uint32_t rd32(pid_t pid, uint64_t addr)
{
    uint32_t v = 0;
    return rd(pid, addr, &v, 4) == 0 ? v : 0;
}

/* Waits for GTA 6, observes the grace period and checks the load address.
 * Returns the pid, or 0 - then the reason is already in the log and as a notification. */
static pid_t get_game(const char *who)
{
    pid_t pid = 0; long start = 0;
    for (int i = 0; i < 120 && !pid; ++i) {     /* wait up to 10 minutes for GTA 6 */
        pid = find_game(&start);
        if (!pid) sleep(5);
    }
    if (!pid) { notify("%s: GTA 6 is not running", who); return 0; }

    const long now = (long)time(NULL);
    if (now - start < GRACE_S) {
        const int rest = (int)(GRACE_S - (now - start));
        out("Game is only %ld s old, waiting another %d s", now - start, rest);
        notify("%s: waiting %d s, the game has just started", who, rest);
        sleep((unsigned)rest);
    }

    uint32_t handle = 0;
    if (kernel_dynlib_handle(pid, COMM, &handle) != 0) handle = 0;
    const intptr_t base = kernel_dynlib_mapbase_addr(pid, handle);
    if ((uint64_t)base != IMG_BASE) {
        out("Load address %llx instead of %llx", (unsigned long long)base, (unsigned long long)IMG_BASE);
        notify("%s: unexpected load address %llx - nothing read", who, (unsigned long long)base);
        return 0;
    }
    return pid;
}

#endif /* COMMON_H */
