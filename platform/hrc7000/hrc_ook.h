// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// OOK remote controls (hal_radio_t.ook_start, docs/spec/ook.md) on the HR_C7000: a frame's chips stepped from a timer
// interrupt. The board gives the switch that keys its carrier.
#ifndef HRC_OOK_H
#define HRC_OOK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	void (*key)(bool on);	// the carrier, from the interrupt
	uint16_t fall_us;	// how much later the carrier falls than it rises: a pulse ends this much early
} hrc_ook_board_t;

// The frame over and over until hrc_ook_stop, the caller transmitting its carrier. False: bad arguments
bool hrc_ook_start(const hrc_ook_board_t *b, const uint8_t *chips, uint16_t nchips, uint16_t te_us);
// The carrier back on, if a frame ran
void hrc_ook_stop(void);
bool hrc_ook_running(void);

#endif
