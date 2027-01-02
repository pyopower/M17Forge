// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The TETRA group list on a simulated NOR flash: kept, renamed, deleted, full, and cut anywhere
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/app_store.h"
#include "board.h"
#include "sim/sim_flash.h"
#include "storage/storage.h"
#include "tetra/tetra_book.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

void storage_lock(void) { }
void storage_unlock(void) { }
void storage_quick_lock(void) { }
void storage_quick_unlock(void) { }

#define APPS	0x10000u
#define SIZE	(APPS + APP_STORE_AREA)
static band_t band = { .lo_hz = 10000000u, .hi_hz = 999999999u, .tx = true };
static const hal_flash_map_t map = { .settings_addr = 0x1000u, .settings_size = 0x2000u, .journal_addr = 0x3000u, .openfw_eeprom = 0,
	.openfw_flash = 0x8000u, .openfw_end = 0x10000u, .apps_addr = APPS, .apps_size = APP_STORE_AREA };
static const hal_flash_map_t bare = { .settings_addr = 0x1000u, .settings_size = 0x2000u, .journal_addr = 0x3000u, .openfw_eeprom = 0,
	.openfw_flash = 0x8000u, .openfw_end = 0x10000u };
const board_t board = { .name = "book-test", .bands = &band, .band_count = 1u, .flash = &sim_flash };

#define NET	TETRA_BOOK_NET(999, 12)
#define OTHER	TETRA_BOOK_NET(999, 40)

static void fresh(const hal_flash_map_t *m)
{
	sim_flash_create(SIZE, m);
	CHECK(storage_init());
}

// The bytes site/tests/radio-files.test.mjs has of the same group: the site writes the list too
static void testBytes(void)
{
	static const char want[] = "5447424b01000000feffffffffffffffffffffffbd0200ff0f67e1244d6f756e7461696e00000000";
	uint8_t d[40];
	char hex[2 * sizeof d + 1];

	fresh(&map);
	CHECK(tetra_book_open() && tetra_book_put(701, TETRA_BOOK_NET(901, 9999), "Mountain") == TETRA_BOOK_OK);
	CHECK(sim_flash.read(APPS + APP_BOOK_AT, d, sizeof d));
	for (unsigned i = 0; i < sizeof d; i++)
		sprintf(hex + 2 * i, "%02x", d[i]);
	CHECK(strcmp(hex, want) == 0);
	sim_flash_free();
}

static void testBasic(void)
{
	tetra_book_t b;
	uint32_t skip[] = { 102, 555 };
	uint16_t where[2];

	fresh(&map);
	CHECK(tetra_book_open());
	CHECK(tetra_book_show(0, NULL, NULL, 0) == 0 && !tetra_book_get(0, &b) && !tetra_book_remove(5, 0));
	CHECK(tetra_book_put(101, NET, NULL) == TETRA_BOOK_OK);
	CHECK(tetra_book_put(102, NET, "Fire") == TETRA_BOOK_OK);
	CHECK(tetra_book_put(102, OTHER, "Bus") == TETRA_BOOK_OK);	// the same number on another network
	CHECK(tetra_book_put(103, 0, NULL) == TETRA_BOOK_OK);
	CHECK(tetra_book_put(0, NET, NULL) == TETRA_BOOK_FAILED && tetra_book_put(0xFFFFFF, NET, NULL) == TETRA_BOOK_FAILED);
	uint32_t u = sim_flash_units();
	CHECK(tetra_book_put(102, NET, NULL) == TETRA_BOOK_OK && tetra_book_put(103, NET, NULL) == TETRA_BOOK_OK);
	CHECK(sim_flash_units() == u);			// heard again: nothing is written
	for (int again = 0; again < 2; again++) {
		CHECK(tetra_book_show(NET, NULL, NULL, 0) == 3);
		CHECK(tetra_book_get(0, &b) && b.ssi == 103 && b.net == 0);
		CHECK(tetra_book_get(1, &b) && b.ssi == 102 && strcmp(b.name, "Fire") == 0);
		CHECK(tetra_book_get(2, &b) && b.ssi == 101 && !b.name[0]);
		CHECK(!tetra_book_get(3, &b) && tetra_book_get(1, &b) && b.ssi == 102);	// back up too
		CHECK(tetra_book_show(NET, skip, where, 2) == 2 && tetra_book_get(0, &b) && b.ssi == 103);
		CHECK(!where[1] && tetra_book_at(where[0], &b) && strcmp(b.name, "Fire") == 0 && !tetra_book_at(0, &b) && !tetra_book_at(999, &b));
		CHECK(tetra_book_show(OTHER, NULL, NULL, 0) == 2 && tetra_book_show(0, NULL, NULL, 0) == 4);
		CHECK(tetra_book_find(102, OTHER, &b) && strcmp(b.name, "Bus") == 0);
		CHECK(tetra_book_open());		// after a restart the same
	}
	CHECK(tetra_book_put(102, NET, "Twelve chars and more") == TETRA_BOOK_OK);
	CHECK(tetra_book_find(102, NET, &b) && strcmp(b.name, "Twelve chars") == 0);
	CHECK(tetra_book_put(102, NET, "") == TETRA_BOOK_OK && tetra_book_find(102, NET, &b) && !b.name[0]);
	CHECK(tetra_book_remove(102, NET) && !tetra_book_find(102, NET, &b) && tetra_book_find(102, OTHER, &b));
	CHECK(tetra_book_clear(NET));
	CHECK(tetra_book_open() && tetra_book_show(0, NULL, NULL, 0) == 1 && tetra_book_get(0, &b) && b.net == OTHER);
	CHECK(sim_flash_violations() == 0);
	sim_flash_free();
	fresh(&bare);					// a radio without the area
	CHECK(!tetra_book_open() && tetra_book_put(1, 0, NULL) == TETRA_BOOK_FAILED && tetra_book_show(0, NULL, NULL, 0) == 0);
	CHECK(!tetra_book_clear(0) && !tetra_book_remove(1, 0) && !tetra_book_find(1, 0, &(tetra_book_t){ 0 }));
	sim_flash_free();
}

static void testFull(void)
{
	tetra_book_t b;
	char n[13];

	fresh(&map);
	CHECK(tetra_book_open());
	for (uint32_t i = 1; i <= TETRA_BOOK_MAX; i++)
		CHECK(tetra_book_put(i, NET, NULL) == TETRA_BOOK_OK);
	CHECK(tetra_book_put(9999, NET, NULL) == TETRA_BOOK_FULL);
	for (unsigned k = 0; k < 2000; k++) {		// names changed again and again: through several halves
		snprintf(n, sizeof n, "n%u", k);
		CHECK(tetra_book_put(k % TETRA_BOOK_MAX + 1u, NET, n) == TETRA_BOOK_OK);
	}
	CHECK(tetra_book_show(NET, NULL, NULL, 0) == TETRA_BOOK_MAX);
	CHECK(tetra_book_find(2000 % TETRA_BOOK_MAX, NET, &b) && strcmp(b.name, "n1999") == 0);
	CHECK(tetra_book_remove(7, NET) && tetra_book_put(9999, NET, NULL) == TETRA_BOOK_OK);
	CHECK(tetra_book_open() && tetra_book_show(NET, NULL, NULL, 0) == TETRA_BOOK_MAX && !tetra_book_find(7, NET, &b));
	CHECK(sim_flash_violations() == 0);
	sim_flash_free();
}

// A power cut at every point of a put, a rename, a delete and the change of half: nothing else is lost
static void testCut(void)
{
	tetra_book_t b;
	unsigned cuts = 0;

	for (int what = 0; what < 4; what++)
		for (uint32_t u = 1; ; u += what == 3 ? 37 : 1) {
			fresh(&map);
			CHECK(tetra_book_open());
			for (uint32_t i = 1; i <= 30; i++)
				(void)tetra_book_put(i, NET, "keep");
			for (unsigned k = 0; what == 3 && k < 378; k++) {	// its half is full now
				char n[13];
				snprintf(n, sizeof n, "k%u", k);
				(void)tetra_book_put(30, NET, n);
			}
			sim_flash_cut_after(u);
			if (what == 0 || what == 3)
				(void)tetra_book_put(77, NET, "new");
			else if (what == 1)
				(void)tetra_book_put(5, NET, "other");
			else
				(void)tetra_book_remove(5, NET);
			bool cut = sim_flash_is_cut();
			sim_flash_power_on();
			CHECK(tetra_book_open());
			for (uint32_t i = 1; i < 30; i++) {
				if (i == 5 && what == 2)
					continue;
				CHECK(tetra_book_find(i, NET, &b) && (strcmp(b.name, "keep") == 0 || (i == 5 && strcmp(b.name, "other") == 0)));
			}
			CHECK(tetra_book_find(30, NET, &b));
			CHECK(tetra_book_put(78, NET, NULL) == TETRA_BOOK_OK && tetra_book_find(78, NET, &b));
			CHECK(tetra_book_remove(5, NET) || what == 2);
			CHECK(!tetra_book_find(5, NET, &b));
			CHECK(sim_flash_violations() == 0);
			sim_flash_free();
			cuts += cut;
			if (!cut)
				break;
		}
	printf("  %u cuts\n", cuts);
}

int main(void)
{
	testBytes();
	testBasic();
	testFull();
	testCut();
	printf("# tetraBookTest %s (%d checks, %d failures)\n", failures ? "FAILED" : "PASSED", checks, failures);
	return failures != 0;
}
