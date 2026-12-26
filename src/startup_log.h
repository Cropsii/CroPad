// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdio.h>
#include "session.h"

#define LOG_NAME "CroPad-" CROPAD_VERSION ".log"

typedef struct {
    const char *phase;
    unsigned long long started;
    int mount;
    FileIssue error;
} StartupLog;

static const struct {
    const char *dir, *file, *device;
} log_mounts[] = {
    {"ux0:data", "ux0:data/" LOG_NAME, "ux0:"},
    {"uma0:data", "uma0:data/" LOG_NAME, "uma0:"},
};

static int append_log(StartupLog *log, int mount, const char *line, int length) {
    int rc = ensure_data_dir(log_mounts[mount].dir, &log->error);
    if (rc < 0)
        return rc;
    SceUID fd = sceIoOpen(log_mounts[mount].file, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, TAG_MODE);
    if (fd < 0)
        return file_problem(&log->error, "LOG_OPEN", fd);
    int offset = 0;
    while (offset < length) {
        rc = sceIoWrite(fd, line + offset, length - offset);
        if (rc <= 0 || rc > length - offset)
            break;
        offset += rc;
    }
    int sync = offset == length ? sceIoSyncByFd(fd, 0) : 0;
    int closed = sceIoClose(fd);
    if (offset != length)
        return file_problem(&log->error, "LOG_WRITE", rc);
    if (closed < 0)
        return file_problem(&log->error, "LOG_CLOSE", closed);
    if (sync < 0) {
        rc = sceIoSync(log_mounts[mount].device, 0);
        if (rc < 0)
            return file_problem(&log->error, "LOG_SYNC", rc);
    }
    return 0;
}

static int log_line(StartupLog *log, const char *step, const char *event, int code, unsigned detail) {
    char line[160];
    int n = snprintf(line, sizeof line, "\n%llu %llu %s %s %s 0x%08X detail=0x%08X\n",
                     log->started, (unsigned long long)sceKernelGetSystemTimeWide(),
                     log->phase, step, event, (unsigned)code, detail);
    if (n <= 0 || n >= (int)sizeof line)
        return file_problem(&log->error, "LOG_FORMAT", n);
    if (append_log(log, log->mount, line, n) < 0) {
        if (log->mount)
            return STORAGE_ERROR;
        // Preserve the primary error beside the first record on the fallback device.
        char fallback[sizeof line + 128];
        int length = snprintf(fallback, sizeof fallback,
                              "\n%llu %llu %s LOG_FALLBACK ERROR 0x%08X ux0: %s\n%s",
                              log->started, (unsigned long long)sceKernelGetSystemTimeWide(),
                              log->phase, (unsigned)log->error.code, log->error.step, line);
        if (length <= 0 || length >= (int)sizeof fallback)
            return file_problem(&log->error, "LOG_FORMAT", length);
        if (append_log(log, 1, fallback, length) < 0)
            return STORAGE_ERROR;
        log->mount = 1;
    }
    log->error = (FileIssue){0};
    return 0;
}

static int log_before(StartupLog *log, const char *step) {
    return log_line(log, step, "BEGIN", 0, 0);
}

static int log_after(StartupLog *log, const char *step, int code, unsigned detail) {
    return log_line(log, step, code < 0 ? "ERROR" : "OK", code, detail);
}

static int log_file_result(StartupLog *log, const char *step, int rc, FileIssue issue) {
    if (rc == STORAGE_ERROR && issue.step)
        return log_after(log, issue.step, rc, (unsigned)issue.code);
    return log_after(log, step, rc, 0);
}
