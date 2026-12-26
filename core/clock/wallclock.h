// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The time of day (CONFIG_CLOCK, docs/spec/clock.md): local time, set by the user, a broadcast station's RDS or the
// paging network, and kept by the board's real-time clock (hal_rtc.h) where it has one. The UI task's alone
#ifndef WALLCLOCK_H
#define WALLCLOCK_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { CLOCK_UNSET, CLOCK_KEPT, CLOCK_USER, CLOCK_RDS, CLOCK_PAGER } clock_src_t;	// KEPT: the board's, since power-on

#define CLOCK_MIN	1767225600u	// 2026-01-01: a clock before it was never set by this firmware or is wrong
#define CLOCK_MAX	4102444800u	// 2100

// It was local_s (seconds since 1970 in local time) at at_ms (hal_millis). False: out of range
bool wallclock_set(uint32_t local_s, uint32_t at_ms, clock_src_t src);
bool wallclock_now(uint32_t now_ms, uint32_t *local_s);		// false: not set
clock_src_t wallclock_source(void);
uint32_t wallclock_seen(void);		// the last wallclock_now's answer, for any task; 0 not set

#endif
