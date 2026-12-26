// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Seconds since 1970 to a date and back. Pure
#ifndef CALENDAR_H
#define CALENDAR_H

#include <stdint.h>

typedef struct {
	uint16_t year;
	uint8_t month, day, hour, min, sec;
} cal_date_t;

uint8_t cal_month_days(uint32_t year, uint8_t month);
uint32_t cal_epoch(const cal_date_t *d);
void cal_date(uint32_t epoch, cal_date_t *d);
static inline uint8_t cal_weekday(uint32_t epoch) { return (uint8_t)((epoch / 86400u + 4u) % 7u); }	// 0 Sunday

#endif
