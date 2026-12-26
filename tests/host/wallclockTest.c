// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The time of day (core/clock) over a fake real-time clock
#include <stdio.h>
#include "board.h"
#include "clock/calendar.h"
#include "../../core/clock/wallclock.c"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint32_t rtc_s;
static bool rtc_ok;
static int writes;
static bool rd(uint32_t *s) { *s = rtc_s; return rtc_ok; }
static bool wr(uint32_t s) { rtc_s = s; writes++; return rtc_ok = true; }
static const hal_rtc_t rtc = { rd, wr };
const board_t board = { .rtc = &rtc };

int main(void)
{
	const uint32_t t0 = 1798286400u;	// 2026-12-26 12:00:00
	uint32_t s, ms = 0xFFFFF000u;		// the millisecond count wraps on the way
	cal_date_t d;

	rtc_ok = true;
	rtc_s = 1000000000u;			// 2001: a clock nobody set
	CHECK(!wallclock_now(ms, &s) && wallclock_source() == CLOCK_UNSET);
	CHECK(!wallclock_set(5, ms, CLOCK_RDS) && !writes);
	CHECK(wallclock_set(t0, ms, CLOCK_RDS) && writes == 1 && rtc_s == t0);
	CHECK(wallclock_now(ms + 999u, &s) && s == t0);
	CHECK(wallclock_now(ms + 61500u, &s) && s == t0 + 61u && wallclock_source() == CLOCK_RDS);
	ms += 60000u;				// heard again, a second off at most: the RTC is left alone
	CHECK(wallclock_set(t0 + 60u, ms, CLOCK_RDS) && writes == 1);
	CHECK(wallclock_now(ms - 5u, &s) && s == t0 + 60u);	// a time just before it
	CHECK(wallclock_set(t0 + 3660u, ms, CLOCK_PAGER) && writes == 2 && wallclock_source() == CLOCK_PAGER);
	for (int day = 0; day < 100; day++) {	// over two wraps
		ms += 86400000u;
		CHECK(wallclock_now(ms, &s) && s == t0 + 3660u + 86400u * (uint32_t)(day + 1));
	}
	cal_date(t0, &d);
	CHECK(d.year == 2026 && d.month == 12 && d.day == 26 && d.hour == 12 && cal_weekday(t0) == 6 && cal_epoch(&d) == t0);
	rtc_s = t0;				// the next power-on: the board's
	source = CLOCK_UNSET;
	looked = false;
	CHECK(wallclock_now(5, &s) && s == t0 && wallclock_source() == CLOCK_KEPT);
	CHECK(wallclock_now(3005, &s) && s == t0 + 3u);
	source = CLOCK_UNSET;
	looked = rtc_ok = false;
	CHECK(!wallclock_now(5, &s));
	printf("wallclockTest: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
