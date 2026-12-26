// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Tools > Pager (CONFIG_POCSAG, docs/spec/pocsag.md 7): the radio as a pager of the amateur paging network. It hears
// the paging frequency while the screen is open and the channel or VFO comes back when it closes. The network's clock,
// the user's pages, then its news; Up and Down turn them, OK opens the messages, # the settings.
#include "config.h"
#if CONFIG_POCSAG
#include <string.h>
#include "board.h"
#include "ui_nav.h"
#include "ui_svc.h"
#include "ui_screens.h"
#include "fmt.h"
#include "font.h"
#include "gfx.h"
#include "i18n.h"
#include "clock/calendar.h"
#include "clock/wallclock.h"
#include "codeplug/codeplug_kv.h"
#include "radio/radio.h"
#include "radio/radio_bands.h"
#include "storage/storage.h"

#define BACK_MS		5000u	// after a transmission: the channel quiet this long, then the pager again

// The settings, one key (docs/spec/codeplug-settings.md): the frequency u32, the RICs u32 each, the flags u8, the time
// zone i8. A frequency of 0 is the network's own
#define REC_LEN		18u
#define F_ALL		0x01u
#define F_NO_NEWS	0x02u
#define ZONE_AUTO	(-128)	// the network's local time
#define ZONE_MIN	(-12)
#define ZONE_MAX	14

static struct {
	uint32_t hz;
	uint32_t ric[PAGER_RICS];
	uint8_t flags;
	int8_t zone;
} set;

static uint8_t job_rec[REC_LEN];
static uint32_t now, quiet_ms;
static uint8_t at;			// the page shown, 0 the newest

static uint32_t set_hz(void) { return set.hz ? set.hz : PAGER_DEFAULT_HZ; }

static void put32(uint8_t *b, uint32_t v)
{
	for (uint8_t i = 0; i < 4; i++)
		b[i] = (uint8_t)(v >> (8u * i));
}

static uint32_t get32(const uint8_t *b)
{
	return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static void load(void)
{
	uint8_t b[REC_LEN];

	memset(&set, 0, sizeof set);
	set.zone = ZONE_AUTO;
	if (codeplug_kv_get(CODEPLUG_KEY_PAGER, b, sizeof b) < (int)REC_LEN)
		return;
	set.hz = get32(b);
	for (uint8_t i = 0; i < PAGER_RICS; i++) {
		uint32_t ric = get32(b + 4u + 4u * i);
		set.ric[i] = ric <= POCSAG_RIC_MAX ? ric : 0;
	}
	set.flags = b[16];
	set.zone = (int8_t)b[17];
	if (set.zone < ZONE_MIN || set.zone > ZONE_MAX)
		set.zone = ZONE_AUTO;
}

static void store_job(void *ctx)
{
	(void)ctx;
	(void)codeplug_kv_set(CODEPLUG_KEY_PAGER, job_rec, sizeof job_rec);
}

static void run(void)
{
	pager_cfg_t c = { .all = (set.flags & F_ALL) != 0, .news = !(set.flags & F_NO_NEWS) };

	memcpy(c.ric, set.ric, sizeof c.ric);
	quiet_ms = now;
	radio_req_pager(set_hz(), &c);
}

// A setting changed: kept, and the pager takes it
static void save(void)
{
	run();
	if (codeplug_foreign()) {
		ui_toast(TR(OOK_WHY_FOREIGN, "Another firmware's codeplug: not saved"));
		return;
	}
	if (!storage_job_busy()) {
		put32(job_rec, set.hz);
		for (uint8_t i = 0; i < PAGER_RICS; i++)
			put32(job_rec + 4u + 4u * i, set.ric[i]);
		job_rec[16] = set.flags;
		job_rec[17] = (uint8_t)set.zone;
		if (storage_job_post(store_job, NULL))
			return;
	}
	ui_toast(TR(OOK_WHY_BUSY, "Busy saving: try again"));
}

#if CONFIG_CLOCK
static void clock_keep(void);
#endif

static void pager_enter(void)
{
	at = 0;
	load();
	run();
}

static void pager_leave(void) { radio_req_pager(0, NULL); }

bool ui_pager_tick(const radio_view_t *v, uint32_t now_ms)
{
	static uint32_t drawn;

	now = now_ms;
	// PTT ended it, or the codeplug was read again: back once the channel, and the answer on it, is over
	if (v->pager || v->state != RS_IDLE)
		quiet_ms = now_ms;
	else if (now_ms - quiet_ms >= BACK_MS)
		run();
	if (now_ms - drawn < 500u)
		return false;
	drawn = now_ms;
#if CONFIG_CLOCK
	clock_keep();
#endif
	return true;
}

// The time to show: when the network said it, and what it said. NULL: none yet. "": the zone the user picked or the network's local one, "UTC": only that was heard
static const char *clock_now(uint32_t *at_s, uint32_t *at_ms)
{
	pager_clock_t utc, local, *c = &local;
	const char *name = "";

	ui_svc_pager_clocks(&utc, &local);
	if (utc.set && (set.zone != ZONE_AUTO || !local.set))
		c = &utc;
	if (!c->set)
		return NULL;
	*at_s = c->s;
	*at_ms = c->ms;
	if (c == &utc && set.zone != ZONE_AUTO)
		*at_s += (uint32_t)((int32_t)set.zone * 3600);
	else if (c == &utc)
		name = " UTC";
	return name;
}

#if CONFIG_CLOCK
// The radio's own clock takes it, unless only UTC was heard
static void clock_keep(void)
{
	static uint32_t kept_s, kept_ms;
	uint32_t s, ms;
	const char *zone = clock_now(&s, &ms);

	if (zone == NULL || *zone || (s == kept_s && ms == kept_ms))
		return;
	kept_s = s;
	kept_ms = ms;
	wallclock_set(s, ms, CLOCK_PAGER);
}
#endif

static void draw_clock(int y)
{
	const font_t *big = ui_layout.medium, *sm = ui_layout.small;
	cal_date_t d;
	uint32_t s, ms;
	const char *zone = clock_now(&s, &ms);
	char buf[24];
	sbuf_t b;

	if (zone == NULL) {
		gfx_text(big, 0, y, "--:--", ui_col.dim);
		return;
	}
	cal_date(s + (now - ms) / 1000u, &d);
	sb_init(&b, buf, sizeof buf);
	sb_u32(&b, d.hour, 2);
	sb_chr(&b, ':');
	sb_u32(&b, d.min, 2);
	int x = gfx_text(big, 0, y, buf, ui_col.fg);
	gfx_text(sm, x, y + big->ascent - sm->ascent, zone, ui_col.dim);
	sb_init(&b, buf, sizeof buf);
	sb_u32(&b, d.year, 4);
	sb_chr(&b, '-');
	sb_u32(&b, d.month, 2);
	sb_chr(&b, '-');
	sb_u32(&b, d.day, 2);
	gfx_text(sm, gfx_width() - gfx_text_width(sm, buf), y + big->ascent - sm->ascent, buf, ui_col.dim);
}

static void draw_none(const radio_view_t *v, int y, int end)
{
	const font_t *sm = ui_layout.small;
	bool any = (set.flags & F_ALL) != 0;
	char buf[40];
	sbuf_t b;

	for (uint8_t i = 0; i < PAGER_RICS; i++)
		any = any || set.ric[i] != 0;
	y = ui_draw_wrapped(sm, any ? TR(PAGER_BODY_WAITING, "Waiting for pages") :
		TR(PAGER_BODY_NO_RIC, "Your RIC goes in the settings: #"), y, end, any ? ui_col.fg : ui_col.warn);
	if (v->pocsag.pages == 0 || y + sm->h > end)
		return;
	sb_init(&b, buf, sizeof buf);		// the network is heard, though nothing was for this pager
	sb_str(&b, TR(PAGER_BODY_HEARD, "Network heard: "));
	sb_u32(&b, v->pocsag.pages, 1);
	gfx_text(sm, 0, y, buf, ui_col.dim);
}

static void draw_page(const pager_item_t *it, const char *label, uint8_t n, int y, int end)
{
	const font_t *sm = ui_layout.small;
	char age[12], buf[40];
	sbuf_t b;

	sb_init(&b, age, sizeof age);
	uint32_t s = (now - it->ms) / 1000u;
	sb_u32(&b, s < 60u ? s : s < 3600u ? s / 60u : s / 3600u, 1);
	sb_chr(&b, s < 60u ? 's' : s < 3600u ? 'm' : 'h');
	int aw = gfx_text_width(sm, age);
	sb_init(&b, buf, sizeof buf);
	sb_u32(&b, at + 1u, 1);
	sb_chr(&b, '/');
	sb_u32(&b, n, 1);
	sb_chr(&b, ' ');
	if (it->rubric == 0) {
		sb_u32(&b, it->ric, 1);
	} else if (label[0]) {
		sb_str(&b, label);
	} else {
		sb_str(&b, TR(PAGER_BODY_NEWS, "News "));
		sb_u32(&b, it->rubric, 1);
	}
	char fit[40];
	gfx_text_fit(sm, buf, gfx_width() - aw - sm->w, fit, sizeof fit);
	gfx_text(sm, 0, y, fit, it->mine ? ui_col.rx : ui_col.dim);
	gfx_text(sm, gfx_width() - aw, y, age, ui_col.dim);
	ui_draw_wrapped(sm, it->text, y + sm->h, end, ui_col.fg);
}

static void pager_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_layout_t *L = &ui_layout;
	const font_t *sm = L->small;
	int end = L->hint_y;
	char label[PAGER_LABEL_MAX + 1], buf[16];
	uint8_t n = ui_svc_pager_count();
	pager_item_t it;
	sbuf_t b;

	gfx_clear(ui_col.bg);
	int y = ui_draw_top(v, &ui_st, TR(PAGER_TITLE, "Pager"), "") + 1;
	draw_clock(y);
	y += L->medium->h;

	sb_init(&b, buf, sizeof buf);
	sb_freq(&b, set_hz());
	int x = gfx_text(sm, 0, y, buf, ui_col.dim) + sm->w;
	if (v->pager)
		ui_draw_meter(x, y + sm->h / 4, gfx_width() - x, sm->h / 2, v->rssi_dbm, false);
	else
		gfx_text(sm, x, y, TR(FMR_BODY_PAUSED, "Paused"), ui_col.warn);
	y += sm->h + 1;

	if (at >= n)
		at = n ? (uint8_t)(n - 1u) : 0;
	if (n && ui_svc_pager_item(at, &it, label))
		draw_page(&it, label, n, y, end);
	else
		draw_none(v, y, end);
	ui_draw_bottom(&ui_st, TR(PAGER_HINT, "OK messages  # settings"));
	ui_draw_banner(&ui_st);
}

static bool pager_key(const input_event_t *ev)
{
	uint8_t n = ui_svc_pager_count();
	int dir = ev->action == ACT_ENC_STEP ? ev->value : ev->gesture != GESTURE_PRESS ? 0 :
		  ev->action == ACT_NAV_DOWN || ev->action == ACT_NAV_RIGHT ? 1 :
		  ev->action == ACT_NAV_UP || ev->action == ACT_NAV_LEFT ? -1 : 0;

	if (dir != 0) {
		if (n)
			at = (uint8_t)(dir > 0 ? (at + 1u) % n : (at + n - 1u) % n);
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return false;
	if (ev->action == ACT_SELECT) {
		ui_push(SCR_MESSAGES, 0);
		return true;
	}
	if (ev->action == ACT_CONTEXT) {
		ui_push(SCR_PAGER_SET, 0);
		return true;
	}
	return false;
}

const ui_scr_def_t ui_pager_screen = {
	.name = "pager", .flags = SF_FIELD, .key = pager_key, .draw = pager_draw, .enter = pager_enter, .leave = pager_leave,
};

// ── The settings ──
enum { S_FREQ, S_RIC, S_RIC2, S_RIC3, S_ALL, S_NEWS, S_ZONE, S_ROWS };
#define TYPING_NONE	0xFFu
static uint8_t typing = TYPING_NONE;	// the row whose digits are being typed
static char digits[10];
static uint8_t ndigits;

static uint16_t set_count(void) { return S_ROWS; }

static void set_item(uint16_t i, ui_item_t *it)
{
	static const tr_id_t names[S_ROWS] = { TRN(OOK_LABEL_FREQ, "Frequency"), TRX(PAGER_ROW_RIC, "RIC"),
		TRX(PAGER_ROW_RIC2, "RIC 2"), TRX(PAGER_ROW_RIC3, "RIC 3"), TRN(PAGER_ROW_ALL, "Show all pages"),
		TRN(PAGER_ROW_NEWS, "News"), TRN(PAGER_ROW_ZONE, "Time zone") };
	sbuf_t b;

	if (i >= S_ROWS)
		return;
	it->num = (char)('1' + i);
	str_copy(it->label, sizeof it->label, tr(names[i]));
	sb_init(&b, it->value, sizeof it->value);
	if (typing == i) {
		for (uint8_t k = 0; k < ndigits; k++) {
			if (i == S_FREQ && k == 3)
				sb_chr(&b, '.');
			sb_chr(&b, digits[k]);
		}
		sb_chr(&b, '_');
		return;
	}
	if (i == S_FREQ) {
		sb_freq(&b, set_hz());
	} else if (i <= S_RIC3) {
		uint32_t ric = set.ric[i - S_RIC];
		if (ric)
			sb_u32(&b, ric, 1);
		else
			sb_str(&b, "-");
	} else if (i == S_ZONE) {
		if (set.zone == ZONE_AUTO) {
			sb_str(&b, TR(PAGER_VALUE_ZONE_NET, "Network's"));
		} else {
			sb_str(&b, set.zone < 0 ? "UTC" : "UTC+");
			sb_i32(&b, set.zone);
		}
	} else {
		bool on = i == S_ALL ? (set.flags & F_ALL) != 0 : !(set.flags & F_NO_NEWS);
		sb_str(&b, on ? TR(VALUE_ON, "On") : TR(VALUE_OFF, "Off"));
	}
}

static void set_select(uint16_t i, bool hold)
{
	switch (i) {
	case S_FREQ:
	case S_RIC:
	case S_RIC2:
	case S_RIC3:
		if (hold) {			// back to the network's frequency, or no RIC
			if (i == S_FREQ)
				set.hz = 0;
			else
				set.ric[i - S_RIC] = 0;
			break;
		}
		typing = (uint8_t)i;
		ndigits = 0;
		ui_dirty();
		return;
	case S_ALL: set.flags ^= F_ALL; break;
	case S_NEWS: set.flags ^= F_NO_NEWS; break;
	case S_ZONE:
		set.zone = set.zone == ZONE_AUTO ? ZONE_MIN : set.zone == ZONE_MAX ? ZONE_AUTO : (int8_t)(set.zone + 1);
		break;
	default: return;
	}
	save();
	ui_dirty();
}

static void typed(void)
{
	uint8_t row = typing;
	uint32_t v = 0;

	typing = TYPING_NONE;
	if (ndigits == 0)
		return;				// as it was
	for (uint8_t k = 0; k < (row == S_FREQ ? 9u : ndigits); k++)	// 4399875 is 439.9875 MHz
		v = v * 10u + (k < ndigits ? (uint32_t)(digits[k] - '0') : 0u);
	if (row == S_FREQ) {
		if (!board_in_band(v, false) || radio_listen_band(v)) {
			ui_toast(TR(PAGER_TOAST_FREQ, "Outside this radio's bands"));
			return;
		}
		set.hz = v == PAGER_DEFAULT_HZ ? 0 : v;
	} else {
		if (v > POCSAG_RIC_MAX) {
			ui_toast(TR(CHAN_TOAST_POCSAG_RIC_MAX, "RICs go up to 2097151"));
			return;
		}
		set.ric[row - S_RIC] = v;
	}
	save();
}

static bool set_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS;

	if (typing == TYPING_NONE)
		return false;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (press && ndigits < (typing == S_FREQ ? 9u : 7u))
			digits[ndigits++] = (char)('0' + (ev->action - ACT_DIGIT_0));
	} else if (ev->action == ACT_SELECT) {
		if (press)
			typed();
	} else if (ev->action == ACT_BACK && press) {
		if (ndigits)
			ndigits--;
		else
			typing = TYPING_NONE;
	} else {
		if (press || ev->gesture == GESTURE_REPEAT || ev->action == ACT_ENC_STEP) {
			typing = TYPING_NONE;	// another key leaves the entry unchanged
			ui_dirty();
		}
		return false;
	}
	ui_dirty();
	return true;
}

static void set_enter(void) { typing = TYPING_NONE; }

const ui_scr_def_t ui_pager_set_screen = {
	.name = "pager-set", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(PAGER_TITLE, "Pager"),
	.hint = TRN(OOK_HINT_EDIT, "OK change  Back"),
	.count = set_count, .item = set_item, .select = set_select, .key = set_key, .enter = set_enter,
};
#endif
