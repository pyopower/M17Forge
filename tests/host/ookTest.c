// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// OOK remote control codes (core/ook/ook.c): the chips of each protocol, the record's round trip
#include <stdio.h>
#include <string.h>
#include "ook/ook.h"
#include "ook/ook_timer.h"

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
	printf(__VA_ARGS__); printf("\n"); } } while (0)

static void chips_str(const uint8_t *c, uint16_t n, char *s)
{
	for (uint16_t i = 0; i < n; i++)
		s[i] = (c[i >> 3] >> (7 - (i & 7))) & 1 ? '1' : '0';
	s[n] = 0;
}

int main(void)
{
	ook_mem_t m;
	uint8_t c[OOK_CHIPS_MAX / 8];
	char s[OOK_CHIPS_MAX + 1], want[OOK_CHIPS_MAX + 1];
	uint16_t n;

	// EV1527: 24 bits, 1 -> 1110, 0 -> 1000, sync 1 + 31 zeros
	ook_mem_default(&m, 433920000);
	m.code = 0xA5A5A6;
	n = ook_chips(&m, c);
	chips_str(c, n, s);
	want[0] = 0;
	for (int i = 23; i >= 0; i--)
		strcat(want, (m.code >> i) & 1 ? "1110" : "1000");
	strcat(want, "1"); for (int i = 0; i < 31; i++) strcat(want, "0");
	CHECK(n == 128 && !strcmp(s, want), "EV1527 chips %u\n%s\n%s", n, s, want);
	CHECK(ook_frame_us(&m) == 128u * 350u, "EV1527 frame %u us", (unsigned)ook_frame_us(&m));

	// PT2262: 12 trits 0 1 F ...: 0 -> 10001000, 1 -> 11101110, F -> 10001110
	ook_mem_default(&m, 433920000);
	m.proto = OOK_PT2262;
	ook_mem_valid(&m);
	const uint8_t trits[12] = { 0, 1, 2, 2, 0, 1, 1, 0, 2, 2, 2, 1 };
	for (uint8_t i = 0; i < 12; i++)
		ook_set_symbol(&m, i, trits[i]);
	for (uint8_t i = 0; i < 12; i++)
		CHECK(ook_symbol(&m, i) == trits[i], "PT2262 trit %u", i);
	n = ook_chips(&m, c);
	chips_str(c, n, s);
	want[0] = 0;
	for (int i = 0; i < 12; i++)
		strcat(want, trits[i] == 0 ? "10001000" : trits[i] == 1 ? "11101110" : "10001110");
	strcat(want, "1"); for (int i = 0; i < 31; i++) strcat(want, "0");
	CHECK(n == 128 && !strcmp(s, want), "PT2262 chips %u\n%s\n%s", n, s, want);

	// Binary: 32 bits is the longest frame; 40 is cut to 32, 0 raised to 1; a code past its width is cut
	ook_mem_default(&m, 433920000);
	m.proto = OOK_BINARY;
	m.nbits = 32;
	m.code = 0xFFFFFFFFu;
	n = ook_chips(&m, c);
	CHECK(n == OOK_CHIPS_MAX, "binary 32: %u chips", n);
	m.nbits = 40;
	ook_mem_valid(&m);
	CHECK(m.nbits == 32, "binary 40 -> %u", m.nbits);
	m.nbits = 5;
	m.code = 0xFF;
	ook_mem_valid(&m);
	CHECK(m.code == 0x1F, "binary 5 bits: code %X", (unsigned)m.code);
	ook_set_symbol(&m, 0, 0);
	CHECK(m.code == 0x0F && ook_symbol(&m, 0) == 0 && ook_symbol(&m, 4) == 1, "binary first bit: %X", (unsigned)m.code);
	m.te_us = 5;
	ook_mem_valid(&m);
	CHECK(m.te_us == OOK_TE_MIN_US, "te raised to %u", m.te_us);
	m.hz = 0;
	CHECK(ook_chips(&m, c) == 0, "no frequency, no chips");

	// The record: a round trip, a short name, a record too short
	ook_mem_t a, b;
	uint8_t rec[OOK_REC_MAX];
	ook_mem_default(&a, 433920000);
	a.proto = OOK_BINARY; a.nbits = 18; a.code = 0x2ABCD; a.te_us = 420;
	strcpy(a.name, "GARAJE");
	uint8_t len = ook_rec_encode(&a, rec);
	CHECK(len == OOK_REC_HEAD + 6 && ook_rec_decode(rec, len, &b) && !memcmp(&a, &b, sizeof a),
	      "record round trip (len %u) %s %u %X", len, b.name, b.nbits, (unsigned)b.code);
	strcpy(a.name, "12345678");
	len = ook_rec_encode(&a, rec);
	CHECK(ook_rec_decode(rec, len, &b) && !strcmp(b.name, "12345678"), "full name: %s", b.name);
	CHECK(!ook_rec_decode(rec, OOK_REC_HEAD - 1, &b), "short record refused");

	// Timers: 1798286400 is Saturday 2026-12-26 12:00
	uint32_t sat = 1798286400u / 60u, last = 0;
	CHECK(ook_timer_due(ook_timer(720, OOK_DAYS_ALL, 0), sat) && ook_timer_due(ook_timer(720, OOK_DAYS_ONCE, 3), sat), "due");
	CHECK(!ook_timer_due(ook_timer(720, OOK_DAYS_OFF, 0), sat) && !ook_timer_due(ook_timer(721, OOK_DAYS_ALL, 0), sat), "not due");
	CHECK(!ook_timer_due(ook_timer(720, OOK_DAYS_WORK, 0), sat) && ook_timer_due(ook_timer(720, OOK_DAYS_WEEKEND, 0), sat + 1440u) &&
	      ook_timer_due(ook_timer(720, OOK_DAYS_WORK, 0), sat + 2880u), "Saturday, Sunday, Monday");
	CHECK(!ook_timer_due(0, sat - 720u), "an empty record sends nothing at midnight");
	ook_timer_t t = ook_timer(1439, OOK_DAYS_WEEKEND, 3);
	CHECK(ook_timer_min(t) == 1439 && ook_timer_days(t) == OOK_DAYS_WEEKEND && ook_timer_len(t) == 3, "fields");
	CHECK(ook_timer_from(&last, sat) == sat + 1u, "just on: this minute isn't sent over again");
	CHECK(ook_timer_from(&last, sat) == sat + 1u, "the same minute");
	CHECK(ook_timer_from(&last, sat + 3u) == sat + 1u && last == sat + 3u, "minutes missed are looked at");
	CHECK(ook_timer_from(&last, sat + 2u) == sat + 3u && last == sat + 3u, "a step back repeats nothing");
	CHECK(ook_timer_from(&last, sat + 500u) == sat + 500u, "a jump: only the minute it is");
	CHECK(ook_timer_from(&last, sat) == sat && last == sat, "a jump back");

	printf("ookTest: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
