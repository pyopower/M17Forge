// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// A pager on a POCSAG network (docs/spec/pocsag.md 7): which of the pages heard are for its user, the news of the
// network's rubrics and its clock, in the formats DAPNET, the amateur paging network, sends (those of the Skyper, the
// Swissphone and the AlphaPoc pagers). Pure: one task gives it pages, times come in as arguments.
#ifndef RFOUNDRY_PAGER_H
#define RFOUNDRY_PAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "pocsag.h"

#define PAGER_DEFAULT_HZ	439987500u	// DAPNET's frequency
#define PAGER_RICS		3u
#define PAGER_MSGS		6u		// pages kept, the oldest gives way
#define PAGER_NEWS		6u		// news kept
#define PAGER_RUBRICS		12u		// rubric names kept
#define PAGER_LABEL_MAX		11u
#define PAGER_REPEAT_MS		120000u		// the same page again so soon is another transmitter's copy

typedef struct {
	uint32_t ric[PAGER_RICS];	// the user's own, 0 none
	bool all;			// everyone's pages are shown too
	bool news;
} pager_cfg_t;

typedef struct {
	uint32_t ms;		// when it was heard
	uint32_t ric;
	bool mine;
	uint8_t rubric, slot;	// news: whose, and its place there; rubric 0: a page
	bool errors;
	char text[POCSAG_TEXT_MAX + 1];
} pager_item_t;

// The network's clock: seconds since 1970, and the time it was heard at
typedef struct {
	uint32_t s, ms;
	bool set;
} pager_clock_t;

typedef struct {
	pager_cfg_t cfg;
	pager_item_t msg[PAGER_MSGS], news[PAGER_NEWS];		// newest first
	uint8_t nmsg, nnews;
	struct {
		uint8_t rubric;
		char name[PAGER_LABEL_MAX + 1];
	} label[PAGER_RUBRICS];
	uint8_t next_label;
	pager_clock_t utc, local;	// local: the network's own, Central European time on DAPNET
} pager_t;

enum { PAGER_NOTHING, PAGER_SHOWN, PAGER_ALERT };	// ALERT: a new page for one of the user's RICs

int pager_take(pager_t *p, const pocsag_page_t *page, uint32_t now_ms);
uint8_t pager_count(const pager_t *p);
const pager_item_t *pager_item(const pager_t *p, uint8_t i);	// the pages, then the news; NULL past them
const char *pager_label(const pager_t *p, uint8_t rubric);	// "" while its name wasn't heard

typedef struct {
	uint16_t year;
	uint8_t month, day, hour, min, sec;
} pager_date_t;
uint32_t pager_epoch(const pager_date_t *d);
void pager_date(uint32_t epoch, pager_date_t *d);

#endif
