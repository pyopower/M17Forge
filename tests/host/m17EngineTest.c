// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// The M17 engine (core/m17/m17_engine.c) and the air interface session under it, on the made-up providers of
// nxdnEngineTest.c: a call from one radio is heard by the other with its LSF and its Codec2 frames in order; late
// entry through the LICH; the CAN squelch; an abort. With a file argument, symbols a radio received on air
// (tools: a record per chunk, u16 nsyms, the hard dibits, then nsyms soft values) go through the receive side.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m17/m17_engine.h"
#include "air/air_syms.h"

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t rng_state = 0xBADC0DE;
static uint32_t rng(void)
{
	rng_state ^= rng_state << 13;
	rng_state ^= rng_state >> 17;
	rng_state ^= rng_state << 5;
	return rng_state;
}

// ── Two providers, each other's far end. A chunk is 30 ms of symbols at the session's rate ──
#define CHUNK_MAX	144
#define DEPTH		4
typedef struct {
	air_event_cb_t cb;
	void *ctx;
	bool open, on, begun_ev;
	uint16_t chunk;
	air_tx_chunk_t q[DEPTH];
	uint8_t qn;
	uint32_t underruns, sent_syms, now_us;
	bool keyed;
	uint32_t keyed_violations;
} prov_t;
static prov_t prov[2];

static void ev(prov_t *p, uint8_t kind, const air_chunk_t *c)
{
	air_event_t e = { .kind = kind, .t_us = p->now_us, .chunk = c };

	if (p->cb)
		p->cb(&e, p->ctx);
}

static void deliver(prov_t *to, const uint8_t *syms, uint16_t n)
{
	int8_t soft[CHUNK_MAX];
	air_chunk_t c = { .t_us = to->now_us, .nsyms = n, .sync_at = -1, .hard = syms, .soft = soft };

	for (uint16_t i = 0; i < n; i++)
		soft[i] = (int8_t)(32 * air_sym_level(air_sym_get(syms, i)));
	if (to->open && !to->on)
		ev(to, AIR_EV_RX, &c);
}

static void step(uint8_t i)
{
	prov_t *p = &prov[i], *far = &prov[i ^ 1];

	p->now_us += 30000;
	if (!p->on) {
		if (!far->on) {
			uint8_t noise[CHUNK_MAX / 4];

			for (uint8_t k = 0; k < sizeof(noise); k++)
				noise[k] = (uint8_t)rng();
			deliver(p, noise, p->chunk);
		}
		return;
	}
	if (!p->keyed)
		p->keyed_violations++;
	if (!p->begun_ev) {
		p->begun_ev = true;
		ev(p, AIR_EV_TX_STARTED, NULL);
	}
	if (!p->qn) {
		uint8_t idle[CHUNK_MAX / 4];

		memset(idle, 0x77, sizeof(idle));
		p->underruns++;
		deliver(far, idle, p->chunk);
		ev(p, AIR_EV_TX_UNDERRUN, NULL);
		return;
	}
	air_tx_chunk_t c = p->q[0];

	memmove(p->q, p->q + 1, (size_t)(--p->qn) * sizeof(c));
	p->sent_syms += c.nsyms;
	deliver(far, c.syms, c.nsyms);
	if (c.flags & AIR_TX_LAST) {
		p->on = false;
		ev(p, AIR_EV_TX_DONE, NULL);
	} else {
		ev(p, AIR_EV_TX_SPACE, NULL);
	}
}

// The board's answer: M17's profile (4800 symbols/s, its two patterns), nothing else
static uint32_t p_fit(const air_profile_t *pr)
{
	return pr->sym_rate == 4800 && pr->nsyncs == 2 ? AIR_FIT_RX | AIR_FIT_TX | AIR_FIT_SOFT : 0;
}
static bool p_open(uint8_t i, const air_profile_t *pr, air_event_cb_t cb, void *ctx)
{
	memset(&prov[i], 0, sizeof(prov[i]));
	prov[i].cb = cb;
	prov[i].ctx = ctx;
	prov[i].open = true;
	prov[i].chunk = (uint16_t)(pr->sym_rate * 3 / 100);
	return true;
}
static void p_close(uint8_t i) { prov[i].open = prov[i].on = false; prov[i].cb = NULL; }
static bool p_begin(uint8_t i) { if (!prov[i].qn) return false; prov[i].on = true; prov[i].begun_ev = false; return true; }
static bool p_queue(uint8_t i, const air_tx_chunk_t *c)
{
	if (prov[i].qn == DEPTH)
		return false;
	prov[i].q[prov[i].qn++] = *c;
	return true;
}
static void p_end(uint8_t i) { if (prov[i].qn) prov[i].q[prov[i].qn - 1].flags |= AIR_TX_LAST; }
static void p_abort(uint8_t i) { prov[i].qn = 0; prov[i].on = false; ev(&prov[i], AIR_EV_TX_DONE, NULL); }

#define PROVIDER(i) \
	static bool open##i(const air_profile_t *pr, air_event_cb_t cb, void *ctx) { return p_open(i, pr, cb, ctx); } \
	static void close##i(void) { p_close(i); } \
	static void restart##i(void) { } \
	static bool begin##i(void) { return p_begin(i); } \
	static bool queue##i(const air_tx_chunk_t *c) { return p_queue(i, c); } \
	static uint8_t space##i(void) { return (uint8_t)(DEPTH - prov[i].qn); } \
	static void end##i(void) { p_end(i); } \
	static void abort##i(void) { p_abort(i); } \
	static uint32_t now##i(void) { return prov[i].now_us; } \
	static hal_air_t air##i = { p_fit, open##i, close##i, restart##i, begin##i, queue##i, space##i, end##i, abort##i, \
				    now##i, NULL, NULL, NULL, NULL, 72, DEPTH, 60, 100 };
PROVIDER(0)
PROVIDER(1)

// ── The two radios ──
#define VMAX	400
typedef struct {
	m17_engine_t e;
	uint8_t starts, ends;
	uint8_t voice[VMAX][M17_C2_BYTES];
	uint8_t bad[VMAX];
	uint16_t nvoice;
	uint8_t enc[VMAX][M17_C2_BYTES];
	uint16_t enc_made, enc_taken;
} radio_t;
static radio_t r[2];

static void h_start(void *ctx) { radio_t *x = ctx; x->starts++; }
static void h_end(void *ctx) { radio_t *x = ctx; x->ends++; }
static void h_voice(const uint8_t c2[M17_C2_BYTES], bool bad, void *ctx)
{
	radio_t *x = ctx;

	if (x->nvoice < VMAX) {
		x->bad[x->nvoice] = bad;
		memcpy(x->voice[x->nvoice++], c2, M17_C2_BYTES);
	}
}
static bool h_tx_voice(uint8_t c2[M17_C2_BYTES], void *ctx)
{
	radio_t *x = ctx;

	if (x->enc_taken == x->enc_made)
		return false;
	memcpy(c2, x->enc[x->enc_taken++], M17_C2_BYTES);
	return true;
}
static const m17_engine_hooks_t hooks = { h_start, h_voice, h_end, h_tx_voice };

static void encode(radio_t *x, uint8_t n)
{
	while (n-- && x->enc_made < VMAX) {
		for (uint8_t k = 0; k < M17_C2_BYTES; k++)
			x->enc[x->enc_made][k] = (uint8_t)rng();
		x->enc_made++;
	}
}

static m17_engine_cfg_t cfg_of(const char *src, const char *dst, uint8_t tx_can, uint8_t rx_can)
{
	m17_engine_cfg_t c;

	memset(&c, 0, sizeof c);
	m17_callsign_encode(src, c.src);
	m17_callsign_encode(dst, c.dst);
	c.tx_can = tx_can;
	c.rx_can = rx_can;
	return c;
}

static void begin(uint8_t i, const m17_engine_cfg_t *cfg)
{
	hal_air_t *air = i ? &air1 : &air0;

	memset(&r[i], 0, sizeof(r[i]));
	air->tx_chunk_syms = 144;
	CHECK(m17_engine_begin(&r[i].e, air, cfg, &hooks, &r[i]), "radio %u begins", i);
}

static void steps(uint16_t n)
{
	while (n--) {
		step(0);
		step(1);
	}
}

// Radio 0 transmits: n_key chunk periods (30 ms) with the key down, the encoder making 3 frames per 2 periods (20 ms
// each), none during stall_from..stall_to; then lets go and runs until the air is quiet. Returns the periods taken
static uint16_t over(uint16_t n_key, uint16_t stall_from, uint16_t stall_to, uint16_t late_from)
{
	uint16_t n = 0;

	CHECK(m17_engine_tx_prepare(&r[0].e), "preamble and LSF queued");
	CHECK(m17_engine_tx_state(&r[0].e) == AIR_TX_PRIMING && !prov[0].on, "primed, not sending");
	prov[0].keyed = true;
	CHECK(m17_engine_tx_go(&r[0].e), "go");
	for (; n < 800; n++) {
		if (n == n_key)
			m17_engine_tx_stop(&r[0].e);
		if (n < n_key && !(n >= stall_from && n < stall_to))
			encode(&r[0], (uint8_t)(1 + (n & 1)));
		if (late_from && n == late_from)
			prov[1].open = true;		// the far radio starts listening now
		steps(1);
		if (m17_engine_tx_state(&r[0].e) == AIR_TX_DONE) {
			prov[0].keyed = false;
			m17_engine_tx_clear(&r[0].e);
			break;
		}
	}
	steps(20);
	return n;
}

// The frames heard against the frames made: every made one in order, silence between them allowed
static uint16_t matched(const radio_t *rx, const radio_t *tx, uint16_t *first)
{
	uint16_t m = 0, k = 0;

	*first = 0xFFFF;
	for (uint16_t i = 0; i < rx->nvoice; i++) {
		if (!memcmp(rx->voice[i], m17_c2_silence, M17_C2_BYTES))
			continue;
		for (uint16_t j = k; j < tx->enc_made; j++) {
			if (!memcmp(rx->voice[i], tx->enc[j], M17_C2_BYTES)) {
				if (*first == 0xFFFF)
					*first = j;
				if (j == k || m == 0)
					m++;
				k = (uint16_t)(j + 1);
				break;
			}
		}
	}
	return m;
}

static void test_call(void)
{
	m17_engine_cfg_t a = cfg_of("EA3XYZ", "M17-213 A", 0, 0), b = cfg_of("EA1ABC", "@ALL", 0, M17_CAN_ANY);
	m17_engine_view_t v;
	uint16_t first, m;
	char s[10], d[10];

	begin(0, &a);
	begin(1, &b);
	steps(10);
	over(100, 0, 0, 0);
	m17_engine_view(&r[1].e, &v);
	CHECK(r[1].starts == 1 && r[1].ends == 1, "one call heard: %u starts %u ends", r[1].starts, r[1].ends);
	CHECK(v.rx_have_lsf && !v.rx_late, "its LSF from the LSF frame");
	m17_callsign_decode(v.rx_lsf + M17_LSF_SRC, s);
	m17_callsign_decode(v.rx_lsf + M17_LSF_DST, d);
	CHECK(!strcmp(s, "EA3XYZ") && !strcmp(d, "M17-213 A"), "src %s dst %s", s, d);
	m = matched(&r[1], &r[0], &first);
	CHECK(first == 0 && m == r[0].enc_taken, "every frame sent heard in order: %u of %u (first %u)", m,
	      r[0].enc_taken, first);
	CHECK(v.fec_bits == 0 && v.lich_bad == 0, "clean: %u bits, %u LICH", (unsigned)v.fec_bits, (unsigned)v.lich_bad);
	CHECK(prov[0].underruns == 0 && prov[0].keyed_violations == 0, "no underrun (%u), keyed throughout",
	      (unsigned)prov[0].underruns);
	CHECK(r[1].nvoice % 2 == 0 && r[1].nvoice >= r[0].enc_taken, "%u frames played for %u sent", r[1].nvoice,
	      r[0].enc_taken);
	m17_engine_end(&r[0].e);
	m17_engine_end(&r[1].e);
}

static void test_stall(void)
{
	m17_engine_cfg_t a = cfg_of("EA3XYZ", "ECHO", 0, 0), b = cfg_of("EA1ABC", "@ALL", 0, M17_CAN_ANY);
	m17_engine_view_t v;
	uint16_t first, m;

	begin(0, &a);
	begin(1, &b);
	steps(10);
	over(100, 30, 40, 0);
	m17_engine_view(&r[0].e, &v);
	CHECK(v.tx_filler > 0, "the stall was covered with silence (%u)", (unsigned)v.tx_filler);
	CHECK(prov[0].underruns == 0, "never an underrun (%u)", (unsigned)prov[0].underruns);
	m = matched(&r[1], &r[0], &first);
	CHECK(m == r[0].enc_taken && r[1].ends == 1, "all heard: %u of %u", m, r[0].enc_taken);
	m17_engine_end(&r[0].e);
	m17_engine_end(&r[1].e);
}

static void test_late(void)
{
	m17_engine_cfg_t a = cfg_of("EA3XYZ", "ECHO", 0, 0), b = cfg_of("EA1ABC", "@ALL", 0, M17_CAN_ANY);
	m17_engine_view_t v;
	char s[10];

	begin(0, &a);
	begin(1, &b);
	prov[1].open = false;
	steps(10);
	over(150, 0, 0, 20);	// joins 600 ms in
	m17_engine_view(&r[1].e, &v);
	m17_callsign_decode(v.rx_lsf + M17_LSF_SRC, s);
	CHECK(r[1].starts == 1 && v.rx_late && !strcmp(s, "EA3XYZ"), "late entry: %u starts, late %d, src %s",
	      r[1].starts, v.rx_late, s);
	CHECK(r[1].nvoice > 0 && r[1].ends == 1, "its voice from there on (%u frames)", r[1].nvoice);
	m17_engine_end(&r[0].e);
	m17_engine_end(&r[1].e);
}

static void test_can(void)
{
	m17_engine_cfg_t a = cfg_of("EA3XYZ", "ECHO", 3, 0), b = cfg_of("EA1ABC", "@ALL", 0, 5);
	m17_engine_view_t v;

	begin(0, &a);
	begin(1, &b);
	steps(10);
	over(60, 0, 0, 0);
	m17_engine_view(&r[1].e, &v);
	CHECK(r[1].starts == 0 && r[1].nvoice == 0 && v.rx_calls == 1 && v.can_rejects == 1,
	      "another CAN: seen (%u), not played (%u starts)", (unsigned)v.rx_calls, r[1].starts);
	m17_engine_end(&r[1].e);
	b.rx_can = 3;
	begin(1, &b);
	over(60, 0, 0, 0);
	CHECK(r[1].starts == 1 && r[1].nvoice > 0, "its own CAN: played");
	m17_engine_end(&r[0].e);
	m17_engine_end(&r[1].e);
}

static void test_abort(void)
{
	m17_engine_cfg_t a = cfg_of("EA3XYZ", "ECHO", 0, 0), b = cfg_of("EA1ABC", "@ALL", 0, M17_CAN_ANY);
	m17_engine_view_t v;

	begin(0, &a);
	begin(1, &b);
	steps(5);
	CHECK(m17_engine_tx_prepare(&r[0].e), "prepare");
	prov[0].keyed = true;
	CHECK(m17_engine_tx_go(&r[0].e), "go");
	for (uint8_t n = 0; n < 30; n++) {
		encode(&r[0], 2);
		steps(1);
	}
	m17_engine_tx_abort(&r[0].e);
	CHECK(m17_engine_tx_state(&r[0].e) == AIR_TX_DONE, "aborted");
	m17_engine_tx_clear(&r[0].e);
	prov[0].keyed = false;
	steps(40);
	m17_engine_view(&r[1].e, &v);
	CHECK(r[1].starts == 1 && r[1].ends == 1 && !v.rx_active, "the far end hears the call cut and ends it");
	m17_engine_end(&r[0].e);
	m17_engine_end(&r[1].e);
}

static unsigned nbad(const radio_t *x)
{
	unsigned n = 0;

	for (uint16_t i = 0; i < x->nvoice; i++)
		n += x->bad[i];
	return n;
}

// Symbols received on air by a radio (`rfoundry_debug.py air rx` turned into records): through the receive side
static void test_file(const char *path, int want_frames)
{
	FILE *f = fopen(path, "rb");
	m17_engine_cfg_t b = cfg_of("EA1ABC", "@ALL", 0, M17_CAN_ANY);
	m17_engine_view_t v;
	uint8_t hard[CHUNK_MAX / 4];
	int8_t soft[CHUNK_MAX];
	uint16_t n;
	char s[10], d[10];

	CHECK(f != NULL, "%s opens", path);
	if (!f)
		return;
	begin(1, &b);
	while (fread(&n, 2, 1, f) == 1 && n && n <= CHUNK_MAX) {
		air_chunk_t c = { .t_us = prov[1].now_us, .nsyms = n, .sync_at = -1, .hard = hard, .soft = soft };

		if (fread(hard, (n + 3) / 4, 1, f) != 1 || fread(soft, n, 1, f) != 1)
			break;
		prov[1].now_us += (uint32_t)n * 208;
		ev(&prov[1], AIR_EV_RX, &c);
	}
	fclose(f);
	m17_engine_view(&r[1].e, &v);
	m17_callsign_decode(v.rx_lsf + M17_LSF_SRC, s);
	m17_callsign_decode(v.rx_lsf + M17_LSF_DST, d);
	printf("  on air: %u calls, LSF %s -> %s (late %d), %u stream frames, %u Codec2 frames played, %u bad, "
	       "%u Viterbi bits, %u LICH bad, %u LSF bad\n", (unsigned)v.rx_calls, s, d, v.rx_late, (unsigned)v.frames,
	       r[1].nvoice, nbad(&r[1]), (unsigned)v.fec_bits, (unsigned)v.lich_bad, (unsigned)v.lsf_bad);
	CHECK(r[1].starts >= 1 && r[1].ends == r[1].starts, "a call heard and ended");
	if (want_frames)
		CHECK(r[1].nvoice - nbad(&r[1]) == 2u * (unsigned)want_frames, "%u good Codec2 frames for %d stream frames",
		      r[1].nvoice - nbad(&r[1]), want_frames);
	m17_engine_end(&r[1].e);
}

int main(int argc, char **argv)
{
	test_call();
	test_stall();
	test_late();
	test_can();
	test_abort();
	if (argc > 1)
		test_file(argv[1], argc > 2 ? atoi(argv[2]) : 0);
	printf("m17EngineTest: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
