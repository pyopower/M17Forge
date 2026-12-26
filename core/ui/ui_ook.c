// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Tools > OOK remote (CONFIG_OOK, core/ook, docs/spec/ook.md): stored remote control codes with a short name. OK on a
// memory arms it: PTT then sends its code on the lowest power, 10 seconds a press at most, instead of talking on the
// channel. Leaving the list disarms. A long OK (or the context key) edits a memory; the code is typed bit by bit
#include <string.h>
#include "ui_nav.h"
#include "ui_screens.h"
#include "fmt.h"
#include "i18n.h"
#include "config.h"
#include "board.h"
#include "codeplug/codeplug.h"
#include "codeplug/codeplug_kv.h"
#include "storage/storage.h"
#include "ook/ook.h"
#include "ook/ook_timer.h"
#include "radio/radio.h"

#if CONFIG_OOK

#define OOK_KEY(slot)	(CODEPLUG_KEY_OOK + (slot))

static ook_mem_t mems[OOK_MEMS];
static bool used[OOK_MEMS];
static bool loaded;
static int8_t armed = -1;		// the memory PTT sends, -1 none

static ook_mem_t edit;			// the memory being edited
static uint8_t edit_slot;
static bool edit_new;

// The remote frequencies (ook_freqs) this radio transmits on
static bool freq_ok(uint32_t hz)
{
	bool listed = false;
	for (uint8_t i = 0; i < OOK_FREQS; i++)
		listed = listed || ook_freqs[i] == hz;
	if (!listed)
		return false;
	for (uint8_t b = 0; b < board_band_count(); b++)
		if (board.bands[b].tx && hz >= board.bands[b].lo_hz && hz <= board.bands[b].hi_hz)
			return true;
	return false;
}

// The next allowed one after hz (the first when hz isn't one), hz itself when none is allowed
static uint32_t next_freq(uint32_t hz)
{
	uint8_t at = OOK_FREQS - 1u;
	for (uint8_t i = 0; i < OOK_FREQS; i++)
		if (ook_freqs[i] == hz)
			at = i;
	for (uint8_t k = 1; k <= OOK_FREQS; k++) {
		uint32_t f = ook_freqs[(at + k) % OOK_FREQS];
		if (freq_ok(f))
			return f;
	}
	return hz;
}

static uint32_t first_freq(uint32_t want)
{
	return freq_ok(want) ? want : next_freq(0);
}

static void load(void)
{
	if (loaded)
		return;
	for (uint8_t i = 0; i < OOK_MEMS; i++) {
		uint8_t rec[OOK_REC_MAX];
		int n = codeplug_kv_get(OOK_KEY(i), rec, sizeof rec);
		used[i] = n > 0 && ook_rec_decode(rec, n, &mems[i]);
	}
	loaded = true;
}

// --- Saving: a storage job, the record ready in RAM ---

static uint8_t job_rec[OOK_REC_MAX];
static uint8_t job_len;			// 0: remove the key
static uint16_t job_key;
static volatile bool job_failed;

static void store_job(void *ctx)
{
	(void)ctx;
	bool ok = job_len != 0 ? codeplug_kv_set(job_key, job_rec, job_len) : codeplug_kv_remove(job_key);
	job_failed = !ok;
}

static bool store(uint8_t slot, const ook_mem_t *m)
{
	if (codeplug_foreign()) {
		ui_toast(TR(OOK_WHY_FOREIGN, "Another firmware's codeplug: not saved"));
		return false;
	}
	if (storage_job_busy()) {
		ui_toast(TR(OOK_WHY_BUSY, "Busy saving: try again"));
		return false;
	}
	job_key = OOK_KEY(slot);
	job_len = m != NULL ? ook_rec_encode(m, job_rec) : 0u;
	if (!storage_job_post(store_job, NULL)) {
		ui_toast(TR(OOK_WHY_BUSY, "Busy saving: try again"));
		return false;
	}
	return true;
}

static void arm(int8_t slot)
{
	armed = slot;
	radio_req_ook(slot >= 0 ? &mems[slot] : NULL);
	ui_dirty();
}

#if CONFIG_CLOCK
// --- The timers: one record, read when it is needed ---

static uint8_t trec[OOK_TIMER_REC];
static uint8_t timer_n;			// the one being edited

static void timers_load(void)
{
	if (codeplug_kv_get(CODEPLUG_KEY_OOK_TIMERS, trec, sizeof trec) != (int)sizeof trec)
		memset(trec, 0, sizeof trec);
}

static ook_timer_t timer_get(uint8_t slot, uint8_t n)
{
	const uint8_t *b = &trec[(slot * OOK_TIMERS + n) * 2u];
	return (ook_timer_t)(b[0] | b[1] << 8);
}

static void timers_job(void *ctx)
{
	(void)ctx;
	(void)codeplug_kv_set(CODEPLUG_KEY_OOK_TIMERS, trec, sizeof trec);
}

static bool timer_set(uint8_t slot, uint8_t n, ook_timer_t t)
{
	uint8_t *b = &trec[(slot * OOK_TIMERS + n) * 2u];

	if (codeplug_foreign() || storage_job_busy()) {
		ui_toast(codeplug_foreign() ? TR(OOK_WHY_FOREIGN, "Another firmware's codeplug: not saved") :
			 TR(OOK_WHY_BUSY, "Busy saving: try again"));
		return false;
	}
	timers_load();
	b[0] = (uint8_t)t;
	b[1] = (uint8_t)(t >> 8);
	return storage_job_post(timers_job, NULL);
}

// The remotes due, sent one after another as the radio comes to rest; one that can't for TIMER_LATE_MS is let go
#define TIMER_LATE_MS	600000u

void ui_ook_timers(const radio_view_t *v, uint32_t now_ms, uint32_t local_min)
{
	static uint32_t last, since[OOK_MEMS];
	static uint8_t secs[OOK_MEMS], id, asked;	// secs: how long, 0 not due
	static bool waits;

	if (local_min != last && !storage_job_busy()) {		// busy: trec may be on its way out, and the next look sees it
		uint32_t m = ook_timer_from(&last, local_min);
		if (m <= local_min)
			timers_load();
		for (; m <= local_min; m++) {
			for (uint8_t i = 0; i < OOK_MEMS * OOK_TIMERS; i++) {
				uint8_t slot = i / OOK_TIMERS, n = i % OOK_TIMERS;
				ook_timer_t t = timer_get(slot, n);
				if (!ook_timer_due(t, m))
					continue;
				secs[slot] = ook_timer_lens[ook_timer_len(t)];
				since[slot] = now_ms;
				if (ook_timer_days(t) == OOK_DAYS_ONCE)
					(void)timer_set(slot, n, ook_timer(ook_timer_min(t), OOK_DAYS_OFF, ook_timer_len(t)));
			}
		}
	}
	if (waits && v->ook_timed == id) {			// on air
		waits = false;
		secs[asked] = 0;
	}
	for (uint8_t slot = 0; slot < OOK_MEMS; slot++) {
		uint8_t rec[OOK_REC_MAX];
		ook_mem_t m;
		if (secs[slot] == 0)
			continue;
		if (now_ms - since[slot] > TIMER_LATE_MS) {
			secs[slot] = 0;
			waits = waits && asked != slot;
			continue;
		}
		if (v->state == RS_TX)
			return;
		int len = codeplug_kv_get(OOK_KEY(slot), rec, sizeof rec);
		if (len <= 0 || !ook_rec_decode(rec, len, &m)) {
			secs[slot] = 0;				// deleted since
			continue;
		}
		if (!waits || asked != slot) {
			id = (uint8_t)(id == 255u ? 1u : id + 1u);
			asked = slot;
			waits = true;
		}
		radio_req_ook_timed(&m, secs[slot], id);
		return;
	}
}
#endif

// --- The list ---

static void sb_mem(sbuf_t *b, const ook_mem_t *m)	// "433.920 EV1527"
{
	static const char *const protos[OOK_PROTOS] = { "EV1527", "PT2262", "BIN" };
	sb_freq(b, m->hz);
	sb_chr(b, ' ');
	sb_str(b, protos[m->proto < OOK_PROTOS ? m->proto : 0]);
}

static uint16_t list_count(void) { return OOK_MEMS; }

static void list_item(uint16_t i, ui_item_t *it)
{
	load();
	if (i >= OOK_MEMS)
		return;
	it->num = i < 10u ? (char)('0' + (i + 1u) % 10u) : 0;
	sbuf_t b;
	if (!used[i]) {
		str_copy(it->label, sizeof it->label, TR(OOK_ROW_EMPTY, "(empty)"));
		it->flags |= UI_ITEM_DIM;
		return;
	}
	sb_init(&b, it->label, sizeof it->label);
	if ((int8_t)i == armed)
		sb_str(&b, "> ");
	sb_str(&b, mems[i].name[0] != '\0' ? mems[i].name : "-");
	sb_init(&b, it->value, sizeof it->value);
	sb_mem(&b, &mems[i]);
}

static void open_editor(uint8_t slot)
{
	load();
	edit_slot = slot;
	edit_new = !used[slot];
	if (edit_new)
		ook_mem_default(&edit, first_freq(OOK_DEFAULT_HZ));
	else
		edit = mems[slot];
	ui_push(SCR_OOK_EDIT, slot);
}

static void list_select(uint16_t i, bool hold)
{
	load();
	if (i >= OOK_MEMS)
		return;
	if (hold || !used[i]) {
		open_editor((uint8_t)i);
		return;
	}
	if (board.radio->ook_start == NULL) {
		ui_toast(TR(OOK_WHY_NO_BOARD, "This radio can't send OOK"));
		return;
	}
	arm((int8_t)i == armed ? -1 : (int8_t)i);
}

static void list_context(uint16_t i)
{
	if (i < OOK_MEMS)
		open_editor((uint8_t)i);
}

static const char *list_body(void)
{
	static char t[96];
	sbuf_t b;
	sb_init(&b, t, sizeof t);
	const radio_view_t *v = ui_view();
	if (armed < 0) {
		sb_str(&b, TR(OOK_BODY_PICK, "OK arms for PTT"));
		sb_chr(&b, '\n');
		sb_str(&b, TR(OOK_BODY_EDIT, "# edits or deletes"));
		return t;
	}
	switch (v->ook) {
	case RADIO_OOK_SENDING: sb_str(&b, TR(OOK_BODY_SENDING, "Sending...")); break;
	case RADIO_OOK_CUT: sb_str(&b, TR(OOK_BODY_CUT, "10 s reached: release PTT")); break;
	default:
		sb_str(&b, TR(OOK_BODY_ARMED, "PTT sends "));
		sb_str(&b, mems[armed].name);
		sb_str(&b, TR(OOK_BODY_MAX, " (10 s max)"));
		break;
	}
	return t;
}

static void list_enter(void)
{
	loaded = false;		// read again: a memory saved since
	load();
}

static void list_leave(void)
{
	if (armed >= 0)
		arm(-1);	// PTT talks on the channel again
}

const ui_scr_def_t ui_ook_screen = {
	.name = "ook", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(OOK_TITLE, "OOK remote"),
	.hint = TRN(OOK_HINT_LIST, "OK arm  # edit  Back"),
	.count = list_count, .item = list_item, .select = list_select, .context = list_context, .body = list_body,
	.enter = list_enter, .leave = list_leave,
};

// --- The editor ---

#if CONFIG_CLOCK
enum { E_NAME, E_FREQ, E_PROTO, E_TE, E_BITS, E_CODE, E_TIMER, E_TIMER2, E_SAVE, E_DELETE, E_COUNT };
#else
enum { E_NAME, E_FREQ, E_PROTO, E_TE, E_BITS, E_CODE, E_SAVE, E_DELETE, E_COUNT };
#endif
enum { TYPE_NONE, TYPE_TE, TYPE_BITS };
static uint8_t typing;
static char digits[UI_ENTRY_MAX + 1];
static uint8_t ndigits;

static uint8_t edit_row(uint16_t i)	// Bits only for a binary code
{
	if (edit.proto != OOK_BINARY && i >= E_BITS)
		i++;
	return (uint8_t)i;
}

static uint16_t edit_count(void) { return edit.proto == OOK_BINARY ? E_COUNT : E_COUNT - 1u; }

static void sb_code(sbuf_t *b, const ook_mem_t *m)	// hex, or PT2262's trits
{
	if (m->proto == OOK_PT2262) {
		for (uint8_t i = 0; i < OOK_TRITS; i++) {
			uint8_t s = ook_symbol(m, i);
			sb_chr(b, s == OOK_TRIT_F ? 'F' : (char)('0' + s));
		}
	} else {
		sb_hex(b, m->code, (m->nbits + 3) / 4);
	}
}

static void edit_item(uint16_t row, ui_item_t *it)
{
	static const tr_id_t names[E_COUNT] = { TRN(LABEL_NAME, "Name"), TRN(OOK_LABEL_FREQ, "Frequency"),
		TRN(OOK_LABEL_PROTOCOL, "Protocol"), TRN(OOK_LABEL_TE, "Chip (us)"), TRN(OOK_LABEL_BITS, "Bits"),
		TRN(OOK_LABEL_CODE, "Code"),
#if CONFIG_CLOCK
		TRN(OOK_LABEL_TIMER, "Timer 1"), TRN(OOK_LABEL_TIMER2, "Timer 2"),
#endif
		TRN(OOK_ROW_SAVE, "Save"), TRN(OOK_ROW_DELETE, "Delete") };
	static const char *const protos[OOK_PROTOS] = { "EV1527", "PT2262", "Binary" };
	uint8_t i = edit_row(row);
	if (i >= E_COUNT)
		return;
	it->num = row < 9u ? (char)('1' + row) : 0;
	str_copy(it->label, sizeof it->label, tr(names[i]));
	sbuf_t b;
	sb_init(&b, it->value, sizeof it->value);
	bool here = (i == E_TE && typing == TYPE_TE) ||
		    (i == E_BITS && typing == TYPE_BITS);
	if (here) {
		for (uint8_t k = 0; k < ndigits; k++)
			sb_chr(&b, digits[k]);
		sb_chr(&b, '_');
		return;
	}
	switch (i) {
	case E_NAME: sb_str(&b, edit.name); break;
	case E_FREQ:
		sb_freq(&b, edit.hz);
		if (!freq_ok(edit.hz))
			it->flags |= UI_ITEM_DIM;	// an older memory's own: OK picks one of the list
		break;
	case E_PROTO: sb_str(&b, protos[edit.proto < OOK_PROTOS ? edit.proto : 0]); break;
	case E_TE: sb_u32(&b, edit.te_us, 1); break;
	case E_BITS: sb_u32(&b, edit.nbits, 1); break;
	case E_CODE: sb_code(&b, &edit); break;
#if CONFIG_CLOCK
	case E_TIMER:
	case E_TIMER2: {
		ook_timer_t t = timer_get(edit_slot, i - E_TIMER);
		if (edit_new)
			it->flags |= UI_ITEM_DIM;
		if (!edit_new && ook_timer_days(t) != OOK_DAYS_OFF)
			ui_sb_hm(&b, (uint8_t)(ook_timer_min(t) / 60u), (uint8_t)(ook_timer_min(t) % 60u));
		else
			sb_str(&b, TR(VALUE_OFF, "Off"));
		break;
	}
#endif
	case E_DELETE:
		if (edit_new)
			it->flags |= UI_ITEM_DIM;
		break;
	default: break;
	}
}

static void name_kept(void)
{
	edit.name[OOK_NAME_LEN] = '\0';
	ui_dirty();
}

static void typing_start(uint8_t what)
{
	typing = what;
	ndigits = 0;
	digits[0] = '\0';
}

static void edit_select(uint16_t row, bool hold)
{
	(void)hold;
	uint8_t i = edit_row(row);
	switch (i) {
	case E_NAME: ui_menus_name_text(edit.name, OOK_NAME_LEN, name_kept); return;
	case E_FREQ: edit.hz = next_freq(edit.hz); break;
	case E_PROTO:
		edit.proto = (uint8_t)((edit.proto + 1u) % OOK_PROTOS);
		edit.code = 0;
		if (edit.proto == OOK_BINARY)
			edit.nbits = 24;
		ook_mem_valid(&edit);
		break;
	case E_TE: typing_start(TYPE_TE); break;
	case E_BITS: typing_start(TYPE_BITS); break;
	case E_CODE: ui_push(SCR_OOK_CODE, 0); return;
#if CONFIG_CLOCK
	case E_TIMER:
	case E_TIMER2:
		if (edit_new) {
			ui_toast(TR(OOK_WHY_SAVE_FIRST, "Save the remote first"));
			break;
		}
		timer_n = (uint8_t)(i - E_TIMER);
		ui_push(SCR_OOK_TIMER, 0);
		return;
#endif
	case E_SAVE:
		if (!freq_ok(edit.hz)) {
			ui_toast(TR(OOK_WHY_FREQ, "Pick a remote frequency"));
			break;
		}
		if (!ook_mem_valid(&edit)) {
			ui_toast(TR(OOK_WHY_NO_FREQ, "No frequency"));
			break;
		}
		if (store(edit_slot, &edit)) {
			mems[edit_slot] = edit;
			used[edit_slot] = true;
			if (armed == (int8_t)edit_slot)
				arm(armed);	// PTT sends the code as saved
			ui_toast(TR(TOAST_SAVED, "Saved"));
			ui_pop();
		}
		return;
	case E_DELETE:
		if (edit_new)
			break;
		if (store(edit_slot, NULL)) {
			used[edit_slot] = false;	// its timers find no code to send
			if (armed == (int8_t)edit_slot)
				arm(-1);
			ui_toast(TR(OOK_TOAST_DELETED, "Deleted"));
			ui_pop();
		}
		return;
	default: break;
	}
	ui_dirty();
}

static void typing_done(void)
{
	if (ndigits > 0) {
		uint32_t v = 0;
		for (uint8_t k = 0; k < ndigits; k++)
			v = v * 10u + (uint32_t)(digits[k] - '0');
		if (typing == TYPE_TE)
			edit.te_us = (uint16_t)(v > 0xFFFFu ? 0xFFFFu : v);
		else
			edit.nbits = (uint8_t)(v > 255u ? 255u : v);
		ook_mem_valid(&edit);	// into range
	}
	typing = TYPE_NONE;
}

static bool edit_key(const input_event_t *ev)
{
	if (typing == TYPE_NONE)
		return false;
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_LONG;
	bool digit = ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9;
	if (digit || ev->action == ACT_SELECT || ev->action == ACT_BACK) {
		if (digit && press) {
			char d = (char)('0' + (ev->action - ACT_DIGIT_0));
			if (ndigits < (typing == TYPE_TE ? 4u : 2u)) {
				digits[ndigits++] = d;
				digits[ndigits] = '\0';
			}
		} else if (ev->action == ACT_SELECT && press) {
			typing_done();
		} else if (ev->action == ACT_BACK && ev->gesture == GESTURE_PRESS) {
			if (ndigits > 0)
				digits[--ndigits] = '\0';
			else
				typing = TYPE_NONE;
		}
		ui_dirty();
		return true;
	}
	if (press || ev->gesture == GESTURE_REPEAT || ev->action == ACT_ENC_STEP) {
		typing = TYPE_NONE;	// another key leaves the entry unchanged
		ui_dirty();
	}
	return false;
}

static void edit_enter(void)
{
	typing = TYPE_NONE;
#if CONFIG_CLOCK
	if (!storage_job_busy())
		timers_load();
#endif
}

static const char *edit_title(void) { return edit.name; }

const ui_scr_def_t ui_ook_edit_screen = {
	.name = "ook-edit", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(OOK_TITLE, "OOK remote"),
	.hint = TRN(OOK_HINT_EDIT, "OK change  Back"),
	.count = edit_count, .item = edit_item, .select = edit_select, .key = edit_key, .enter = edit_enter,
	.title = edit_title,
};

// --- The code, a symbol at a time: Up / Down move, 0 and 1 (and 2 for PT2262's open F) set and step on ---

static uint8_t cursor;

static const char *code_body(void)
{
	static char t[120];
	sbuf_t b;
	sb_init(&b, t, sizeof t);
	uint8_t n = ook_symbols(&edit);
	uint8_t group = edit.proto == OOK_PT2262 ? 6u : 8u;
	for (uint8_t i = 0; i < n; i++) {
		if (i != 0 && i % group == 0)
			sb_chr(&b, '\n');
		uint8_t s = ook_symbol(&edit, i);
		char c = s == OOK_TRIT_F ? 'F' : (char)('0' + s);
		if (i == cursor) {
			sb_chr(&b, '[');
			sb_chr(&b, c);
			sb_chr(&b, ']');
		} else {
			sb_chr(&b, c);
		}
	}
	sb_chr(&b, '\n');
	sb_u32(&b, (uint32_t)cursor + 1u, 1);
	sb_chr(&b, '/');
	sb_u32(&b, n, 1);
	if (edit.proto != OOK_PT2262) {
		sb_str(&b, "  0x");
		sb_hex(&b, edit.code, (edit.nbits + 3) / 4);
	}
	return t;
}

static uint16_t code_count(void) { return 0; }

static bool code_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT || ev->gesture == GESTURE_LONG;
	uint8_t n = ook_symbols(&edit);
	if (ev->action == ACT_ENC_STEP) {
		int c = (int)cursor + (ev->value > 0 ? 1 : -1);
		cursor = (uint8_t)(c < 0 ? n - 1 : c >= n ? 0 : c);
		ui_dirty();
		return true;
	}
	if (!press)
		return ev->action != ACT_BACK;
	switch (ev->action) {
	case ACT_NAV_DOWN: case ACT_NAV_RIGHT: cursor = (uint8_t)((cursor + 1u) % n); break;
	case ACT_NAV_UP: case ACT_NAV_LEFT: cursor = (uint8_t)(cursor == 0 ? n - 1u : cursor - 1u); break;
	case ACT_DIGIT_0: case ACT_DIGIT_1: case ACT_DIGIT_2: {
		uint8_t v = (uint8_t)(ev->action - ACT_DIGIT_0);
		if (v == 2 && edit.proto != OOK_PT2262)
			return true;
		ook_set_symbol(&edit, cursor, v);
		cursor = (uint8_t)((cursor + 1u) % n);
		break;
	}
	case ACT_SELECT: ui_pop(); return true;
	default: return false;
	}
	ui_dirty();
	return true;
}

static void code_enter(void)
{
	if (cursor >= ook_symbols(&edit))
		cursor = 0;
}

static const char *code_hint(void)
{
	return edit.proto == OOK_PT2262 ? TR(OOK_HINT_TRITS, "0 1 2=F set  Up/Dn move  OK") :
					  TR(OOK_HINT_BITS, "0 1 set  Up/Dn move  OK");
}

const ui_scr_def_t ui_ook_code_screen = {
	.name = "ook-code", .flags = SF_LIST | SF_HINT_FN, .prefix = TRN(OOK_LABEL_CODE, "Code"),
	.hint_fn = code_hint,
	.count = code_count, .body = code_body, .key = code_key, .enter = code_enter, .title = edit_title,
};

#if CONFIG_CLOCK
// --- A timer: the time, the days, how long; kept on leaving ---

enum { TM_TIME, TM_DAYS, TM_LEN, TM_COUNT };
static ook_timer_t timer_t0, timer_now;
static bool timer_typing;

static uint16_t timer_count(void) { return TM_COUNT; }

static void timer_item(uint16_t i, ui_item_t *it)
{
	static const tr_id_t names[TM_COUNT] = { TRN(CLOCK_LABEL_TIME, "Time"), TRN(OOK_LABEL_DAYS, "Days"),
		TRN(OOK_LABEL_LENGTH, "Length") };
	static const tr_id_t days[OOK_DAYS_COUNT] = { TRN(VALUE_OFF, "Off"), TRN(OOK_VALUE_ONCE, "Once"),
		TRN(OOK_VALUE_DAILY, "Every day"), TRN(OOK_VALUE_WORKDAYS, "Mon-Fri"), TRN(OOK_VALUE_WEEKEND, "Sat-Sun") };
	uint8_t d = ook_timer_days(timer_now);
	sbuf_t b;

	if (i >= TM_COUNT)
		return;
	it->num = (char)('1' + i);
	str_copy(it->label, sizeof it->label, tr(names[i]));
	sb_init(&b, it->value, sizeof it->value);
	if (i == TM_TIME && timer_typing) {
		for (uint8_t k = 0; k < ndigits; k++)
			sb_chr(&b, digits[k]);
		sb_chr(&b, '_');
	} else if (i == TM_TIME) {
		ui_sb_hm(&b, (uint8_t)(ook_timer_min(timer_now) / 60u), (uint8_t)(ook_timer_min(timer_now) % 60u));
	} else if (i == TM_DAYS) {
		sb_str(&b, tr(days[d < OOK_DAYS_COUNT ? d : 0]));
	} else {
		sb_u32(&b, ook_timer_lens[ook_timer_len(timer_now)], 1);
		sb_str(&b, " s");
	}
}

static void timer_select(uint16_t i, bool hold)
{
	uint16_t min = ook_timer_min(timer_now);
	uint8_t d = ook_timer_days(timer_now), len = ook_timer_len(timer_now);

	(void)hold;
	switch (i) {
	case TM_TIME:
		timer_typing = true;
		ndigits = 0;
		break;
	case TM_DAYS: d = (uint8_t)((d + 1u) % OOK_DAYS_COUNT); break;
	case TM_LEN: len = (uint8_t)((len + 1u) % OOK_LENS); break;
	default: return;
	}
	timer_now = ook_timer(min, d, len);
	ui_dirty();
}

static bool timer_key(const input_event_t *ev)
{
	bool done, off;

	if (!timer_typing)
		return false;
	bool taken = ui_digits_key(ev, digits, &ndigits, 4, &done, &off);
	if (done || off)
		timer_typing = false;
	if (done && ndigits != 0) {
		uint32_t v = 0;
		for (uint8_t k = 0; k < ndigits; k++)
			v = v * 10u + (uint32_t)(digits[k] - '0');
		if (ndigits != 4u || v / 100u > 23u || v % 100u > 59u) {
			ui_toast(TR(CLOCK_TOAST_BAD, "Not a time or date"));
			return taken;
		}
		uint8_t d = ook_timer_days(timer_now);
		timer_now = ook_timer((uint16_t)(v / 100u * 60u + v % 100u), d != OOK_DAYS_OFF ? d : (uint8_t)OOK_DAYS_ALL,
				      ook_timer_len(timer_now));	// a time typed is a timer wanted
	}
	return taken;
}

static void timer_enter(void)
{
	timer_t0 = timer_now = timer_get(edit_slot, timer_n);
	timer_typing = false;
}

static void timer_leave(void)
{
	if (timer_now == timer_t0 || !timer_set(edit_slot, timer_n, timer_now))
		return;
	if (*ui_clock_text() == '\0')
		ui_toast(TR(OOK_TOAST_NO_CLOCK, "Saved. Set the clock too"));
	else
		ui_toast(TR(TOAST_SAVED, "Saved"));
}

const ui_scr_def_t ui_ook_timer_screen = {
	.name = "ook-timer", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(OOK_TITLE_TIMER, "Timer"),
	.hint = TRN(OOK_HINT_EDIT, "OK change  Back"),
	.count = timer_count, .item = timer_item, .select = timer_select, .key = timer_key, .enter = timer_enter,
	.leave = timer_leave, .title = edit_title,
};
#endif

#endif
