// SPDX-License-Identifier: GPL-3.0-or-later
// Host adapters for the launcher, guard and the persistent logger linked into the VPK.
#define _DARWIN_C_SOURCE 1

#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include "pad.h"
#include "version.h"
#include "driver_init.h"

#define LAUNCHER 1
#define SESSION_HOST 1
#define IO_NOT_FOUND (-ENOENT)
#define SCE_O_CREAT O_CREAT
#define SCE_O_WRONLY O_WRONLY
#define SCE_O_EXCL O_EXCL
#define SCE_O_RDONLY O_RDONLY
#define SCE_O_APPEND O_APPEND
#define SCE_S_IRSYS 0004
#define SCE_S_IWSYS 0002
#define SCE_S_IRWXS 0007
#define SCE_S_IRWXU 0700
#define SCE_S_IRUSR 0400
#define SCE_S_IWUSR 0200
#define SCE_S_ISREG S_ISREG
#define SCE_S_ISDIR S_ISDIR
typedef struct stat SceIoStat;
typedef int SceUID;
typedef struct { unsigned int size, version; } SceKernelFwInfo;

static int loads, starts, handoffs, fd_syncs, mount_syncs;
static int fail_log_ux, fail_log_uma, bad_stat, bad_guard_write, bad_file_sync, bad_mount_sync;
static int fail_before_load, zero_log_write, short_log_write, missing_module, missing_live;
static int load_code = 19, start_code, module_result, handoff_code;
static unsigned int fw = 0x03650011, seen;
static const char guard[] = "ux0:data/CroPad-024-running";
static const char module[] = "ux0:app/" TITLEID "/cropadbt141.skprx";
static const char live[] = "app0:live.self";
static const char log_ux[] = "ux0:data/CroPad-" CROPAD_VERSION ".log";
static const char log_uma[] = "uma0:data/CroPad-" CROPAD_VERSION ".log";
static int write_fd;
static int log_contains(const char *path, const char *entry) {
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof line, f))
        found |= strstr(line, entry) != NULL;
    fclose(f);
    return found;
}
static int sceIoGetstat(const char *p, SceIoStat *st) {
    if (!strcmp(p, module) || !strcmp(p, live)) {
        if ((!strcmp(p, module) && missing_module) || (!strcmp(p, live) && missing_live))
            return -ENOENT;
        st->st_mode = 0100600;
        st->st_size = 1024;
        return 0;
    }
    if (!strcmp(p, guard) && bad_stat)
        return -EACCES;
    return stat(p, st) == 0 ? 0 : -errno;
}
static int sceIoMkdir(const char *p, int mode) {
    assert(!strcmp(p, "ux0:data") || !strcmp(p, "uma0:data"));
    assert((mode & 7) == 7);
    return mkdir(p, 0700) == 0 ? 0 : -errno;
}
static int sceIoOpen(const char *p, int flags, int mode) {
    if (!strcmp(p,"ux0:data/CroPad-020-running") || !strcmp(p,"ux0:data/CroPad-023-running")) {
        assert(flags==O_RDONLY);
        return open(p,flags);
    }
    int is_log = strcmp(p, guard) != 0;
    assert(!is_log || !strcmp(p, log_ux) || !strcmp(p, log_uma));
    if (flags & O_CREAT) {
        assert((mode & 6) == 6);
        assert(is_log ? (flags & O_APPEND) && !(flags & O_TRUNC) : !!(flags & O_EXCL));
    }
    if (is_log && ((!strcmp(p, log_ux) && fail_log_ux) || (!strcmp(p, log_uma) && fail_log_uma)))
        return -EACCES;
    int fd = open(p, flags, 0600);
    if (!is_log)
        write_fd = fd;
    return fd < 0 ? -errno : fd;
}
static int sceIoRead(int fd, void *buf, size_t sz) { return (int)read(fd, buf, sz); }
static int sceIoWrite(int fd, const void *buf, size_t sz) {
    if (fd == write_fd && bad_guard_write)
        return (int)write(fd, buf, 2);
    if (fd != write_fd && (zero_log_write ||
        (fail_before_load && strstr(buf, "DRIVER_LOAD BEGIN"))))
        return 0;
    if (fd != write_fd && short_log_write && sz > 5)
        sz = 5;
    return (int)write(fd, buf, sz);
}
static int sceIoClose(int fd) {
    if (fd == write_fd)
        write_fd = -1;
    return close(fd);
}
static int sceIoSyncByFd(int fd, int flags) {
    assert(!flags);
    ++fd_syncs;
    return bad_file_sync ? -EIO : fsync(fd);
}
static int sceIoSync(const char *drive, unsigned flags) {
    assert((!strcmp(drive, "ux0:") || !strcmp(drive, "uma0:")) && !flags);
    ++mount_syncs;
    return bad_mount_sync ? -EIO : 0;
}
static int sceIoRemove(const char *p) {
    assert(!strcmp(p, guard));
    return unlink(p);
}
static unsigned long long sceKernelGetSystemTimeWide(void) {
    static unsigned long long timestamp;
    return ++timestamp;
}
static int _vshSblGetSystemSwVersion(SceKernelFwInfo *i) {
    assert(i->size == sizeof *i);
    i->version = fw;
    return 0;
}
static SceUID taiLoadKernelModule(const char *p, int flags, void *opt) {
    assert(!strcmp(p, module) && !flags && !opt);
    assert(!access(guard, F_OK) && log_contains(log_ux, "DRIVER_LOAD BEGIN"));
    loads++;
    return load_code;
}
static int taiStartKernelModule(SceUID uid, int n, void *opt, int flags, void *unused, int *res) {
    assert(uid == load_code && n == sizeof DRIVER_OPT_IN && !memcmp(opt, DRIVER_OPT_IN, n));
    assert(!flags && !unused && log_contains(log_ux, "DRIVER_START BEGIN"));
    starts++;
    *res = module_result;
    return start_code;
}
static int sceAppMgrLoadExec(const char *p, void *args, void *opts) {
    assert(loads && starts && !strcmp(p, live) && !args && !opts);
    assert(log_contains(log_ux, "LOAD_EXEC BEGIN"));
    ++handoffs;
    return handoff_code;
}

#include "startup_log.h"
#include "launch.h"

static StartupLog logger(void) { return (StartupLog){.phase = "TEST", .started = 1}; }

int main(void) {
    char dir[] = "/tmp/cropad-test-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));

    StartupLog log = logger();
    short_log_write = 1;
    assert(!log_before(&log, "MAIN") && !log_after(&log, "MAIN", 0, 7));
    assert(fd_syncs == 2 && !mount_syncs);
    assert(log_contains(log_ux, "MAIN BEGIN") && log_contains(log_ux, "detail=0x00000007"));
    short_log_write = 0;
    bad_file_sync = 1;
    assert(!log_before(&log, "MOUNT_FALLBACK") && mount_syncs == 1);
    bad_file_sync = 0;
    fail_log_ux = 1;
    assert(!log_before(&log, "DEVICE_FALLBACK") && log.mount == 1);
    assert(log_contains(log_uma, "DEVICE_FALLBACK BEGIN"));
    assert(log_contains(log_uma, "LOG_FALLBACK ERROR") && log_contains(log_uma, "ux0: LOG_OPEN"));
    fail_log_ux = 0;
    log = logger();
    bad_file_sync = bad_mount_sync = 1;
    assert(log_before(&log, "NO_SYNC") == STORAGE_ERROR && !strcmp(log.error.step, "LOG_SYNC"));
    bad_file_sync = bad_mount_sync = 0;
    zero_log_write = 1;
    assert(log_before(&log, "NO_WRITE") == STORAGE_ERROR && !strcmp(log.error.step, "LOG_WRITE"));
    zero_log_write = 0;
    puts("OK append, short writes, per-record file sync, mount and device fallback, failed flush");

    FileIssue issue = {0};
    FILE *prior = fopen(PRIOR_PATH,"w"); assert(prior);
    fputs("CroPad/CRPD00365/0.2.1\n",prior); fclose(prior);
    assert(check_session(&issue)==LOCK_HELD);
    prior = fopen(PRIOR_PATH,"w"); assert(prior);
    fputs(PRIOR_TAG,prior); fclose(prior);
    assert(!check_session(&issue));
    assert(!begin_session(&issue) && check_session(&issue)==LOCK_HELD);
    assert(!end_session(&issue) && log_contains(PRIOR_PATH,PRIOR_TAG));
    const char *old23 = "ux0:data/CroPad-023-running";
    prior=fopen(old23,"w"); assert(prior); fputs("CroPad/CRPD00365/0.2.3\n",prior); fclose(prior);
    assert(!check_session(&issue) && !begin_session(&issue));
    assert(check_session(&issue)==LOCK_HELD && !end_session(&issue));
    assert(!unlink(old23));
    assert(!unlink(PRIOR_PATH));
    puts("OK legacy marker discrimination, previous evidence preserved, current restart blocked");
    assert(!mkdir(guard, 0700));
    assert(launch(&log, &issue, &seen) == LOCK_HELD && !loads);
    assert(!rmdir(guard));
    bad_stat = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads);
    assert(!strcmp(issue.step, "GUARD_STAT"));
    bad_stat = 0;
    fw = 0x03740000;
    assert(launch(&log, &issue, &seen) == -105 && !loads);
    fw = 0x03650011;
    missing_module = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads);
    missing_module = 0;
    missing_live = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads);
    missing_live = 0;
    bad_guard_write = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads && access(guard, F_OK));
    bad_guard_write = 0;
    fail_log_ux = fail_log_uma = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads && access(guard, F_OK));
    fail_log_ux = fail_log_uma = 0;
    fail_before_load = 1;
    assert(launch(&log, &issue, &seen) == STORAGE_ERROR && !loads && access(guard, F_OK));
    fail_before_load = 0;
    puts("OK stale directory, unknown guard state, firmware, payloads, guard creation, fail-closed log gate");

    assert(!unlink(log_ux));
    handoff_code = -42;
    assert(launch(&log, &issue, &seen) == -42 && loads == 1 && starts == 1 && handoffs == 1);
    assert(!access(guard, F_OK) && launch(&log, &issue, &seen) == LOCK_HELD);
    assert(!end_session(&issue));
    assert(log_contains(log_ux, "DRIVER_LOAD OK") && log_contains(log_ux, "DRIVER_START OK"));
    assert(log_contains(log_ux, "LOAD_EXEC_RETURN ERROR 0xFFFFFFD6"));

    module_result = 2;
    assert(launch(&log, &issue, &seen) == -118 && loads == 2 && starts == 2 && handoffs == 1);
    assert(!access(guard, F_OK) && !end_session(&issue));
    load_code = -42;
    assert(launch(&log, &issue, &seen) == -42 && loads == 3 && starts == 2 && handoffs == 1);
    assert(!access(guard, F_OK) && !end_session(&issue));

    load_code=19;
    start_code=OLD_LIBRARY;
    module_result=0;
    handoff_code=0;
    assert(!launch(&log,&issue,&seen)&&handoffs==2);
    assert(log_contains(log_ux,"RESIDENT_CHECK OK")&&!end_session(&issue));
    start_code=-42;
    assert(launch(&log,&issue,&seen)==-42&&handoffs==2&&!end_session(&issue));
    start_code=OLD_LIBRARY;
    module_result=2;
    assert(launch(&log,&issue,&seen)==OLD_LIBRARY&&handoffs==2&&!end_session(&issue));
    puts("OK duplicate driver start goes to mandatory ABI check, other failures still blocked");
    FILE *wrong = fopen(guard, "w");
    assert(wrong && fputs("CroPad/CRPD00365/0.2.1\n", wrong) >= 0 && !fclose(wrong));
    assert(launch(&log, &issue, &seen) == LOCK_HELD);
    assert(end_session(&issue) == STORAGE_ERROR && !access(guard, F_OK));

    assert(!unlink(guard) && !unlink(log_ux) && !unlink(log_uma));
    assert(!rmdir("ux0:data") && !rmdir("uma0:data") && !chdir("/") && !rmdir(dir));
    puts("OK module start result, interrupted handoff, retention on error, verified cleanup and legacy marker");
    return 0;
}
