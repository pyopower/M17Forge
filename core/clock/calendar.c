// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Seconds since 1970 to a date and back (calendar.h)
#include <stdbool.h>
#include "calendar.h"

static bool leap(uint32_t y) { return y % 4u == 0 && (y % 100u != 0 || y % 400u == 0); }

uint8_t cal_month_days(uint32_t y, uint8_t m)
{
	return m == 2 ? (leap(y) ? 29 : 28) : (uint8_t)(30u + ((m + (m > 7u)) & 1u));
}

uint32_t cal_epoch(const cal_date_t *d)
{
	uint32_t days = d->day - 1u;

	for (uint32_t y = 1970; y < d->year; y++)
		days += leap(y) ? 366u : 365u;
	for (uint8_t m = 1; m < d->month; m++)
		days += cal_month_days(d->year, m);
	return ((days * 24u + d->hour) * 60u + d->min) * 60u + d->sec;
}

void cal_date(uint32_t epoch, cal_date_t *d)
{
	uint32_t days = epoch / 86400u, s = epoch % 86400u, n;

	d->hour = (uint8_t)(s / 3600u);
	d->min = (uint8_t)(s / 60u % 60u);
	d->sec = (uint8_t)(s % 60u);
	d->year = 1970;
	while (days >= (n = leap(d->year) ? 366u : 365u)) {
		days -= n;
		d->year++;
	}
	d->month = 1;
	while (days >= (n = cal_month_days(d->year, d->month))) {
		days -= n;
		d->month++;
	}
	d->day = (uint8_t)(days + 1u);
}
