// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// A pager on a POCSAG network (pager.h)
#include "pager.h"

#include <string.h>

// The network's own addresses
#define RIC_TIME_UTC		2504u	// "HHmmss   ddMMyy", numeric
#define RIC_XTIME_UTC		200u	// "XTIME=HHmmddMMyy", twice
#define RIC_XTIME_LOCAL		208u
#define RIC_ALPHA_UTC		216u	// "YYYYMMDDHHMMSS" as it stands, then yyMMddHHmmss
#define RIC_ALPHA_LOCAL		224u
#define RIC_RUBRIC		4512u	// '1', the rubric + 0x1F, a length, its name with 1 added to each character
#define RIC_NEWS		4520u	// the rubric + 0x1F, the place + 0x20, the text with 1 added to each character

// ── The calendar ──
static bool leap(uint32_t y) { return y % 4u == 0 && (y % 100u != 0 || y % 400u == 0); }

static uint8_t month_days(uint32_t y, uint8_t m)
{
	return m == 2 ? (leap(y) ? 29 : 28) : (uint8_t)(30u + ((m + (m > 7u)) & 1u));
}

uint32_t pager_epoch(const pager_date_t *d)
{
	uint32_t days = d->day - 1u;

	for (uint32_t y = 1970; y < d->year; y++)
		days += leap(y) ? 366u : 365u;
	for (uint8_t m = 1; m < d->month; m++)
		days += month_days(d->year, m);
	return ((days * 24u + d->hour) * 60u + d->min) * 60u + d->sec;
}

void pager_date(uint32_t epoch, pager_date_t *d)
{
	uint32_t days = epoch / 86400u, s = epoch % 86400u, n;

	d->hour = (uint8_t)(s / 3600u);
	d->min = (uint8_t)(s / 60u % 60u);
	d->sec = (uint8_t)(s % 60u);
	d->year = 1970;
	while (days >= (n = leap(d->year) ? 366u : 365u)) {
		days -= n;
		d->year++;
	}
	d->month = 1;
	while (days >= (n = month_days(d->year, d->month))) {
		days -= n;
		d->month++;
	}
	d->day = (uint8_t)(days + 1u);
}

// ── The clock ──
// The digit pairs of t in the order of fields: 'y' year, 'M' month, 'd' day, 'H' hour, 'm' minute, 's' second; a space
// stands for itself
static bool read_time(const char *t, const char *fields, pager_date_t *d)
{
	memset(d, 0, sizeof *d);
	for (; *fields; fields++) {
		if (*fields == ' ') {
			if (*t++ != ' ')
				return false;
			continue;
		}
		if (t[0] < '0' || t[0] > '9' || t[1] < '0' || t[1] > '9')
			return false;
		uint8_t v = (uint8_t)((t[0] - '0') * 10 + t[1] - '0');
		t += 2;
		switch (*fields) {
		case 'y': d->year = (uint16_t)(2000u + v); break;
		case 'M': d->month = v; break;
		case 'd': d->day = v; break;
		case 'H': d->hour = v; break;
		case 'm': d->min = v; break;
		default: d->sec = v; break;
		}
	}
	return d->year >= 2024 && d->month >= 1 && d->month <= 12 && d->day >= 1 &&
	       d->day <= month_days(d->year, d->month) && d->hour < 24 && d->min < 60 && d->sec < 60;
}

static bool take_time(pager_t *p, const pocsag_page_t *g, uint32_t now_ms)
{
	bool local = g->ric == RIC_XTIME_LOCAL || g->ric == RIC_ALPHA_LOCAL;
	bool got;
	pager_date_t d;

	switch (g->ric) {
	case RIC_TIME_UTC:
		got = read_time(g->text, "Hms   dMy", &d);
		break;
	case RIC_XTIME_UTC:
	case RIC_XTIME_LOCAL:
		got = strncmp(g->text, "XTIME=", 6) == 0 && read_time(g->text + 6, "HmdMy", &d);
		break;
	case RIC_ALPHA_UTC:
	case RIC_ALPHA_LOCAL:
		got = g->len >= 26 && g->text[0] == 'Y' && read_time(g->text + 14, "yMdHms", &d);
		break;
	default:
		return false;
	}
	if (got && !g->errors) {
		pager_clock_t *c = local ? &p->local : &p->utc;
		c->s = pager_epoch(&d);
		c->ms = now_ms;
		c->set = true;
	}
	return true;
}

// ── Text ──
// The network's 7-bit alphabet is the German one of ISO 646, to Latin-1. down: 1 was added to every character
static void read_text(char *out, size_t cap, const char *t, uint8_t down)
{
	static const char from[] = "@[\\]{|}~", to[] = "\xDF\xC4\xD6\xDC\xE4\xF6\xFC\xDF";
	size_t n = 0;

	for (; *t && n + 1u < cap; t++) {
		char c = (char)(*t - down);
		const char *f = c > 0x20 ? strchr(from, c) : NULL;
		out[n++] = f != NULL ? to[f - from] : (uint8_t)c < 0x20 || c == 0x7F ? ' ' : c;
	}
	out[n] = 0;
}

static void take_label(pager_t *p, const pocsag_page_t *g)
{
	if (g->errors || g->len < 4 || g->text[0] != '1' || g->text[1] < 0x20)
		return;
	uint8_t rubric = (uint8_t)(g->text[1] - 0x1F), i = 0;

	while (i < PAGER_RUBRICS && p->label[i].rubric != rubric)
		i++;
	if (i == PAGER_RUBRICS) {
		i = p->next_label;
		p->next_label = (uint8_t)((i + 1u) % PAGER_RUBRICS);
	}
	p->label[i].rubric = rubric;
	read_text(p->label[i].name, sizeof p->label[i].name, g->text + 3, 1);
}

// Room for the newest at the front of a list; the one at `at` (n: none) or the oldest gives way
static pager_item_t *front(pager_item_t *list, uint8_t *n, uint8_t max, uint8_t at)
{
	if (at == *n && *n < max)
		(*n)++;
	else if (at == *n)
		at--;
	memmove(&list[1], &list[0], at * sizeof list[0]);
	memset(&list[0], 0, sizeof list[0]);
	return &list[0];
}

static int take_news(pager_t *p, const pocsag_page_t *g, uint32_t now_ms)
{
	uint8_t i = 0;

	if (!p->cfg.news || g->len < 3 || g->text[0] < 0x20 || g->text[1] < 0x20)
		return PAGER_NOTHING;
	uint8_t rubric = (uint8_t)(g->text[0] - 0x1F), slot = (uint8_t)(g->text[1] - 0x20);

	while (i < p->nnews && (p->news[i].rubric != rubric || p->news[i].slot != slot))
		i++;
	if (i < p->nnews && g->errors)
		return PAGER_NOTHING;		// the network repeats its news: a whole one isn't given up for one with gaps
	pager_item_t *it = front(p->news, &p->nnews, PAGER_NEWS, i);
	it->ms = now_ms;
	it->ric = g->ric;
	it->rubric = rubric;
	it->slot = slot;
	it->errors = g->errors;
	read_text(it->text, sizeof it->text, g->text + 2, 1);
	return PAGER_SHOWN;
}

int pager_take(pager_t *p, const pocsag_page_t *g, uint32_t now_ms)
{
	bool mine = false;
	char text[POCSAG_TEXT_MAX + 1];

	if (g->len == 0)
		return PAGER_NOTHING;		// tone only
	for (uint8_t i = 0; i < PAGER_RICS; i++)
		mine = mine || (p->cfg.ric[i] != 0 && p->cfg.ric[i] == g->ric);
	if (!mine) {
		if (take_time(p, g, now_ms))
			return PAGER_NOTHING;
		if (g->ric == RIC_RUBRIC) {
			take_label(p, g);
			return PAGER_NOTHING;
		}
		if (g->ric == RIC_NEWS)
			return take_news(p, g, now_ms);
		if (!p->cfg.all)
			return PAGER_NOTHING;
	}
	if (g->type == POCSAG_NUMERIC)
		strcpy(text, g->text);
	else
		read_text(text, sizeof text, g->text, 0);
	for (uint8_t i = 0; i < p->nmsg; i++) {
		pager_item_t *it = &p->msg[i];
		if (it->ric == g->ric && now_ms - it->ms < PAGER_REPEAT_MS && strcmp(it->text, text) == 0)
			return PAGER_NOTHING;
	}
	// Others' pages never push out the user's own while one of theirs can go
	uint8_t at = p->nmsg;
	if (!mine && p->nmsg == PAGER_MSGS) {
		at = PAGER_MSGS - 1u;
		while (at > 0 && p->msg[at].mine)
			at--;
		if (p->msg[at].mine)
			return PAGER_NOTHING;
	}
	pager_item_t *it = front(p->msg, &p->nmsg, PAGER_MSGS, at);
	it->ms = now_ms;
	it->ric = g->ric;
	it->mine = mine;
	it->errors = g->errors;
	strcpy(it->text, text);
	return mine ? PAGER_ALERT : PAGER_SHOWN;
}

uint8_t pager_count(const pager_t *p) { return (uint8_t)(p->nmsg + p->nnews); }

const pager_item_t *pager_item(const pager_t *p, uint8_t i)
{
	return i < p->nmsg ? &p->msg[i] : i < pager_count(p) ? &p->news[i - p->nmsg] : NULL;
}

const char *pager_label(const pager_t *p, uint8_t rubric)
{
	for (uint8_t i = 0; rubric != 0 && i < PAGER_RUBRICS; i++)
		if (p->label[i].rubric == rubric)
			return p->label[i].name;
	return "";
}
