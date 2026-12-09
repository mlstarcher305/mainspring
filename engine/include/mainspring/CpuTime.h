// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// CPU time used by the calling thread, in seconds.
//
// Wall time also counts moments when the OS pauses the thread to run
// something else, which says nothing about how heavy our own work is. The
// CPU guard and the real-time tests measure this instead.

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <time.h>
#endif

namespace mainspring {

inline double threadCpuSeconds() {
#if defined(_WIN32)
    FILETIME created, exited, kernel, user;
    GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user);
    const auto ticks = [](const FILETIME& f) {
        return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
    };
    return static_cast<double>(ticks(kernel) + ticks(user)) * 1e-7;
#else
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
#endif
}

// Keeps the calling thread busy until it has used `seconds` more CPU time.
inline void spinCpuSeconds(double seconds) {
    const double until = threadCpuSeconds() + seconds;
    volatile double sink = 0.0;
    while (threadCpuSeconds() < until) sink = sink + 1.0;
}

}  // namespace mainspring
