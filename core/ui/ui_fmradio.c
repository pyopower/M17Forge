// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// Tools > FM radio (CONFIG_FM_RADIO, docs/spec/airband-and-broadcast.md 4.6), after the FM radio screen of RadioWorks
// (W2WFP, MIT): the broadcast band on its own screen. The station plays while the screen is open and the channel or VFO
// comes back when it closes. Up and Down search the next station, the knob steps 100 kHz, digits type a frequency
// (981 is 98.1 MHz), OK opens the memories, a long OK saves the station with the name its RDS gives.
#include "config.h"
#if CONFIG_FM_RADIO
#include <string.h>
#include "ui_nav.h"
#include "ui_svc.h"
#include "ui_screens.h"
#include "fmt.h"
#include "font.h"
#include "gfx.h"
#include "i18n.h"
#include "codeplug/codeplug_kv.h"
#include "radio/radio.h"
#include "radio/radio_fmr.h"
#include "storage/storage.h"

#define FMR_DEFAULT_KHZ	100000u		// before anything was saved
#define FMR_TYPE_MAX	4		// digits typed: 1079 is 107.9 MHz
#define FMR_BACK_MS	5000u		// after a transmission: the channel quiet this long, then the station again
#define FMR_ASKED_MS	400u		// a request on its way: the view still shows the frequency before it

// Memories in the codeplug's settings area (docs/spec/codeplug-settings.md): a slot's key holds the frequency in 10 kHz
// units (u16) and the station's name; the last key the station played last
#define MEMS		20u
#define MEM_KEY(i)	((uint16_t)(CODEPLUG_KEY_FM_RADIO + (i)))
#define LAST_SLOT	0x1Fu
#define MEM_REC		(2u + RDS_NAME_MAX - 1u)

static uint32_t khz;			// the station asked for
static uint32_t asked_ms, quiet_ms, now;
static bool txed;			// PTT ended the station: it comes back
static char typed[FMR_TYPE_MAX + 1];
static uint16_t mem[MEMS];		// the memories' frequencies in 10 kHz units, 0 free

static uint8_t job_rec[MEM_REC], job_len;	// 0: remove the key
static uint16_t job_key;

static void store_job(void *ctx)
{
	(void)ctx;
	(void)(job_len ? codeplug_kv_set(job_key, job_rec, job_len) : codeplug_kv_remove(job_key));
}

static bool store(uint8_t slot, uint32_t k, const char *name)
{
	if (codeplug_foreign() || storage_job_busy())
		return false;
	uint32_t u = k / 10u;
	size_t n = strlen(name);

	while (n && name[n - 1u] == ' ')
		n--;
	job_key = MEM_KEY(slot);
	job_rec[0] = (uint8_t)u;
	job_rec[1] = (uint8_t)(u >> 8);
	memcpy(job_rec + 2, name, n);
	job_len = k ? (uint8_t)(2u + n) : 0u;
	return storage_job_post(store_job, NULL);
}

static uint32_t recall(uint8_t slot, char name[RDS_NAME_MAX])
{
	uint8_t b[MEM_REC];
	int n = codeplug_kv_get(MEM_KEY(slot), b, sizeof b);

	if (n < 2 || n > (int)sizeof b)
		return 0;
	if (name != NULL) {
		memcpy(name, b + 2, (size_t)n - 2u);
		name[n - 2] = 0;
	}
	return ((uint32_t)b[0] | (uint32_t)b[1] << 8) * 10u;
}

static bool in_band(uint32_t k) { return k >= 65000u && k <= FMR_HI_KHZ; }

static void go(uint32_t k)
{
	khz = k;
	asked_ms = now;
	radio_req_fmr(k * 1000u);
}

static void sb_mhz(sbuf_t *b, uint32_t k)
{
	sb_u32(b, k / 1000u, 1);
	sb_chr(b, '.');
	sb_u32(b, k % 1000u / 100u, 1);
	if (k % 100u / 10u)
		sb_u32(b, k % 100u / 10u, 1);
}

// The typed digits as a frequency: whole MHz ("98", "100") or tenths ("981", "1015"). 0: neither
static uint32_t typed_khz(void)
{
	uint32_t v = 0;

	for (const char *p = typed; *p; p++)
		v = v * 10u + (uint32_t)(*p - '0');
	return in_band(v * 1000u) ? v * 1000u : in_band(v * 100u) ? v * 100u : 0;
}

// The memory the station is in, 1 to MEMS; 0 none
static uint8_t mem_of(uint32_t k)
{
	for (uint8_t i = 0; i < MEMS; i++)
		if (mem[i] && mem[i] * 10u == k)
			return (uint8_t)(i + 1u);
	return 0;
}

static void mem_save(void)
{
	radio_fmr_view_t f;
	uint8_t i = mem_of(khz);

	// Saved again: the name heard since
	if (i)
		i--;
	else
		while (i < MEMS && mem[i])
			i++;
	if (i == MEMS) {
		ui_toast(TR(FMR_TOAST_FULL, "Memories full"));
		return;
	}
	ui_svc_fmr_view(&f);
	if (!store(i, khz, f.name)) {
		ui_toast(TR(FMR_TOAST_NOT_SAVED, "Not saved"));
		return;
	}
	mem[i] = (uint16_t)(khz / 10u);
	ui_toast(TR(FMR_TOAST_SAVED, "Station saved"));
}

static void fmr_enter(void)
{
	typed[0] = 0;
	txed = false;
	for (uint8_t i = 0; i < MEMS; i++)
		mem[i] = (uint16_t)(recall(i, NULL) / 10u);
	khz = recall(LAST_SLOT, NULL);
	go(in_band(khz) ? khz : FMR_DEFAULT_KHZ);
}

static void fmr_leave(void)
{
	radio_req_fmr(0);			// the channel or VFO back
	if (khz != recall(LAST_SLOT, NULL))
		(void)store(LAST_SLOT, khz, "");
}

bool ui_fmr_tick(const radio_view_t *v, uint32_t now_ms)
{
	static uint32_t drawn;

	now = now_ms;
	if (v->state == RS_TX) {
		txed = true;
		quiet_ms = now_ms;
	} else if (txed) {
		if (v->state != RS_IDLE)
			quiet_ms = now_ms;	// the answer on the channel is heard first
		else if (now_ms - quiet_ms >= FMR_BACK_MS) {
			txed = false;
			go(khz);
		}
	}
	if (v->fmr && now_ms - asked_ms >= FMR_ASKED_MS)
		khz = v->ch.rx_hz / 1000u;	// a search moves on by itself
	if (now_ms - drawn < 500u)
		return false;
	drawn = now_ms;
	return true;
}

// The programme types of EN 50067 (the Americas' are others: shown only with the 100 kHz step, Europe's)
static tr_id_t pty_name(uint8_t pty)
{
	static const tr_id_t names[] = {
		TRN(FMR_PTY_NEWS, "News"), TRN(FMR_PTY_AFFAIRS, "Current affairs"), TRN(FMR_PTY_INFO, "Information"),
		TRN(FMR_PTY_SPORT, "Sport"), TRN(FMR_PTY_EDUCATION, "Education"), TRN(FMR_PTY_DRAMA, "Drama"),
		TRN(FMR_PTY_CULTURE, "Culture"), TRN(FMR_PTY_SCIENCE, "Science"), TRN(FMR_PTY_VARIED, "Varied"),
		TRN(FMR_PTY_POP, "Pop music"), TRN(FMR_PTY_ROCK, "Rock music"), TRN(FMR_PTY_EASY, "Easy listening"),
		TRN(FMR_PTY_LIGHT, "Light classical"), TRN(FMR_PTY_CLASSICAL, "Classical music"),
		TRN(FMR_PTY_OTHER, "Other music"), TRN(FMR_PTY_WEATHER, "Weather"), TRN(FMR_PTY_FINANCE, "Finance"),
		TRN(FMR_PTY_CHILDREN, "Children"), TRN(FMR_PTY_SOCIAL, "Social affairs"),
		TRN(FMR_PTY_RELIGION, "Religion"), TRN(FMR_PTY_PHONE_IN, "Phone-in"), TRN(FMR_PTY_TRAVEL, "Travel"),
		TRN(FMR_PTY_LEISURE, "Leisure"), TRN(FMR_PTY_JAZZ, "Jazz music"), TRN(FMR_PTY_COUNTRY, "Country music"),
		TRN(FMR_PTY_NATIONAL, "National music"), TRN(FMR_PTY_OLDIES, "Oldies music"),
		TRN(FMR_PTY_FOLK, "Folk music"), TRN(FMR_PTY_DOCUMENTARY, "Documentary"),
	};

	if (pty < 1 || pty > sizeof names / sizeof names[0] || ui_svc_setting_get(UI_SET_BCAST_STEP) != 100)
		return TR_NONE;
	return names[pty - 1u];
}

static void center(const font_t *f, int y, const char *t, color_t c)
{
	int w = gfx_text_width(f, t);

	gfx_text(f, w < gfx_width() ? (gfx_width() - w) / 2 : 0, y, t, c);
}

// The radio text over the lines left, broken at spaces
static void draw_text(const char *t, int y, int end)
{
	const font_t *f = ui_layout.small;

	while (*t && y + f->h <= end) {
		char line[RDS_TEXT_MAX];
		size_t n = 0, fit = 0;

		while (*t == ' ')
			t++;
		while (t[n]) {
			line[n] = t[n];
			line[n + 1] = 0;
			n++;
			if (gfx_text_width(f, line) > gfx_width())
				break;
			if (!t[n] || t[n] == ' ' || !fit || !memchr(t, ' ', fit))
				fit = n;
		}
		if (!fit)
			break;
		line[fit] = 0;
		gfx_text(f, 0, y, line, ui_col.fg);
		t += fit;
		y += f->h;
	}
}

static void fmr_draw(void)
{
	const radio_view_t *v = ui_view();
	const ui_layout_t *L = &ui_layout;
	const font_t *sm = L->small;
	int w = gfx_width(), end = L->hint_y;
	radio_fmr_view_t f;
	char buf[40];
	sbuf_t b;

	ui_svc_fmr_view(&f);
	gfx_clear(ui_col.bg);
	int y = ui_draw_top(v, &ui_st, TR(TITLE_FM_RADIO, "FM radio"), "") + 2;

	sb_init(&b, buf, sizeof buf);
	if (typed[0]) {
		sb_str(&b, typed);
		sb_chr(&b, '_');
	} else {
		sb_mhz(&b, khz);
	}
	const font_t *big = gfx_text_width(L->large, buf) + gfx_text_width(sm, " MHz") > w ? L->medium : L->large;
	int tw = gfx_text_width(big, buf), x = (w - tw - gfx_text_width(sm, " MHz")) / 2;
	gfx_text(big, x, y, buf, typed[0] ? ui_col.rx : ui_col.fg);
	gfx_text(sm, x + tw, y + big->ascent - sm->ascent, " MHz", ui_col.dim);
	y += big->h + 1;

	const char *why = txed || !v->fmr ? TR(FMR_BODY_PAUSED, "Paused") :
		v->bcast_fault ? TR(FMR_BODY_FAULT, "No FM receiver") : f.seeking ? TR(FMR_BODY_SEEKING, "Searching...") : NULL;
	if (y + L->medium->h <= end)
		center(L->medium, y, why ? why : f.name, why ? ui_col.warn : ui_col.rx);
	y += L->medium->h + 2;

	if (!why && y + sm->h <= end) {
		const char *st = f.stereo ? TR(FMR_BODY_STEREO, "Stereo") : TR(FMR_BODY_MONO, "Mono");
		int sw = gfx_text_width(sm, st);

		ui_draw_meter(0, y + sm->h / 4, w - sw - sm->w, sm->h / 2, v->rssi_dbm, true);
		gfx_text(sm, w - sw, y, st, f.stereo ? ui_col.fg : ui_col.dim);
		y += sm->h + 1;
	}
	uint8_t m = mem_of(khz);
	tr_id_t pty = why ? TR_NONE : pty_name(f.pty);
	if ((m || pty != TR_NONE) && y + sm->h <= end) {
		sb_init(&b, buf, sizeof buf);
		if (m) {
			sb_str(&b, "M");
			sb_u32(&b, m, 1);
			sb_str(&b, "  ");
		}
		if (pty != TR_NONE)
			sb_str(&b, tr(pty));
		gfx_text(sm, 0, y, buf, ui_col.dim);
		y += sm->h + 1;
	}
	if (!why)
		draw_text(f.text, y, end);
	ui_draw_bottom(&ui_st, typed[0] ? TR(FMR_HINT_TYPING, "OK tune  Back clear") : TR(FMR_HINT, "Up Dn search  OK mem"));
	ui_draw_banner(&ui_st);
}

static bool fmr_key(const input_event_t *ev)
{
	const radio_view_t *v = ui_view();
	int dir = 0;

	if (ev->action == ACT_ENC_STEP && ev->value != 0) {
		typed[0] = 0;
		go(radio_fmr_next(khz, ev->value > 0 ? 1 : -1));
		return true;
	}
	if (ev->gesture == GESTURE_PRESS)
		dir = ev->action == ACT_NAV_UP || ev->action == ACT_NAV_RIGHT ? 1 :
		      ev->action == ACT_NAV_DOWN || ev->action == ACT_NAV_LEFT ? -1 : 0;
	if (dir != 0) {
		typed[0] = 0;
		if (v->fmr)
			radio_req_fmr_seek((int8_t)dir);
		else
			go(khz);		// paused: the station again
		return true;
	}
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9 && ev->gesture == GESTURE_PRESS) {
		size_t n = strlen(typed);

		if (n < FMR_TYPE_MAX) {
			typed[n] = (char)('0' + (ev->action - ACT_DIGIT_0));
			typed[n + 1] = 0;
		}
		return true;
	}
	if (ev->action == ACT_SELECT && ev->gesture == GESTURE_LONG && !typed[0]) {
		mem_save();
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return false;
	if (ev->action == ACT_SELECT) {
		if (typed[0]) {
			uint32_t k = typed_khz();

			typed[0] = 0;
			if (k)
				go(k);
			else
				ui_toast(TR(FMR_TOAST_NOT_BCAST, "Not an FM broadcast frequency"));
		} else {
			ui_push(SCR_FMR_MEMS, 0);
		}
		return true;
	}
	if (ev->action == ACT_BACK && typed[0]) {
		typed[0] = 0;
		return true;
	}
	return false;
}

const ui_scr_def_t ui_fmr_screen = {
	.name = "fmradio", .flags = SF_FIELD, .key = fmr_key, .draw = fmr_draw, .enter = fmr_enter, .leave = fmr_leave,
};

// --- The memories: row 0 saves the station; OK plays one, a long OK removes it ---

// The slot on list row `row` (1 on), MEMS none
static uint8_t slot_at(uint16_t row)
{
	for (uint8_t i = 0; i < MEMS; i++)
		if (mem[i] && --row == 0)
			return i;
	return MEMS;
}

static uint16_t mems_count(void)
{
	uint16_t n = 1;

	for (uint8_t i = 0; i < MEMS; i++)
		n = (uint16_t)(n + (mem[i] != 0));
	return n;
}

static void mems_item(uint16_t row, ui_item_t *it)
{
	char name[RDS_NAME_MAX] = "";
	sbuf_t b;

	sb_init(&b, it->value, sizeof it->value);
	if (row == 0) {
		str_copy(it->label, sizeof it->label, TR(FMR_ROW_SAVE, "Save this station"));
		sb_mhz(&b, khz);
		return;
	}
	uint8_t i = slot_at(row);
	if (i == MEMS)
		return;
	(void)recall(i, name);
	sb_mhz(&b, mem[i] * 10u);
	str_copy(it->label, sizeof it->label, name[0] ? name : "FM");
	item_num_set(it, (uint16_t)(i + 1u));
}

static void mems_select(uint16_t row, bool hold)
{
	if (row == 0) {
		mem_save();
		return;
	}
	uint8_t i = slot_at(row);
	if (i == MEMS)
		return;
	if (!hold) {
		go(mem[i] * 10u);
		ui_pop();
		return;
	}
	if (store(i, 0, "")) {
		mem[i] = 0;
		ui_toast(TR(FMR_TOAST_REMOVED, "Memory removed"));
	} else {
		ui_toast(TR(FMR_TOAST_NOT_SAVED, "Not saved"));
	}
}

const ui_scr_def_t ui_fmr_mems_screen = {
	.name = "fmradio-mems", .flags = SF_LIST | SF_FIELD, .prefix = TRN(FMR_TITLE_MEMS, "FM memories"),
	.hint = TRN(FMR_HINT_MEMS, "OK play  Hold OK remove"),
	.count = mems_count, .item = mems_item, .select = mems_select,
};
#endif
