// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>
#include <stdio.h>
#ifndef SESSION_HOST
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#endif
#include "file_issue.h"
#include "version.h"

#define SESSION_DIR "ux0:data"
// Valid legacy markers are historical and do not block startup.
#define PRIOR_PATH SESSION_DIR "/CroPad-020-running"
#define PRIOR_TAG "CroPad/CRPD00365/0.2.2\n"
#define SESSION_PATH SESSION_DIR "/CroPad-024-running"
#define SESSION_PREFIX "CroPad/CRPD00365/"
#define SESSION_TAG SESSION_PREFIX CROPAD_VERSION "\n"
enum {
    TAG_LEN = sizeof(SESSION_TAG) - 1,
    TAG_MODE = SCE_S_IRUSR | SCE_S_IWUSR | SCE_S_IRSYS | SCE_S_IWSYS,
    DATA_MODE = SCE_S_IRWXU | SCE_S_IRWXS
};
#ifndef SESSION_HOST
// ENOENT from SceIofilemgr (0x80010000 | 2).
#define IO_NOT_FOUND ((int)0x80010002u)
#endif

static int file_problem(FileIssue *issue, const char *step, int code) {
    *issue = (FileIssue){step, code};
    return STORAGE_ERROR;
}

static int ensure_data_dir(const char *dir, FileIssue *issue) {
    SceIoStat st = {0};
    int rc = sceIoGetstat(dir, &st);
    if (rc == IO_NOT_FOUND) {
        int made = sceIoMkdir(dir, DATA_MODE);
        rc = sceIoGetstat(dir, &st);
        if (rc < 0 && made < 0)
            rc = made;
    }
    if (rc < 0)
        return file_problem(issue, "DATA", rc);
    return SCE_S_ISDIR(st.st_mode) ? 0 : file_problem(issue, "DATA_TYPE", (int)st.st_mode);
}

static const struct {
    const char *path, *legacy_tag;
} guards[] = {
    {PRIOR_PATH, PRIOR_TAG},
    {SESSION_DIR "/CroPad-023-running", "CroPad/CRPD00365/0.2.3\n"},
    {SESSION_PATH, NULL},
};

static int check_guard(unsigned i, FileIssue *issue) {
    SceIoStat st = {0};
    const char *path = guards[i].path, *tag = guards[i].legacy_tag;
    int rc = sceIoGetstat(path, &st);
    if (rc == IO_NOT_FOUND) return 0;
    if (rc < 0) return file_problem(issue, "GUARD_STAT", rc);
    if (!tag || !SCE_S_ISREG(st.st_mode) || st.st_size != sizeof(PRIOR_TAG)-1)
        return LOCK_HELD;

    int fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0) return file_problem(issue, "OLD_OPEN", fd);
    char bytes[sizeof(PRIOR_TAG)];
    int n = sceIoRead(fd, bytes, sizeof bytes);
    int closed = sceIoClose(fd);
    if (closed < 0) return file_problem(issue, "OLD_CLOSE", closed);
    if (n != sizeof(PRIOR_TAG)-1) return file_problem(issue, "OLD_READ", n);
    return memcmp(bytes, tag, sizeof(PRIOR_TAG)-1) ? LOCK_HELD : 0;
}

static int check_session(FileIssue *issue) {
    for (unsigned i = 0; i < sizeof guards / sizeof guards[0]; i++) {
        int rc = check_guard(i, issue);
        if (rc) return rc;
    }
    return 0;
}

#ifdef LAUNCHER
// Launcher recovery only. Keep the original marker for diagnostics.
// The normal START path still checks the driver ABI and IDLE before opening BT.
static int reset_session(FileIssue *issue) {
    for (unsigned i = 0; i < sizeof guards / sizeof guards[0]; i++) {
        int rc = check_guard(i, issue);
        if (!rc) continue;
        if (rc != LOCK_HELD) return rc;
        const char *path = guards[i].path;
        SceIoStat st = {0};
        rc = sceIoGetstat(path, &st);
        if (rc < 0) return file_problem(issue, "RESET_STAT", rc);
        if (!SCE_S_ISREG(st.st_mode)) return file_problem(issue, "RESET_TYPE", (int)st.st_mode);
        char backup[80];
        unsigned long long stamp = sceKernelGetSystemTimeWide();
        do {
            snprintf(backup, sizeof backup, "%s.%llu.bak", path, stamp++);
            rc = sceIoGetstat(backup, &st);
        } while (rc >= 0);
        if (rc != IO_NOT_FOUND) return file_problem(issue, "RESET_BACKUP", rc);
        rc = sceIoRename(path, backup);
        if (rc < 0) return file_problem(issue, "RESET_RENAME", rc);
    }
    int rc = sceIoSync("ux0:", 0);
    if (rc < 0) return file_problem(issue, "RESET_SYNC", rc);
    *issue = (FileIssue){0};
    return check_session(issue);
}

// A known marker is not evidence that the worker has stopped. Let the
// user edit settings, archive only on START, then require ABI + IDLE in live.
// Unknown/partial files and legacy conflicts still need explicit recovery.
static int launcher_session(FileIssue *issue,bool start) {
    for(unsigned i=0;i<sizeof guards/sizeof guards[0];i++){
        if(!guards[i].legacy_tag)continue;
        int rc=check_guard(i,issue);
        if(rc)return rc;
    }
    SceIoStat st={0};
    int rc=sceIoGetstat(SESSION_PATH,&st);
    if(rc==IO_NOT_FOUND)return 0;
    if(rc<0)return file_problem(issue,"GUARD_STAT",rc);
    enum { PREFIX=sizeof(SESSION_PREFIX)-1, LENGTH=PREFIX+6 };
    if(!SCE_S_ISREG(st.st_mode) || st.st_size!=LENGTH)return LOCK_HELD;
    int fd=sceIoOpen(SESSION_PATH,SCE_O_RDONLY,0);
    if(fd<0)return file_problem(issue,"GUARD_OPEN",fd);
    char tag[LENGTH+1];
    int n=sceIoRead(fd,tag,sizeof tag);
    int closed=sceIoClose(fd);
    if(closed<0)return file_problem(issue,"GUARD_CLOSE",closed);
    if(n<0)return file_problem(issue,"GUARD_READ",n);
    if(n!=LENGTH || memcmp(tag,SESSION_PREFIX,PREFIX))return LOCK_HELD;
    const char *v=tag+PREFIX;
    for(int i=0;i<5;i+=2)if(v[i]<'0' || v[i]>'9')return LOCK_HELD;
    if(v[1]!='.' || v[3]!='.' || v[5]!='\n')return LOCK_HELD;
    return start ? reset_session(issue) : 0;
}
#endif

static int verify_session(FileIssue *issue) {
    SceIoStat st = {0};
    int rc = sceIoGetstat(SESSION_PATH, &st);
    if (rc < 0)
        return file_problem(issue, "GUARD_STAT", rc);
    if (!SCE_S_ISREG(st.st_mode) || st.st_size != TAG_LEN)
        return file_problem(issue, "GUARD_TYPE_SIZE", (int)st.st_size);

    char buf[TAG_LEN];
    SceUID fd = sceIoOpen(SESSION_PATH, SCE_O_RDONLY, 0);
    if (fd < 0)
        return file_problem(issue, "GUARD_OPEN", fd);
    int got = sceIoRead(fd, buf, sizeof buf);
    int closed = sceIoClose(fd);
    if (got != TAG_LEN)
        return file_problem(issue, "GUARD_READ", got);
    if (closed < 0)
        return file_problem(issue, "GUARD_CLOSE", closed);
    return memcmp(buf, SESSION_TAG, TAG_LEN) ? file_problem(issue, "GUARD_VERIFY", -1) : 0;
}

static int remove_session(FileIssue *issue) {
    int rc = sceIoRemove(SESSION_PATH);
    if (rc < 0)
        return file_problem(issue, "GUARD_REMOVE", rc);
    rc = sceIoSync("ux0:", 0);
    return rc < 0 ? file_problem(issue, "GUARD_REMOVE_SYNC", rc) : 0;
}

// Existing or foreign markers are never removed by the launcher.
static int end_session(FileIssue *issue) {
    int rc = verify_session(issue);
    return rc < 0 ? rc : remove_session(issue);
}

// A retry from the live settings screen needs the same exclusive guard
// as a fresh launch, even when the previous attempt never enabled Bluetooth.
static int begin_session(FileIssue *issue) {
    int rc = ensure_data_dir(SESSION_DIR, issue);
    if (rc < 0)
        return rc;
    SceUID fd = sceIoOpen(SESSION_PATH, SCE_O_CREAT | SCE_O_WRONLY | SCE_O_EXCL, TAG_MODE);
    if (fd < 0) {
        int present = check_session(issue);
        return present == LOCK_HELD ? present : file_problem(issue, "GUARD_CREATE", fd);
    }
    int written = sceIoWrite(fd, SESSION_TAG, TAG_LEN);
    int sync = written == TAG_LEN ? sceIoSyncByFd(fd, 0) : 0;
    int closed = sceIoClose(fd);
    // Flush metadata too when the mount supports it.
    int mount_sync = sceIoSync("ux0:", 0);
    if (written != TAG_LEN || closed < 0 || (sync < 0 && mount_sync < 0)) {
        // This is the exclusive file we just created, before touching taiHEN.
        int removed = remove_session(issue);
        if (removed < 0)
            return removed;
        if (written != TAG_LEN)
            return file_problem(issue, "GUARD_WRITE", written);
        if (closed < 0)
            return file_problem(issue, "GUARD_CLOSE", closed);
        return file_problem(issue, "GUARD_SYNC", mount_sync);
    }
    return verify_session(issue);
}
