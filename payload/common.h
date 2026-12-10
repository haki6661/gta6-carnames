/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Shared scaffolding of this project's payloads: log, notifications, finding GTA 6,
 * the addresses in the game and **reading** from game memory.
 *
 * There is deliberately no write function here. A payload that includes only this header
 * (and tables.h) cannot change the game, not even by accident. The one write function of the
 * project is in journal.h, next to the journal that records every write.
 *
 * Each program sets its own OUT_LOG before including and opens g_log itself.
 *
 * Same pattern as gemein.h in gta6-blinker.
 */
#ifndef COMMON_H
#define COMMON_H

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>
#include <ps5/kernel.h>

#include "addresses.h"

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

/* When the system booted, or 0. The kernel keeps a process's start as time since boot and
 * adds this on the way out; it moves when the clock is set. Taking it off again gives a
 * number that stays the same for one run of the game whatever the clock does. */
static long boot_time(void)
{
    int mib[2] = {CTL_KERN, KERN_BOOTTIME};
    struct timeval tv; size_t n = sizeof(tv);
    return sysctl(mib, 2, &tv, &n, NULL, 0) == 0 ? (long)tv.tv_sec : 0;
}

/* Finds GTA 6 and returns via start when it was started, in seconds since boot. */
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
        found = ki->ki_pid; *start = (long)ki->ki_start.tv_sec - boot_time(); break;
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

    const long now = (long)time(NULL) - boot_time();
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
