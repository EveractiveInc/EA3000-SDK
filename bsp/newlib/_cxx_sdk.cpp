/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

// Minimal C++ runtime stubs for EA3000 SDK examples (no diag/Trace dependency).

#include <cstdlib>

extern "C" void __attribute__((noreturn)) _exit(int code);

void __attribute__((noreturn)) _exit(int code)
{
    (void)code;
    for (;;)
    {
    }
}

void __attribute__((noreturn)) abort(void)
{
    _exit(1);
}

int __aeabi_atexit(void *, void (*)(void *), void *)
{
    return 0;
}

void *__dso_handle = nullptr;
