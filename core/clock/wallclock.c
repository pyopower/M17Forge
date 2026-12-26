// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The time of day (wallclock.h): a second and the hal_millis() it began at, carried forward so the count's wrap at 49
// days doesn't matter
#include "config.h"
#if CONFIG_CLOCK
#include <stddef.h>
#include "board.h"
#include "wallclock.h"

static uint32_t base_s, base_ms;
static clock_src_t source;
static bool looked;			// at the board's clock

static bool sane(uint32_t s) { return s >= CLOCK_MIN && s < CLOCK_MAX; }

static void carry(uint32_t now_ms)
{
	uint32_t s = (now_ms - base_ms) / 1000u;

	if (s < 0x80000000u / 1000u) {		// not a time a little before the base
		base_s += s;
		base_ms += s * 1000u;
	}
}

bool wallclock_now(uint32_t now_ms, uint32_t *local_s)
{
	if (!looked) {
		looked = true;
		if (source == CLOCK_UNSET && board.rtc != NULL && board.rtc->read(&base_s) && sane(base_s)) {
			base_ms = now_ms;
			source = CLOCK_KEPT;
		}
	}
	if (source == CLOCK_UNSET)
		return false;
	carry(now_ms);
	*local_s = base_s;
	return true;
}

bool wallclock_set(uint32_t local_s, uint32_t at_ms, clock_src_t src)
{
	uint32_t was;

	if (!sane(local_s))
		return false;
	bool had = wallclock_now(at_ms, &was);
	int32_t off = had ? (int32_t)(local_s - was) : 0;

	// The board's clock is written when it is off, not at every time heard
	if ((!had || off > 1 || off < -1 || src == CLOCK_USER) && board.rtc != NULL)
		(void)board.rtc->write(local_s);
	base_s = local_s;
	base_ms = at_ms;
	source = src;
	return true;
}

clock_src_t wallclock_source(void) { return source; }
uint32_t wallclock_seen(void) { return source != CLOCK_UNSET ? base_s : 0u; }
#endif
