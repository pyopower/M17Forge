// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The TETRA groups the radio knows (docs/spec/tetra.md "The group list"): every one heard or typed, with its network and
// a name, in the data flash until the user deletes it. Which ones are marked is radio_tetra.c's.
// Flash work: from the housekeeping task, but for tetra_book_show and tetra_book_get, which only read
#ifndef TETRA_BOOK_H
#define TETRA_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#define TETRA_BOOK_MAX	256u
#define TETRA_BOOK_NAME	12u		// without the terminator
#define TETRA_BOOK_NET(mcc, mnc)	(((uint32_t)(mcc) & 0x3FFu) << 14 | ((uint32_t)(mnc) & 0x3FFFu))	// 0: not known

typedef struct {
	uint32_t ssi, net;
	char name[TETRA_BOOK_NAME + 1];
} tetra_book_t;

typedef enum { TETRA_BOOK_OK, TETRA_BOOK_FULL, TETRA_BOOK_FAILED } tetra_book_res_t;

bool tetra_book_open(void);		// at start-up, once the storage is ready, and when a host wrote it. False: this radio keeps none
// ssi on net is there from now on: one kept for no network counts as it. name NULL: as it was, or none
tetra_book_res_t tetra_book_put(uint32_t ssi, uint32_t net, const char *name);
bool tetra_book_remove(uint32_t ssi, uint32_t net);
bool tetra_book_clear(uint32_t net);	// those tetra_book_show(net) lists
uint32_t tetra_book_gen(void);		// changes with the list

// The list for the screen: net's groups and those of no network (net 0: all), without the n ones in skip, whose places
// go to where (for tetra_book_at, 0: not there). How many
uint16_t tetra_book_show(uint32_t net, const uint32_t *skip, uint16_t *where, uint8_t n);
bool tetra_book_get(uint16_t i, tetra_book_t *r);	// the i-th of them, the last one kept first
bool tetra_book_at(uint16_t place, tetra_book_t *r);	// good until the list changes
bool tetra_book_find(uint32_t ssi, uint32_t net, tetra_book_t *r);

#endif
