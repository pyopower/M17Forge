// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
#include "tetra/tetra_book.h"

#include <string.h>

#include "apps/app_store.h"
#include "board.h"
#include "hal_flash.h"
#include "storage/storage.h"

// Two halves, one in use: a header and then records one after the other. A record deleted or replaced has its flag
// cleared where it is; a full half is copied to the other one without them, whose header is written last
#define REC		20u
#define HALF		(APP_BOOK_SIZE / 2u)
#define SLOTS		(HALF / REC)
#define CHUNK		12u			// records read at a time
#define MAGIC		0x4B424754u		// "TGBK"
#define LIVE		0xFFu
#define DEAD		0x00u

static uint32_t base;				// the area, 0 none
static uint8_t half;
static uint32_t seq;				// its header's, 0: no half is written yet
static uint16_t next, live;			// the first free slot; the records in use
static volatile uint32_t gen;
static uint8_t shown[(SLOTS + 7u) / 8u];	// the slots tetra_book_show picked
static uint16_t shown_n, last_i, last_slot;	// the last one tetra_book_get found

_Static_assert(SLOTS > TETRA_BOOK_MAX + 64u, "room to change a full list");

static uint32_t at(uint8_t h, uint16_t slot) { return base + h * HALF + slot * REC; }

static uint8_t sum(const uint8_t r[REC])	// all but the flag and itself
{
	uint8_t c = 0xA5;

	for (unsigned i = 0; i < REC; i++)
		if (i != 3 && i != 7)
			c = (uint8_t)((uint8_t)(c << 1 | c >> 7) ^ r[i]);
	return c == 0xFF ? 0 : c;
}

static bool rd(uint32_t a, void *p, uint32_t n) { return board.flash->read(a, p, n); }

static uint32_t get24(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16; }

static void put24(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
}

static bool good(const uint8_t r[REC]) { return r[3] == LIVE && r[7] == sum(r) && get24(r) != 0xFFFFFFu; }

static bool on_net(const uint8_t *r, uint32_t net) { return !net || !get24(r + 4) || get24(r + 4) == net; }

static void parse(const uint8_t r[REC], tetra_book_t *b)
{
	b->ssi = get24(r);
	b->net = get24(r + 4);
	memcpy(b->name, r + 8, TETRA_BOOK_NAME);
	b->name[TETRA_BOOK_NAME] = '\0';
}

typedef bool (*each_fn)(uint16_t slot, const uint8_t r[REC], void *ctx);	// false: enough

static bool each(each_fn fn, void *ctx)
{
	uint8_t b[CHUNK * REC];

	for (uint16_t s = 1; s < next; s = (uint16_t)(s + CHUNK)) {
		uint16_t n = next - s < (int)CHUNK ? (uint16_t)(next - s) : (uint16_t)CHUNK;

		if (!rd(at(half, s), b, n * REC))
			return false;
		for (uint16_t i = 0; i < n; i++)
			if (good(b + i * REC) && !fn((uint16_t)(s + i), b + i * REC, ctx))
				return true;
	}
	return true;
}

static bool count_one(uint16_t slot, const uint8_t *r, void *ctx)
{
	(void)slot;
	(void)r;
	(void)ctx;
	live++;
	return true;
}

static uint32_t header(uint8_t h)
{
	uint32_t w[3];

	return rd(at(h, 0), w, sizeof w) && w[0] == MAGIC && w[2] == ~w[1] && w[1] != 0xFFFFFFFFu ? w[1] : 0;
}

bool tetra_book_open(void)
{
	const hal_flash_map_t *m = storage_map();
	uint8_t b[CHUNK * REC];

	storage_lock();				// also later, when the site wrote the list: nothing is kept in between
	base = storage_ready() && m != NULL && m->apps_size >= APP_STORE_AREA ? m->apps_addr + APP_BOOK_AT : 0;
	next = live = 0;
	seq = 0;
	gen++;
	if (!base) {
		storage_unlock();
		return false;
	}
	uint32_t s0 = header(0), s1 = header(1);

	half = s1 > s0;
	seq = half ? s1 : s0;
	if (seq) {
		next = 1;
		for (uint16_t s = 1; s < SLOTS; s = (uint16_t)(s + CHUNK)) {
			uint16_t n = SLOTS - s < CHUNK ? (uint16_t)(SLOTS - s) : (uint16_t)CHUNK;

			if (!rd(at(half, s), b, n * REC)) {
				base = 0;
				break;
			}
			for (unsigned i = 0; i < n * REC; i++)
				if (b[i] != 0xFF)
					next = (uint16_t)(s + i / REC + 1u);
		}
		(void)each(count_one, NULL);
	}
	storage_unlock();
	return base != 0;
}

uint32_t tetra_book_gen(void) { return gen; }

typedef struct {
	uint32_t ssi, net;
	uint16_t slot;
	uint8_t r[REC];
} find_t;

static bool find_one(uint16_t slot, const uint8_t *r, void *ctx)
{
	find_t *f = ctx;

	if (get24(r) != f->ssi || !on_net(r, f->net))
		return true;
	f->slot = slot;
	memcpy(f->r, r, REC);
	return f->net && get24(r + 4) != f->net;	// one of no network: perhaps there is the network's own
}

static bool find(uint32_t ssi, uint32_t net, find_t *f)
{
	f->ssi = ssi;
	f->net = net;
	f->slot = 0;
	return base && each(find_one, f) && f->slot;
}

typedef struct {
	uint8_t to;
	uint16_t n;
	bool ok, clear;
	uint32_t net;
} copy_t;

static bool copy_one(uint16_t slot, const uint8_t *r, void *ctx)
{
	copy_t *c = ctx;

	(void)slot;
	if (c->clear && on_net(r, c->net))
		return true;
	c->ok = board.flash->write(at(c->to, c->n), r, REC);
	c->n++;
	return c->ok;
}

// The records in use to the other half, which is the one from now on
static bool compact(bool clear, uint32_t net)
{
	copy_t c = { .to = (uint8_t)(seq ? !half : 0), .n = 1, .ok = true, .clear = clear, .net = net };
	uint32_t w[3] = { MAGIC, seq + 1u, ~(seq + 1u) };

	for (uint32_t a = 0; a < HALF; a += board.flash->erase_size)
		if (!board.flash->erase(at(c.to, 0) + a))
			return false;
	if ((seq && !each(copy_one, &c)) || !c.ok || !board.flash->write(at(c.to, 0), w, sizeof w))
		return false;
	half = c.to;
	seq++;
	next = c.n;
	live = (uint16_t)(c.n - 1u);
	return true;
}

static bool kill(uint16_t slot)
{
	static const uint8_t dead = DEAD;

	if (!board.flash->write(at(half, slot) + 3u, &dead, 1))
		return false;
	live--;
	return true;
}

static tetra_book_res_t put(uint32_t ssi, uint32_t net, const char *name)
{
	find_t f;
	uint8_t r[REC];

	if (!base || !ssi || ssi >= 0xFFFFFFu)
		return TETRA_BOOK_FAILED;
	memset(r, 0, sizeof r);
	put24(r, ssi);
	r[3] = LIVE;
	put24(r + 4, net);
	bool was = find(ssi, net, &f);

	if (was) {
		memcpy(r + 4, f.r + 4, 3);
		memcpy(r + 8, f.r + 8, TETRA_BOOK_NAME);
	}
	if (name != NULL) {
		memset(r + 8, 0, TETRA_BOOK_NAME);
		for (unsigned i = 0; i < TETRA_BOOK_NAME && name[i]; i++)
			r[8 + i] = (uint8_t)name[i];
	}
	r[7] = sum(r);
	if (was && memcmp(r, f.r, REC) == 0)
		return TETRA_BOOK_OK;
	if (!was && live >= TETRA_BOOK_MAX)
		return TETRA_BOOK_FULL;
	if (!seq || next >= SLOTS) {
		if (!compact(false, 0))
			return TETRA_BOOK_FAILED;
		if (was)
			(void)find(ssi, net, &f);	// it moved
	}
	uint16_t slot = next++;			// used even if it fails: it may be half written

	gen++;
	if (!board.flash->write(at(half, slot), r, REC))
		return TETRA_BOOK_FAILED;
	live++;
	return !was || kill(f.slot) ? TETRA_BOOK_OK : TETRA_BOOK_FAILED;	// the new one first: a cut leaves two, not none
}

tetra_book_res_t tetra_book_put(uint32_t ssi, uint32_t net, const char *name)
{
	storage_lock();
	tetra_book_res_t r = put(ssi, net, name);
	storage_unlock();
	return r;
}

bool tetra_book_remove(uint32_t ssi, uint32_t net)
{
	find_t f;
	bool ok = true, any = false;

	storage_lock();
	while (ok && find(ssi, net, &f)) {	// two after a cut, and the one of no network
		ok = kill(f.slot);
		any = true;
	}
	gen++;
	storage_unlock();
	return ok && any;
}

bool tetra_book_clear(uint32_t net)
{
	storage_lock();
	bool ok = base && (!live || compact(true, net));
	gen++;
	storage_unlock();
	return ok;
}

typedef struct {
	uint32_t net;
	const uint32_t *skip;
	uint16_t *where;
	uint8_t n;
} show_t;

static bool show_one(uint16_t slot, const uint8_t *r, void *ctx)
{
	const show_t *s = ctx;

	if (!on_net(r, s->net))
		return true;
	for (unsigned i = 0; i < s->n; i++)
		if (s->skip[i] == get24(r)) {
			if (!s->where[i] || get24(r + 4))	// the network's own rather than that of none
				s->where[i] = slot;
			return true;
		}
	shown[slot / 8u] |= (uint8_t)(1u << slot % 8u);
	shown_n++;
	return true;
}

uint16_t tetra_book_show(uint32_t net, const uint32_t *skip, uint16_t *where, uint8_t n)
{
	show_t s = { .net = net, .skip = skip, .where = where, .n = n };

	for (unsigned i = 0; i < n; i++)
		where[i] = 0;

	memset(shown, 0, sizeof shown);
	shown_n = 0;
	last_slot = 0;
	if (!base)
		return 0;
	storage_lock();
	(void)each(show_one, &s);
	storage_unlock();
	return shown_n;
}

bool tetra_book_at(uint16_t place, tetra_book_t *b)
{
	uint8_t r[REC];

	if (!base || !place || place >= next)
		return false;
	storage_lock();
	bool ok = rd(at(half, place), r, REC) && good(r);	// gone since: the next tetra_book_show knows
	storage_unlock();
	if (ok)
		parse(r, b);
	return ok;
}

bool tetra_book_get(uint16_t i, tetra_book_t *b)
{
	if (i >= shown_n)
		return false;
	if (!last_slot || i < last_i) {		// from the newest down
		last_slot = SLOTS;
		last_i = 0xFFFF;
	}
	while (last_i != i) {
		do {
			if (--last_slot == 0)
				return false;
		} while (!(shown[last_slot / 8u] & 1u << last_slot % 8u));
		last_i++;
	}
	return tetra_book_at(last_slot, b);
}

bool tetra_book_find(uint32_t ssi, uint32_t net, tetra_book_t *r)
{
	find_t f;

	storage_lock();
	bool ok = find(ssi, net, &f);
	storage_unlock();
	if (ok)
		parse(f.r, r);
	return ok;
}
