// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// OOK remote controls on the HR_C7000 (hrc_ook.h), on the AFSK prompts' timer: neither runs while the other transmits
#include "config.h"
#if CONFIG_OOK
#include <string.h>
#include "platform.h"
#include "hrc_ook.h"

#define CHIP_BYTES	20u
#define CYC_US		84u			// hrc_cycles
#define HW_MAX_US	10500000u		// a backstop under the radio core's OOK_TX_MAX_MS: the carrier off, even if it hangs

static struct {
	const hrc_ook_board_t *b;
	uint32_t due;				// the next change, in cycles: a late interrupt doesn't move the ones after it
	uint32_t left_us;
	uint16_t n, te, i;
	uint8_t chips[CHIP_BYTES];
	volatile bool on;
} ook;

static bool chip(uint16_t i) { return ((ook.chips[i >> 3] >> (7u - (i & 7u))) & 1u) != 0u; }

// The carrier as chip i says, held over the chips after it that say the same; the timer to the next change
static void step(void)
{
	bool on = chip(ook.i);
	uint32_t us = 0;

	ook.b->key(on);
	do {
		us += ook.te;
		if (++ook.i == ook.n)
			ook.i = 0;
	} while (chip(ook.i) == on);
	us = on ? us - ook.b->fall_us : us + ook.b->fall_us;
	if (ook.left_us < us) {
		ook.b->key(false);		// sent for too long: off until hrc_ook_stop
		return;
	}
	ook.left_us -= us;
	ook.due += us * CYC_US;
	int32_t wait = (int32_t)(ook.due - hrc_cycles()) / (int32_t)CYC_US;
	hrc_timer_oneshot(TIMER_AFSK, wait > 1 ? (uint32_t)wait : 1u);
}

static void tick(void)
{
	hrc_timer_ack(TIMER_AFSK);
	hrc_timer_stop(TIMER_AFSK);
	if (ook.on)
		step();
}

bool hrc_ook_start(const hrc_ook_board_t *b, const uint8_t *chips, uint16_t nchips, uint16_t te_us)
{
	bool one = false, zero = false;

	if (ook.on || nchips < 2u || nchips > 8u * CHIP_BYTES || te_us < 2u * b->fall_us || te_us < 50u)
		return false;
	memcpy(ook.chips, chips, (nchips + 7u) / 8u);
	for (uint16_t i = 0; i < nchips; i++) {
		one = one || chip(i);
		zero = zero || !chip(i);
	}
	if (!one || !zero)
		return false;			// nothing to key: step would look for a change for ever
	ook.b = b;
	ook.n = nchips;
	ook.te = te_us;
	ook.i = 0;
	ook.left_us = HW_MAX_US;
	hrc_irq_register(IRQ_TIMER4, tick);
	hrc_irq_enable(IRQ_TIMER4, true);
	ook.due = hrc_cycles();
	ook.on = true;
	step();
	return true;
}

void hrc_ook_stop(void)
{
	if (!ook.on)
		return;
	uint32_t s = hrc_irq_save();
	ook.on = false;
	hrc_timer_stop(TIMER_AFSK);
	hrc_irq_restore(s);
	ook.b->key(true);
}

bool hrc_ook_running(void) { return ook.on; }
#endif
