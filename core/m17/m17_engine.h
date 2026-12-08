// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// M17 stream voice on a channel (m17.h): receive and transmit on an air interface session (core/air/air_session.h),
// laid out as the NXDN engine (nxdn_engine.h). The radio core begins it on an M17 channel or VFO and ends it on
// leaving. Codec2 frames cross to and from the voice path through the caller's hooks, one 20 ms frame at a time.
//
// Receive: the framer finds the LSF (behind the preamble, or alone) and the stream frames; a call starts on an LSF
// whose CRC holds, or late, on the LSF the LICH chunks of six stream frames rebuild. Its voice is handed on once the
// call is known to be for us (the CAN, when one is set) and is not encrypted. It ends on the frame number's last bit,
// the EOT marker or the signal lost.
// Transmit: preamble, LSF, stream frames of two Codec2 frames each (silence where the encoder has none ready), the
// last one marked, then the EOT marker.
#ifndef RFOUNDRY_M17_ENGINE_H
#define RFOUNDRY_M17_ENGINE_H

#include "config.h"
#include "m17.h"
#include "../air/air_session.h"

#define M17_CAN_ANY		0xFF

typedef struct {
	// Receive, from the provider's task. start: a call we take began; voice: one Codec2 3200 frame (20 ms), bad when
	// the frame it came in was unreadable (the decoder conceals it); end: it is over
	void (*rx_start)(void *ctx);
	void (*rx_voice)(const uint8_t c2[M17_C2_BYTES], bool bad, void *ctx);
	void (*rx_end)(void *ctx);
	// Transmit, from the provider's task: the next Codec2 frame, false when none is ready. NULL: silence throughout
	bool (*tx_voice)(uint8_t c2[M17_C2_BYTES], void *ctx);
} m17_engine_hooks_t;

typedef struct {
	uint8_t src[6];		// ours, encoded (m17_callsign_encode)
	uint8_t dst[6];		// whom we call: a callsign, a reflector module's command, or broadcast
	uint8_t tx_can;		// 0-15
	uint8_t rx_can;		// M17_CAN_ANY: every call
	bool tx_inhibit;
} m17_engine_cfg_t;

typedef struct {
	bool rx_active;		// a call is being received (whether or not it is played)
	bool rx_played;
	bool rx_late;		// its LSF came from the LICH
	uint8_t rx_lsf[M17_LSF_BYTES];	// the call's LSF, once known (kept after it ends: the last call heard)
	bool rx_have_lsf;
	uint8_t tx;		// air_tx_state_t
	uint32_t rx_calls, tx_calls;
	uint32_t frames;	// stream frames received
	uint32_t lsf_bad;	// LSF frames whose CRC failed
	uint32_t lich_bad;	// stream frames whose LICH chunk did not decode
	uint32_t fec_bits;	// bits the Viterbi corrected in stream frames
	uint32_t voice;		// Codec2 frames handed on
	uint32_t can_rejects;	// calls of another CAN not played
	uint32_t tx_filler;	// silence frames sent because the encoder had none ready
} m17_engine_view_t;

// Transmit state (the frame being sent; the provider's task once the transmission runs)
typedef struct {
	uint8_t state;		// TXS_xxx (m17_engine.c)
	uint16_t fn;		// next frame number
	uint8_t nvoice;		// Codec2 frames in payload
	bool marked;		// the stream frame in hand carries the end of stream mark
	uint8_t payload[M17_PAYLOAD_BYTES];
	uint8_t lsf[M17_LSF_BYTES];
	uint8_t frame[M17_FRAME_BYTES];
	uint16_t ready, sent;	// symbols of frame ready to go, and gone
} m17_tx_t;

typedef struct {
	air_session_t session;
	m17_engine_cfg_t cfg;
	m17_engine_hooks_t hooks;
	void *ctx;
	m17_tx_t tx;
	volatile bool tx_stop;		// the radio core let go: the frame in hand is the last
	bool played;			// the call in hand passes the squelch
	volatile bool recheck;		// m17_engine_set changed what passes it
	volatile uint8_t seq;		// odd while the provider's task writes view
	m17_engine_view_t view;
	// Receive: the call in hand
	bool active;
	uint8_t lich[M17_LSF_BYTES];	// the LSF as the LICH chunks rebuild it
	uint8_t lich_have;		// bit n: chunk n is in
	uint8_t head_kind;		// what the head hook took the frame in hand for
	m17_fec_work_t work;
	uint8_t frame[M17_FRAME_BYTES];	// the framer's frame buffer ...
	int8_t soft[M17_FRAME_SYMS];	// ... and its soft values
} m17_engine_t;

extern const air_mode_t m17_air_mode;
// A Codec2 3200 frame of silence
extern const uint8_t m17_c2_silence[M17_C2_BYTES];

uint32_t m17_engine_fit(const hal_air_t *air);
// Start on the tuned channel (the board in its digital mode, its DMR stack stopped). False: no provider, no fit
bool m17_engine_begin(m17_engine_t *e, const hal_air_t *air, const m17_engine_cfg_t *cfg,
		      const m17_engine_hooks_t *hooks, void *ctx);
void m17_engine_end(m17_engine_t *e);
void m17_engine_retuned(m17_engine_t *e);
// Change what is received and sent while running. Not while transmitting
void m17_engine_set(m17_engine_t *e, const m17_engine_cfg_t *cfg);

// Transmit (the radio core's task), as nxdn_engine.h: prepare, hal_radio_t.tx(), go; stop; state AIR_TX_DONE =
// switch the transmitter off, then clear
bool m17_engine_tx_prepare(m17_engine_t *e);
bool m17_engine_tx_go(m17_engine_t *e);
void m17_engine_tx_stop(m17_engine_t *e);
void m17_engine_tx_abort(m17_engine_t *e);
air_tx_state_t m17_engine_tx_state(const m17_engine_t *e);
void m17_engine_tx_clear(m17_engine_t *e);

void m17_engine_view(const m17_engine_t *e, m17_engine_view_t *out);

#endif
