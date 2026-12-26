// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
enum { LOCK_HELD = -110, STORAGE_ERROR = -111 };

typedef struct {
    const char *step;
    int code;
} FileIssue;

