// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// POCSAG on a channel, the radio core's side (radio_pocsag.h)
#include "config.h"
#if CONFIG_POCSAG	// the whole file
#include <string.h>
#include "board.h"
#include "radio/radio_pocsag.h"
#include "radio/radio_bands.h"
#include "pocsag/pocsag_engine.h"
#include "codeplug/codeplug_modes.h"
#include "dmr/dmrDataService.h"

#define RING	4u		// pages between the provider's task and the radio core's: a batch holds at most 8 addresses,
				// and the radio core drains every tick
#define RX_HOLD_MS	1000u

// While running: the DMR vocoder's state block, which it lends while no DMR voice runs (hal_vocoder_t.lend; an air
// mode runs with the DMR stack stopped), so POCSAG costs no RAM of its own for the engine
// and the pages kept live there too, and go with it
typedef struct {
	pocsag_engine_t eng;		// first: eng points at the whole
	pocsag_page_t ring[RING];
	pager_t pager;
} pocsag_mem_t;
static pocsag_engine_t *eng;
#define MEM	((pocsag_mem_t *)(void *)eng)
static bool pager_on;			// Tools > Pager runs it, not a channel
static pager_cfg_t pager_cfg;
static pager_clock_t clock_utc, clock_local;	// outlive the pager
static volatile uint32_t pager_seq;	// odd while the radio core's task changes what the screen reads
static uint32_t own_ric;		// 0: every page heard
static volatile uint8_t ring_w, ring_r;	// written by the provider's task / the radio core's
static volatile uint32_t ring_lost;
_Static_assert(POCSAG_PAGE_TEXT_MAX == POCSAG_TEXT_MAX && POCSAG_PAGE_RIC_MAX == POCSAG_RIC_MAX, "radio_pocsag.h");
static char req_text[POCSAG_TEXT_MAX + 1];
static pocsag_page_t staged;
static bool have_staged;
static uint32_t rx_ms;
static bool rx_shown;

bool radio_pocsag_fits(void)
{
	return board.air != NULL && (pocsag_engine_fit(board.air, 1200) & AIR_FIT_RX) != 0;
}

bool radio_pocsag_take(channel_t *ch)
{
	if (ch->kind != CODEPLUG_KIND_POCSAG || !radio_pocsag_fits() || radio_listen_band(ch->rx_hz))
		return false;
	ch->mode = RADIO_MODE_POCSAG;
	ch->bw = RADIO_BW_25K;
	ch->tx_hz = ch->rx_hz;		// simplex
	return true;
}

bool radio_pocsag_running(void)
{
	return eng != NULL;
}

// Provider's task: a page for us (or every page, RIC 0) into the ring; tone-only alerts carry no text for the inbox
static void on_page(const pocsag_page_t *p, void *ctx)
{
	uint8_t w = ring_w;

	(void)ctx;
	if ((!pager_on && own_ric != 0 && p->ric != own_ric) || p->len == 0)
		return;
	if ((uint8_t)(w - ring_r) >= RING) {
		ring_lost++;
		return;
	}
	MEM->ring[w % RING] = *p;
	ring_w = (uint8_t)(w + 1u);
}

static void pager_open(void) { pager_seq++; __asm__ volatile("" ::: "memory"); }
static void pager_close(void) { __asm__ volatile("" ::: "memory"); pager_seq++; }

bool radio_pocsag_begin(const channel_t *ch, uint16_t number)
{
	static const pocsag_engine_hooks_t hooks = { .rx_page = on_page };

	radio_pocsag_end();
	(void)number;
	// The channel's own ID is its RIC (channel-modes.md: the stand-in record's DMR ID field)
	own_ric = ch->dmr_id <= POCSAG_RIC_MAX ? ch->dmr_id : 0u;
	ring_w = ring_r = 0;
	have_staged = false;
	size_t len = 0;
	void *m = board.vocoder != NULL && board.vocoder->lend != NULL ? board.vocoder->lend(&len) : NULL;
	if (m == NULL || len < sizeof(pocsag_mem_t) || ((uintptr_t)m & 3u) != 0)
		return false;
	memset(m, 0, sizeof(pocsag_mem_t));
	((pocsag_mem_t *)m)->pager.cfg = pager_cfg;
	eng = m;			// before it starts: its first page goes to the ring
	if (!pocsag_engine_begin(eng, board.air, 1200, &hooks, NULL)) {
		eng = NULL;
		return false;
	}
	return true;
}

void radio_pocsag_end(void)
{
	if (eng != NULL)
		pocsag_engine_end(eng);
	pager_open();
	eng = NULL;			// the memory goes back (a lending vocoder rebuilds its state at its next call)
	pager_close();
	have_staged = false;
}

void radio_pocsag_pager(const pager_cfg_t *cfg)
{
	pager_on = cfg != NULL;
	if (cfg == NULL)
		return;
	pager_cfg = *cfg;
	if (eng != NULL) {
		pager_open();
		MEM->pager.cfg = *cfg;
		pager_close();
	}
}

// A page heard as a pager. True: it shows as a reception
static bool pager_page(const pocsag_page_t *p, uint32_t now_ms)
{
	pager_t *pg = &MEM->pager;

	pager_open();
	int what = pager_take(pg, p, now_ms);
	if (pg->utc.set)
		clock_utc = pg->utc;
	if (pg->local.set)
		clock_local = pg->local;
	pager_close();
	if (what == PAGER_ALERT)	// the inbox has the tone and the banner, and keeps it when the pager ends
		dmrDataServiceInboxAdd(p->ric, p->ric, false, pg->msg[0].text);
	return what != PAGER_NOTHING;
}

uint8_t ui_svc_pager_count(void)
{
	pocsag_mem_t *m = MEM;

	return m != NULL && pager_on ? pager_count(&m->pager) : 0;
}

bool ui_svc_pager_item(uint8_t i, pager_item_t *it, char label[PAGER_LABEL_MAX + 1])
{
	uint32_t was;
	bool got;

	do {
		was = pager_seq;
		__asm__ volatile("" ::: "memory");
		pocsag_mem_t *m = MEM;
		const pager_item_t *p = m != NULL && pager_on ? pager_item(&m->pager, i) : NULL;
		got = p != NULL;
		if (got) {
			*it = *p;
			it->text[POCSAG_TEXT_MAX] = 0;
			strncpy(label, pager_label(&m->pager, it->rubric), PAGER_LABEL_MAX);
			label[PAGER_LABEL_MAX] = 0;
		}
		__asm__ volatile("" ::: "memory");
	} while ((was & 1u) || was != pager_seq);
	return got;
}

void ui_svc_pager_clocks(pager_clock_t *utc, pager_clock_t *local)
{
	uint32_t was;

	do {
		was = pager_seq;
		__asm__ volatile("" ::: "memory");
		*utc = clock_utc;
		*local = clock_local;
		__asm__ volatile("" ::: "memory");
	} while ((was & 1u) || was != pager_seq);
}

bool radio_pocsag_poll(radio_pocsag_view_t *v, uint32_t now_ms)
{
	bool changed = false;

	while (eng != NULL && ring_r != ring_w) {
		pocsag_page_t *p = &MEM->ring[ring_r % RING];
		bool shows = true;

		if (pager_on) {
			shows = pager_page(p, now_ms);
		} else {
			for (char *c = p->text; *c; c++)
				if (*c == 0x7F)
					*c = '.';	// DEL: not text here, a news letter to a pager
			// The sender is the pager address: the inbox shows the number
			dmrDataServiceInboxAdd(p->ric, own_ric, false, p->text);
		}
		v->pages++;
		v->last_ric = p->ric;
		ring_r = (uint8_t)(ring_r + 1u);
		if (shows)
			rx_ms = now_ms != 0 ? now_ms : 1;
		changed = true;
	}
	bool rx = rx_ms != 0 && now_ms - rx_ms < RX_HOLD_MS;
	if (rx != rx_shown || v->rx != rx) {
		rx_shown = rx;
		v->rx = rx;
		changed = true;
	}
	return changed;
}

bool radio_pocsag_stage(uint32_t ric, const char *text)
{
	size_t n = strlen(text);

	if (eng == NULL || !(eng->session.fit & AIR_FIT_TX) || ric > POCSAG_RIC_MAX)
		return false;
	memset(&staged, 0, sizeof staged);
	staged.ric = ric;
	staged.fn_bits = 3;		// alphanumeric (the usual convention, pocsag.h)
	staged.type = POCSAG_ALPHA;
	staged.len = (uint8_t)(n < POCSAG_TEXT_MAX ? n : POCSAG_TEXT_MAX);
	memcpy(staged.text, text, staged.len);
	have_staged = true;
	return true;
}

void radio_pocsag_set_text(const char *text)
{
	strncpy(req_text, text, POCSAG_TEXT_MAX);
	req_text[POCSAG_TEXT_MAX] = '\0';
}

const char *radio_pocsag_text(void)
{
	return req_text;
}

// ── The radio core's transmit side (radio_air.h) ──
static bool p_no_tx(void)
{
	return eng != NULL && !(eng->session.fit & AIR_FIT_TX);
}

static bool p_tx_prepare(void)
{
	// Only a staged page goes out: PTT on the channel has nothing to send
	if (eng == NULL || !have_staged)
		return false;
	have_staged = false;
	return pocsag_engine_tx_prepare(eng, &staged, 1);
}

static bool p_tx_go(void)
{
	return eng != NULL && pocsag_engine_tx_go(eng);
}

static void p_tx_stop(void)
{
	// A page is sent whole: it ends by itself
}

static void p_tx_abort(void)
{
	if (eng != NULL)
		pocsag_engine_tx_abort(eng);
}

static uint8_t p_tx_state(void)
{
	return eng != NULL ? (uint8_t)pocsag_engine_tx_state(eng) : (uint8_t)AIR_TX_IDLE;
}

static void p_tx_clear(void)
{
	if (eng != NULL)
		pocsag_engine_tx_clear(eng);
}

const radio_air_ops_t radio_pocsag_air = {
	radio_pocsag_running, p_no_tx, p_tx_prepare, p_tx_go, p_tx_stop, p_tx_abort, p_tx_state, p_tx_clear,
};

#endif	// CONFIG_POCSAG
