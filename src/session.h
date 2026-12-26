// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>
#ifndef SESSION_HOST
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#endif
#include "file_issue.h"
#include "version.h"

#define SESSION_DIR "ux0:data"
// Preserve the 0.2.2 marker as evidence. Never remove or rewrite it.
#define PRIOR_PATH SESSION_DIR "/CroPad-020-running"
#define PRIOR_TAG "CroPad/CRPD00365/0.2.2\n"
#define SESSION_PATH SESSION_DIR "/CroPad-024-running"
#define SESSION_TAG "CroPad/CRPD00365/" CROPAD_VERSION "\n"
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

#ifdef LAUNCHER
static int check_session(FileIssue *issue) {
    SceIoStat st = {0};
    const char *paths[] = {PRIOR_PATH, SESSION_DIR "/CroPad-023-running"};
    const char *tags[] = {PRIOR_TAG, "CroPad/CRPD00365/0.2.3\n"};
    for (int i=0; i<2; ++i) {
        int prior = sceIoGetstat(paths[i], &st);
        if (prior >= 0) {
            if (!SCE_S_ISREG(st.st_mode) || st.st_size != sizeof(PRIOR_TAG)-1) return LOCK_HELD;
            int previous = sceIoOpen(paths[i], SCE_O_RDONLY, 0);
            if (previous < 0) return file_problem(issue, "OLD_OPEN", previous);
            char bytes[sizeof(PRIOR_TAG)] = {0};
            int n = sceIoRead(previous, bytes, sizeof bytes);
            int closed = sceIoClose(previous);
            if (closed < 0 || n != sizeof(PRIOR_TAG)-1 || memcmp(bytes, tags[i], sizeof(PRIOR_TAG)-1))
                return LOCK_HELD;
        } else if (prior != IO_NOT_FOUND) return file_problem(issue,"OLD_STAT",prior);
    }
    int rc = sceIoGetstat(SESSION_PATH, &st);
    if (rc >= 0)
        return LOCK_HELD;
    return rc == IO_NOT_FOUND ? 0 : file_problem(issue, "GUARD_STAT", rc);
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

#ifdef LAUNCHER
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
#endif
