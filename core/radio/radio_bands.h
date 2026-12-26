// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Which mode a frequency takes: the one rule the radio core and the channel editor share
// (docs/spec/airband-and-broadcast.md 2, docs/spec/ui.md 2.1). Pure, the board descriptor aside.
#ifndef RADIO_BANDS_H
#define RADIO_BANDS_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "radio/radio_am.h"
#include "radio/radio_bcast.h"

// Listen-only bands (channels must be RX-only): air band (on a radio with AM RX) and the broadcast receiver's range
static inline bool radio_listen_band(uint32_t hz)
{
#if CONFIG_AM_RX
	if (radio_am_tx_refused(hz))
		return true;
#endif
#if CONFIG_BCAST_FM
	if (radio_bcast_band(hz))
		return true;
#endif
	(void)hz;
	return false;
}

// An FM channel or VFO on hz can be received another way here (channel_t.alt_rx): narrow FM in the broadcast band, on
// the channel receiver, and AM elsewhere. The air band has only AM
static inline bool radio_alt_rx(uint32_t hz)
{
	if (!CONFIG_AM_RX && !CONFIG_BCAST_FM)
		return false;
	return radio_bcast_band(hz) || (radio_am_capable() && !radio_am_band(hz));
}

// The name of that other way
static inline const char *radio_alt_name(uint32_t hz)
{
	return radio_bcast_band(hz) ? "NFM" : "AM";
}

// What an FM channel is received in, a name never translated
static inline const char *radio_fm_name(const channel_t *ch)
{
	return radio_am_channel(ch) ? "AM" : ch->alt_rx && radio_bcast_band(ch->rx_hz) ? "NFM" : "FM";
}

// Two frequencies whose FM channels are received alike: alt_rx means the same on both
static inline bool radio_same_rx(uint32_t a, uint32_t b)
{
	return radio_bcast_band(a) == radio_bcast_band(b) && radio_am_tx_refused(a) == radio_am_tx_refused(b);
}

#endif
