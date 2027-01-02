// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// What the tools keep in the data flash (docs/spec/apps.md 5), at the end of the apps' area: a computer reads it over the
// fast codeplug protocol (site/static/js/radio-files.js). Offsets from the area's start
#ifndef APP_STORE_H
#define APP_STORE_H

#include <stdint.h>

#define APP_STORE_AREA	0x70000u	// the least an area with it has
#define APP_ROOM	0x20000u	// the tools themselves (tools/apps.py)
#define APP_PICS_AT	0x20000u	// SSTV pictures, a slot each, the oldest written over
#define APP_PIC_SLOT	0x5000u
#define APP_PICS	12u
#define APP_BOOK_AT	0x5C000u	// TETRA's groups (core/tetra/tetra_book.c)
#define APP_BOOK_SIZE	0x4000u
#define APP_LOG_AT	0x60000u	// FT8's stations, a ring of records of 32 bytes
#define APP_LOG_SIZE	0x10000u

#define APP_PIC_MAGIC	0x43495037u	// "7PIC"

typedef struct {			// at the slot's start, written last; the picture follows: w * h, RGB332
	uint32_t magic, seq;
	uint32_t time;			// local, seconds since 1970; 0 not known
	uint32_t hz;
	uint16_t w, h, lines_done, lines;
	char mode[16];
	uint32_t crc;			// of the picture
	uint32_t spare[4];
	uint32_t head_crc;		// CRC-32 of the 60 bytes before
} app_pic_t;
_Static_assert(sizeof(app_pic_t) == 64, "a picture's header");

typedef struct {			// what is unknown stays erased, to be written when it is heard
	uint32_t seq;
	uint32_t time;			// as above
	uint32_t hz;
	char call[11];
	int8_t snr;			// dB in 2500 Hz
	uint32_t check;			// CRC-32 of the 24 bytes before
	char grid[4];			// later, perhaps
} app_log_t;
_Static_assert(sizeof(app_log_t) == 32, "a record");

#endif
