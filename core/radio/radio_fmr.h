// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Tools > FM radio (CONFIG_FM_RADIO, docs/spec/airband-and-broadcast.md 4.6): the search for the next station and the
// station's RDS, beside the radio core (radio_sm.c), which owns the receiver and tunes. All but ui_svc_fmr_view:
// the radio task.
#ifndef RADIO_FMR_H
#define RADIO_FMR_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_bcast.h"
#include "radio/rds.h"

#define FMR_LO_KHZ	87500u		// where the steps and the search wrap (a typed 65-87.5 MHz still plays)
#define FMR_HI_KHZ	108000u
#define FMR_STEP_KHZ	100u
// A station for the search: FMR_SEEK_RSSI at least, and over the empty frequencies around it by FMR_SEEK_RISE where the
// receiver itself says a station, by FMR_SEEK_CLEAR where it doesn't. The empty level moves with the place and what is
// near (22 to 37 read), so no fixed level tells a weak station from it
#define FMR_SEEK_RSSI	24u
#define FMR_SEEK_RISE	3u
#define FMR_SEEK_CLEAR	8u

typedef struct {
	bool stereo;
	bool rds;			// RDS comes in, though perhaps no name yet
	bool seeking;
	uint16_t pi;			// 0: not known
	uint8_t pty;			// RDS_PTY_NONE: not known
	uint32_t clock_s, clock_ms;	// a time the station sent, local, and when (hal_millis): two agreed. 0: none
	char name[RDS_NAME_MAX];
	char text[RDS_TEXT_MAX];
} radio_fmr_view_t;

// One step from khz, round the band's ends
static inline uint32_t radio_fmr_next(uint32_t khz, int dir)
{
	uint32_t k = khz / FMR_STEP_KHZ * FMR_STEP_KHZ;

	if (dir > 0)
		k += FMR_STEP_KHZ;
	else if (k == khz)
		k -= FMR_STEP_KHZ;		// between two points: the one below
	return k > FMR_HI_KHZ ? FMR_LO_KHZ : k < FMR_LO_KHZ ? FMR_HI_KHZ : k;
}
// Another station was tuned: its RDS starts empty
void radio_fmr_tuned(void);
void radio_fmr_seek(uint32_t from_khz, int dir);	// dir 0: stop where it is
bool radio_fmr_seeking(void);
// Each status poll: the frequency to tune for the search, 0 none. Reads the RDS when no search runs
uint32_t radio_fmr_poll(const bcast_status_t *st);

// The UI's task: the station now
void ui_svc_fmr_view(radio_fmr_view_t *v);

#endif
