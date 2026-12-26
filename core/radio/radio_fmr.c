// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The FM radio's station search and RDS (radio_fmr.h). The search steps the receiver over the 100 kHz points itself
// rather than with the chip's own seek, whose 50 kHz grid stops beside a station.
#include "config.h"
#if CONFIG_FM_RADIO
#include <string.h>
#include "board.h"
#include "hal_time.h"
#include "radio_fmr.h"

static struct {
	int8_t dir;		// 0: no search
	uint8_t steps;
	bool settled;		// this frequency was read once: the next reading counts
	uint32_t from, at;
	uint32_t best;		// a station: the next step is looked at too, a strong one is heard beside itself
	uint8_t best_rssi;
	uint8_t floor;		// the empty frequencies: the lowest level of late, up 1 a step
	uint8_t last;		// the level one step before if a station was heard there: weaker is still that one
} seek;

// Written by the radio task, copied by the UI's: odd while it changes
static volatile uint32_t seq;
static radio_fmr_view_t pub = { .pty = RDS_PTY_NONE };

static void open_(void) { seq++; __asm__ volatile("" ::: "memory"); }
static void close_(void) { __asm__ volatile("" ::: "memory"); seq++; }

void radio_fmr_tuned(void)
{
	rds_reset();
	open_();
	memset(&pub, 0, sizeof pub);
	pub.pty = RDS_PTY_NONE;
	pub.seeking = seek.dir != 0;
	close_();
}

void radio_fmr_seek(uint32_t from_khz, int dir)
{
	memset(&seek, 0, sizeof seek);
	seek.dir = (int8_t)dir;
	seek.from = seek.at = from_khz;
	pub.seeking = dir != 0;
}

bool radio_fmr_seeking(void) { return seek.dir != 0; }

static uint32_t go(uint32_t khz)
{
	seek.at = khz;
	seek.settled = false;
	return khz;
}

static uint32_t end(uint32_t khz)
{
	seek.dir = 0;
	pub.seeking = false;
	return khz == seek.at ? 0 : khz;
}

static uint32_t seek_poll(const bcast_status_t *st)
{
	uint8_t floor = seek.steps == 0 || st->rssi <= seek.floor ? st->rssi : (uint8_t)(seek.floor + 1u);
	uint8_t rise = (uint8_t)(st->rssi - (st->rssi < seek.floor ? st->rssi : seek.floor));
	bool here = st->rssi >= FMR_SEEK_RSSI && rise >= (st->station ? FMR_SEEK_RISE : FMR_SEEK_CLEAR);
	uint32_t next = radio_fmr_next(seek.at, seek.dir);

	if (seek.steps == 0) {			// the start isn't the next station
		seek.steps = 1;
		seek.floor = floor;
		seek.last = st->rssi;		// on a station its other side is still that one
		return go(next);
	}
	if (st->tuning || st->khz != seek.at)
		return 0;
	if (!seek.settled) {
		seek.settled = true;		// the level and the station flag settle after the tune is done
		return 0;
	}
	seek.floor = floor;
	if (here && st->rssi > (seek.best ? seek.best_rssi : seek.last)) {
		seek.best = seek.at;
		seek.best_rssi = st->rssi;
	} else if (seek.best) {
		return end(seek.best);
	}
	seek.last = here ? st->rssi : 0;
	if (++seek.steps > (FMR_HI_KHZ - FMR_LO_KHZ) / FMR_STEP_KHZ)	// once round
		return end(seek.best ? seek.best : seek.from);
	return go(next);
}

#if CONFIG_CLOCK
// The station's time, once two in a row are as far apart as they came: a bad group isn't believed
static void clock_heard(void)
{
	static uint32_t was_s, was_ms;
	uint32_t s = rds_clock(), ms = hal_millis();

	if (s == 0)
		return;
	uint32_t ds = s - was_s, dms = ms - was_ms;
	if (ds >= 30u && ds <= 600u && dms + 3000u >= ds * 1000u && dms <= ds * 1000u + 3000u) {
		open_();
		pub.clock_s = s;
		pub.clock_ms = ms;
		close_();
	}
	was_s = s;
	was_ms = ms;
}
#endif

uint32_t radio_fmr_poll(const bcast_status_t *st)
{
	rds_group_t g;

	pub.stereo = st->stereo && st->station;
	pub.rds = st->rds;
	if (seek.dir != 0)
		return seek_poll(st);
	bool news = board.bcast->rds != NULL && !st->tuning && board.bcast->rds(g.block, &g.err_a, &g.err_b) && rds_feed(&g);
#if CONFIG_CLOCK
	clock_heard();
#endif
	if (news) {
		open_();
		rds_name(pub.name);
		rds_text(pub.text);
		pub.pty = rds_pty();
		pub.pi = rds_pi();
		close_();
	}
	return 0;
}

void ui_svc_fmr_view(radio_fmr_view_t *v)
{
	uint32_t was;

	do {
		was = seq;
		__asm__ volatile("" ::: "memory");
		*v = pub;
		__asm__ volatile("" ::: "memory");
	} while ((was & 1u) || was != seq);
}
#endif
