// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// OOK remotes at a time of day (ook_timer.h)
#include "config.h"
#if CONFIG_OOK
#include "ook_timer.h"

#define JUMP_MIN	5u

const uint8_t ook_timer_lens[OOK_LENS] = { 1, 2, 5, 10 };

bool ook_timer_due(ook_timer_t t, uint32_t local_min)
{
	uint8_t wd = (uint8_t)((local_min / 1440u + 4u) % 7u);		// 1970-01-01 was a Thursday; 0 Sunday
	bool weekend = wd == 0 || wd == 6;

	if (ook_timer_min(t) != local_min % 1440u)
		return false;
	switch (ook_timer_days(t)) {
	case OOK_DAYS_ONCE:
	case OOK_DAYS_ALL: return true;
	case OOK_DAYS_WORK: return !weekend;
	case OOK_DAYS_WEEKEND: return weekend;
	default: return false;
	}
}

uint32_t ook_timer_from(uint32_t *last, uint32_t local_min)
{
	uint32_t was = *last, from = local_min;

	if (was == 0) {					// just on: this minute may have been served before
		*last = local_min;
		return local_min + 1u;
	}
	if (local_min <= was && was - local_min <= JUMP_MIN)
		return local_min + 1u;			// had already
	if (local_min > was && local_min - was <= JUMP_MIN)
		from = was + 1u;
	*last = local_min;
	return from;
}
#endif
