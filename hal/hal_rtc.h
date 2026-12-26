// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// A real-time clock that runs while the radio is off (CONFIG_CLOCK). It keeps local time as seconds since 1970, as the
// radios' own firmware does. One task calls it
#ifndef HAL_RTC_H
#define HAL_RTC_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	bool (*read)(uint32_t *local_s);	// false: no answer, or never set
	bool (*write)(uint32_t local_s);
} hal_rtc_t;

#endif
