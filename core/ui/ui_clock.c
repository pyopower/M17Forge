// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Tools > Clock (CONFIG_CLOCK, docs/spec/clock.md): the time of day by hand, and what set it. The tick takes the time a
// broadcast station sends, moves the status strip's clock and lets the OOK remotes' timers look at each minute
#include "config.h"
#if CONFIG_CLOCK
#include <string.h>
#include "ui_nav.h"
#include "fmt.h"
#include "i18n.h"
#include "clock/calendar.h"
#include "clock/wallclock.h"
#include "radio/radio.h"
#if CONFIG_FM_RADIO
#include "radio/radio_fmr.h"
#endif

enum { R_TIME, R_DATE, R_SOURCE, R_COUNT };
#define TYPING_NONE	0xFFu

static uint32_t now;		// the tick's
static char strip[6];		// "21:05", "" not set
static uint8_t typing;
static char digits[7];
static uint8_t ndigits;

const char *ui_clock_text(void) { return strip; }

void ui_sb_hm(sbuf_t *b, uint8_t h, uint8_t m)
{
	sb_u32(b, h, 2);
	sb_chr(b, ':');
	sb_u32(b, m, 2);
}

bool ui_clock_tick(const radio_view_t *v, uint32_t now_ms)
{
	static uint32_t looked, shown;
	static bool ran;
	uint32_t s;

	if (ran && now_ms - looked < 500u)
		return false;
	ran = true;
	looked = now = now_ms;
#if CONFIG_FM_RADIO
	static uint32_t heard_ms;
	radio_fmr_view_t f;
	ui_svc_fmr_view(&f);
	if (f.clock_s != 0 && f.clock_ms != heard_ms) {
		heard_ms = f.clock_ms;
		wallclock_set(f.clock_s, f.clock_ms, CLOCK_RDS);
	}
#endif
	if (!wallclock_now(now_ms, &s))
		return false;
#if CONFIG_OOK
	ui_ook_timers(v, now_ms, s / 60u);
#endif
	if (s / 60u == shown)
		return false;
	shown = s / 60u;
	cal_date_t d;
	sbuf_t b;
	cal_date(s, &d);
	sb_init(&b, strip, sizeof strip);
	ui_sb_hm(&b, d.hour, d.min);
	return true;
}

static uint16_t clock_count(void) { return R_COUNT; }

static void clock_item(uint16_t i, ui_item_t *it)
{
	static const tr_id_t names[R_COUNT] = { TRN(CLOCK_LABEL_TIME, "Time"), TRN(CLOCK_LABEL_DATE, "Date"),
		TRN(CLOCK_LABEL_SOURCE, "Set by") };
	static const tr_id_t sources[] = { TRN(CLOCK_VALUE_NOT_SET, "Not set"), TRN(CLOCK_VALUE_KEPT, "Own battery"),
		TRN(CLOCK_VALUE_HAND, "Hand"), TRX(CLOCK_VALUE_RDS, "RDS"), TRN(PAGER_TITLE, "Pager") };
	uint32_t s;
	cal_date_t d;
	sbuf_t b;

	if (i >= R_COUNT)
		return;
	it->num = (char)('1' + i);
	str_copy(it->label, sizeof it->label, tr(names[i]));
	sb_init(&b, it->value, sizeof it->value);
	if (i == typing) {
		for (uint8_t k = 0; k < ndigits; k++)
			sb_chr(&b, digits[k]);
		sb_str(&b, &(i == R_TIME ? "hhmm" : "yymmdd")[ndigits]);
	} else if (i == R_SOURCE) {
		sb_str(&b, tr(sources[wallclock_source()]));
		it->flags |= UI_ITEM_DIM;
	} else if (!wallclock_now(now, &s)) {
		sb_str(&b, i == R_TIME ? "--:--" : "-");
	} else {
		cal_date(s, &d);
		if (i == R_TIME) {
			ui_sb_hm(&b, d.hour, d.min);
		} else {
			sb_u32(&b, d.year, 4);
			sb_chr(&b, '-');
			sb_u32(&b, d.month, 2);
			sb_chr(&b, '-');
			sb_u32(&b, d.day, 2);
		}
	}
}

static void clock_select(uint16_t i, bool hold)
{
	(void)hold;
	if (i >= R_SOURCE)
		return;
	typing = (uint8_t)i;
	ndigits = 0;
	ui_dirty();
}

static uint8_t pair(uint8_t k) { return (uint8_t)((digits[2u * k] - '0') * 10 + digits[2u * k + 1u] - '0'); }

static void typed(void)
{
	uint8_t row = typing;
	uint32_t s = CLOCK_MIN;
	cal_date_t d;

	typing = TYPING_NONE;
	if (ndigits == 0)
		return;
	(void)wallclock_now(now, &s);		// not set: a time alone does for daily timers
	cal_date(s, &d);
	bool ok = ndigits == (row == R_TIME ? 4u : 6u);
	if (ok && row == R_TIME) {
		d.hour = pair(0);
		d.min = pair(1);
		d.sec = 0;
		ok = d.hour < 24u && d.min < 60u;
	} else if (ok) {
		d.year = (uint16_t)(2000u + pair(0));
		d.month = pair(1);
		d.day = pair(2);
		ok = d.month >= 1u && d.month <= 12u && d.day >= 1u && d.day <= cal_month_days(d.year, d.month);
	}
	if (!ok || !wallclock_set(cal_epoch(&d), now, CLOCK_USER))
		ui_toast(TR(CLOCK_TOAST_BAD, "Not a time or date"));
}

// The digits of a value being typed: true, used. *n past max stays; OK ends it (*done), Back takes one back
bool ui_digits_key(const input_event_t *ev, char *buf, uint8_t *n, uint8_t max, bool *done, bool *off)
{
	bool press = ev->gesture == GESTURE_PRESS;

	*done = *off = false;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (press && *n < max)
			buf[(*n)++] = (char)('0' + (ev->action - ACT_DIGIT_0));
	} else if (ev->action == ACT_SELECT) {
		*done = press;
	} else if (ev->action == ACT_BACK && press) {
		if (*n)
			(*n)--;
		else
			*off = true;
	} else {
		*off = press || ev->gesture == GESTURE_REPEAT || ev->action == ACT_ENC_STEP;	// left as it was
		if (*off)
			ui_dirty();
		return false;
	}
	ui_dirty();
	return true;
}

static bool clock_key(const input_event_t *ev)
{
	bool done, off;

	if (typing == TYPING_NONE)
		return false;
	bool used = ui_digits_key(ev, digits, &ndigits, typing == R_TIME ? 4 : 6, &done, &off);
	if (done)
		typed();
	if (off)
		typing = TYPING_NONE;
	return used;
}

static void clock_enter(void) { typing = TYPING_NONE; }

const ui_scr_def_t ui_clock_screen = {
	.name = "clock", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(CLOCK_TITLE, "Clock"),
	.hint = TRN(OOK_HINT_EDIT, "OK change  Back"),
	.count = clock_count, .item = clock_item, .select = clock_select, .key = clock_key, .enter = clock_enter,
};
#endif
