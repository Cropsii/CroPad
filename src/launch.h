// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"
// taiHEN loads in kernel context. app0: is used for the app's own SELF.
#define CRO_MODULE "ux0:app/" TITLEID "/cropadbt141.skprx"
#define OLD_LIBRARY ((int)0x8002D013u)
#ifdef CROPAD_PAF
#define LIVE_SELF "app0:live-paf.self"
#else
#define LIVE_SELF "app0:live.self"
#endif

// Require a fresh, uninterrupted press. Holding X through startup or another
// shortcut must never trigger recovery.
static bool reset_requested(Hold *key, bool cross_only, bool pressed, u32 t, u32 *progress) {
    if (!cross_only || (!key->down && !pressed)) {
        *key = (Hold){0};
        return false;
    }
    bool done = held_for(key, true, t, 2000000u);
    *progress = key->done ? 0 : (t-key->since)/20000u;
    return done;
}

static int check_payload(const char *path) {
    SceIoStat st = {0};
    int rc = sceIoGetstat(path, &st);
    if (rc < 0)
        return rc;
    return SCE_S_ISREG(st.st_mode) && st.st_size > 0 ? 0 : -1;
}

static int launch_log_error(StartupLog *log, FileIssue *issue) {
    *issue = log->error;
    return STORAGE_ERROR;
}

static int launch(StartupLog *log, FileIssue *issue, u32 *fw) {
    if (log_before(log, "GUARD_CHECK") < 0)
        return launch_log_error(log, issue);
    int rc = check_session(issue);
    if (log_file_result(log, "GUARD_CHECK", rc, *issue) < 0)
        return launch_log_error(log, issue);
    if (rc)
        return rc;

    if (log_before(log, "VSH_FIRMWARE") < 0)
        return launch_log_error(log, issue);
    SceKernelFwInfo actual = {.size = sizeof actual};
    rc = _vshSblGetSystemSwVersion(&actual);
    *fw = actual.version;
    if (log_after(log, "VSH_FIRMWARE", rc, actual.version) < 0)
        return launch_log_error(log, issue);
    if (rc < 0 || actual.version >> 16 != 0x365)
        return -105;

    rc = check_payload(CRO_MODULE);
    if (log_after(log, "DRIVER_STAT", rc, 0) < 0)
        return launch_log_error(log, issue);
    if (rc < 0)
        return file_problem(issue, "DRIVER_STAT", rc);
    rc = check_payload(LIVE_SELF);
    if (log_after(log, "LIVE_STAT", rc, 0) < 0)
        return launch_log_error(log, issue);
    if (rc < 0)
        return file_problem(issue, "LIVE_STAT", rc);

    if (log_before(log, "GUARD_CREATE") < 0)
        return launch_log_error(log, issue);
    rc = begin_session(issue);
    if (log_file_result(log, "GUARD_CREATE", rc, *issue) < 0) {
        if (!rc)
            end_session(issue);
        return launch_log_error(log, issue);
    }
    if (rc)
        return rc;

    if (log_before(log, "DRIVER_LOAD") < 0) {
        end_session(issue);
        return launch_log_error(log, issue);
    }
    SceUID uid = taiLoadKernelModule(CRO_MODULE, 0, NULL);
    if (log_after(log, "DRIVER_LOAD", uid, 0) < 0)
        return launch_log_error(log, issue);
    // A loader conflict is not proof of a usable driver. The live SELF has
    // a mandatory import and checks driver identity and idleness before OPEN.
    if (uid == OLD_LIBRARY) goto resident;
    if (uid < 0)
        return uid;

    if (log_before(log, "DRIVER_START") < 0)
        return launch_log_error(log, issue);
    char args[] = DRIVER_OPT_IN;
    int result = -1;
    rc = taiStartKernelModule(uid, sizeof args, args, 0, NULL, &result);
    if (log_after(log, "DRIVER_START", rc, (unsigned)result) < 0)
        return launch_log_error(log, issue);
    if (rc == OLD_LIBRARY && result == 0) goto resident;
    if (rc < 0 || result != 0)
        return rc < 0 ? rc : -118;
    goto handoff;
resident:
    if (log_after(log, "RESIDENT_CHECK", 0, (unsigned)OLD_LIBRARY) < 0)
        return launch_log_error(log, issue);
handoff:

    if (log_before(log, "LOAD_EXEC") < 0)
        return launch_log_error(log, issue);
    rc = sceAppMgrLoadExec(LIVE_SELF, NULL, NULL);
    // On replacement, the next persisted record is LIVE MAIN; the old process may never return.
    if (log_after(log, "LOAD_EXEC_RETURN", rc, 0) < 0)
        return launch_log_error(log, issue);
    return rc;
}
