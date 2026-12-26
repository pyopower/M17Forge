// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// OOK remote controls on the HR_C7000 (platform/hrc7000/hrc_ook.c) against a simulated timer: every edge of the
// carrier at its chip's time, whatever the interrupt's delay, and the carrier's state at the end
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../platform/hrc7000/hrc_ook.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// platform.h's part that hrc_ook.c uses
#define PLATFORM_HRC7000_H
#define TIMER_AFSK	4
#define IRQ_TIMER4	4
static uint32_t cyc = 0xFFFF0000u;	// wraps during the test
static uint32_t due_us;
static bool armed;
static void (*handler)(void);
static uint32_t hrc_cycles(void) { return cyc; }
static void hrc_timer_oneshot(uint8_t n, uint32_t us) { (void)n; due_us = us; armed = true; }
static void hrc_timer_stop(uint8_t n) { (void)n; armed = false; }
static void hrc_timer_ack(uint8_t n) { (void)n; }
static void hrc_irq_register(uint8_t n, void (*fn)(void)) { (void)n; handler = fn; }
static void hrc_irq_enable(uint8_t n, bool on) { (void)n; (void)on; }
static uint32_t hrc_irq_save(void) { return 0; }
static void hrc_irq_restore(uint32_t s) { (void)s; }
#include "../../platform/hrc7000/hrc_ook.c"

static uint64_t now_cyc;
static bool level;
static uint32_t nedge;
static struct { uint64_t us; bool on; } edge[64];

static void key(bool on)
{
	if (nedge < 64u && (nedge == 0u || on != level)) {
		edge[nedge].us = now_cyc / 84u;
		edge[nedge++].on = on;
	}
	level = on;
}

static void run(uint32_t late_us)	// one interrupt, up to late_us late
{
	uint32_t us = due_us + (late_us ? (uint32_t)rand() % (late_us + 1u) : 0u);

	now_cyc += (uint64_t)us * 84u;
	cyc += us * 84u;
	handler();
}

static void timing(uint16_t fall, uint32_t late, int tol)
{
	// EV1527's 1, 0 and sync: 1110 1000 1 and 31 off
	static const uint8_t f[] = { 0xE8, 0x80, 0, 0, 0 };
	static const uint16_t at[] = { 0, 3, 4, 5, 8, 9 };
	const hrc_ook_board_t b = { key, fall };

	nedge = 0;
	level = false;
	now_cyc = 0;
	CHECK(hrc_ook_start(&b, f, 40, 350));
	CHECK(hrc_ook_running());
	CHECK(!hrc_ook_start(&b, f, 40, 350));
	while (nedge < 60u && armed)
		run(late);
	CHECK(nedge == 60u);
	for (uint32_t i = 0; i < nedge; i++) {
		int64_t want = (int64_t)((i / 6u) * 40u + at[i % 6u]) * 350 - ((i & 1u) ? fall : 0);
		int64_t d = (int64_t)edge[i].us - want;
		CHECK(edge[i].on == !(i & 1u));
		CHECK(d >= -1 && d <= tol);
	}
	hrc_ook_stop();
	CHECK(level && !armed && !hrc_ook_running());
	bool was = level;
	handler();				// an interrupt already on its way: nothing
	CHECK(level == was && !armed);
}

int main(void)
{
	const hrc_ook_board_t b = { key, 0 };
	static const uint8_t none[20] = { 0 }, all[20] = { 0xFF, 0xFF }, mix[21] = { 0xAA };

	timing(0, 0, 1);
	timing(45, 0, 1);
	timing(45, 30, 31);			// late interrupts don't add up

	CHECK(!hrc_ook_start(&b, none, 16, 350));
	CHECK(!hrc_ook_start(&b, all, 16, 350));
	CHECK(!hrc_ook_start(&b, mix, 161, 350));
	CHECK(!hrc_ook_start(&b, mix, 1, 350));
	CHECK(!hrc_ook_start(&b, mix, 8, 20));

	// The backstop: the carrier off and staying off until the stop
	now_cyc = 0;
	CHECK(hrc_ook_start(&b, mix, 8, 2000));
	while (armed)
		run(0);
	CHECK(!level && now_cyc / 84u <= 10500000u && now_cyc / 84u > 10400000u);
	hrc_ook_stop();
	CHECK(level);

	printf("hrc7000OokTest: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
