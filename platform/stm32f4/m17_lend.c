// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// What this platform lends M17 while it runs (radio_m17.h): the stub entry's staging buffer, idle until a host loads a
// stub, and the DMR codec's state block in CCM, idle with the DMR stack stopped. Codec2 keeps part of its state there.
#include "config.h"
#if CONFIG_M17	// the whole file
#include <string.h>
#include "board.h"
#include "platform.h"
#include "radio/radio_m17.h"

void radio_m17_lend(m17_voice_region_t out[M17_VOICE_REGIONS])
{
	memset(out, 0, M17_VOICE_REGIONS * sizeof(*out));
#if CONFIG_STUB_ENTRY
	uint32_t n = 0;

	out[0].base = stm32_stub_stage_lend(&n);
	out[0].size = n;
#endif
#if CONFIG_DMR
	if (board.vocoder != NULL && board.vocoder->lend != NULL) {
		size_t len = 0;

		out[1].base = board.vocoder->lend(&len);
		out[1].size = out[1].base != NULL ? len : 0;
	}
#endif
}

void radio_m17_unlend(void)
{
#if CONFIG_STUB_ENTRY
	stm32_stub_stage_return();
#endif
}

#endif	// CONFIG_M17
