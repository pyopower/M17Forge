// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// OOK remotes sent at a time of day (docs/spec/ook.md 5): two timers a memory, all in one stored record. Pure
#ifndef OOK_TIMER_H
#define OOK_TIMER_H

#include <stdbool.h>
#include <stdint.h>
#include "ook/ook.h"

#define OOK_TIMERS	2u			// a memory's: on and off again
typedef uint16_t ook_timer_t;			// bits 0-10 the minute of the day, 11-13 the days, 14-15 the send's length

typedef enum { OOK_DAYS_OFF, OOK_DAYS_ONCE, OOK_DAYS_ALL, OOK_DAYS_WORK, OOK_DAYS_WEEKEND, OOK_DAYS_COUNT } ook_days_t;
#define OOK_LENS	4u
extern const uint8_t ook_timer_lens[OOK_LENS];	// seconds

#define OOK_TIMER_REC	(OOK_MEMS * OOK_TIMERS * 2u)	// memory by memory, little-endian

static inline uint16_t ook_timer_min(ook_timer_t t) { return t & 0x7FFu; }
static inline uint8_t ook_timer_days(ook_timer_t t) { return t >> 11 & 7u; }
static inline uint8_t ook_timer_len(ook_timer_t t) { return t >> 14; }
static inline ook_timer_t ook_timer(uint16_t min, uint8_t days, uint8_t len)
{
	return (ook_timer_t)(min | days << 11 | len << 14);
}
bool ook_timer_due(ook_timer_t t, uint32_t local_min);	// minutes since 1970, local
// The minutes to look at since the last look: local_min once each, none over again after a small step back, and only
// itself after a jump (the clock was set, or this wasn't called for long). Returns the first, *last taken along
uint32_t ook_timer_from(uint32_t *last, uint32_t local_min);

#endif
