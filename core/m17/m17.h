// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// M17 (the M17 Project's specification, part I: the RF protocol): stream mode voice at 3200 bit/s Codec2.
//
// On air: 4800 symbols/s 4FSK, root raised cosine 0.5, the outer symbols at +-2400 Hz; dibits as everywhere here
// (01 +3, 00 +1, 10 -1, 11 -3). A frame is 192 symbols (40 ms): an 8-symbol sync, then 368 bits (184 symbols)
// that are convolutionally coded (K = 5, G1 = 1 + D3 + D4, G2 = 1 + D + D2 + D4, the same code as NXDN's),
// punctured, interleaved by the quadratic permutation 45 i + 92 i^2 mod 368 and XORed with a fixed sequence.
//
// A transmission: a preamble (+3 -3 repeated, 192 symbols), the link setup frame (LSF sync + the 240-bit LSF),
// stream frames (stream sync + a 48-bit LICH chunk as four Golay (24,12) words + FN and two Codec2 frames) and an
// end of transmission marker (its sync repeated through a frame).
#ifndef RFOUNDRY_M17_H
#define RFOUNDRY_M17_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define M17_SYM_RATE		4800
#define M17_DEV_OUTER_HZ	2400
#define M17_FRAME_SYMS		192
#define M17_FRAME_BYTES		48		// packed dibits
#define M17_SYNC_SYMS		8
#define M17_PAYLOAD_BITS	368		// behind the sync

#define M17_SYNC_LSF		0x55F7u		// +3 +3 +3 +3 -3 -3 +3 -3
#define M17_SYNC_STREAM		0xFF5Du		// -3 -3 -3 -3 +3 +3 -3 +3
#define M17_SYNC_EOT		0x555Du		// +3 +3 +3 +3 +3 +3 -3 +3
#define M17_PREAMBLE_BYTE	0x77u		// +3 -3 +3 -3: the preamble ahead of an LSF

// ── The link setup frame (LSF): DST, SRC, TYPE, META, CRC ──
#define M17_LSF_BYTES		30
#define M17_LSF_DST		0
#define M17_LSF_SRC		6
#define M17_LSF_TYPE		12
#define M17_LSF_META		14
#define M17_LSF_CRC		28
#define M17_META_BYTES		14

// TYPE (16 bits): bit 0 stream (1) / packet; bits 2-1 data type; bits 4-3 encryption; bits 6-5 its subtype; bits
// 10-7 the channel access number (CAN)
#define M17_TYPE_STREAM		0x0001u
#define M17_TYPE_VOICE		0x0004u		// data type 2: voice only (Codec2 3200)
#define M17_TYPE_VOICE_DATA	0x0006u		// data type 3: voice and data (Codec2 1600)
#define M17_TYPE_DT(t)		(((t) >> 1) & 3u)
#define M17_TYPE_ENC(t)		(((t) >> 3) & 3u)
#define M17_TYPE_CAN(t)		(((t) >> 7) & 15u)
#define M17_TYPE(can)		((uint16_t)(M17_TYPE_STREAM | M17_TYPE_VOICE | ((uint16_t)((can) & 15u) << 7)))

// ── Callsigns: base 40, six bytes big endian ──
#define M17_CALLSIGN_CHARS	9
#define M17_ADDR_BROADCAST	0xFFFFFFFFFFFFull	// "@ALL"
// Encode up to nine characters of " A-Z0-9-/." (lower case taken as upper); "@ALL" is the broadcast address. False
// for an empty or invalid one (out untouched)
bool m17_callsign_encode(const char *cs, uint8_t out[6]);
// Decode to a NUL-terminated string (at most 9 characters, "@ALL" for broadcast, "" for 0 or an invalid value)
void m17_callsign_decode(const uint8_t in[6], char out[M17_CALLSIGN_CHARS + 1]);

// CRC-16 of the LSF (polynomial 0x5935, initial 0xFFFF, MSB first, no reflection, no final XOR)
uint16_t m17_crc(const uint8_t *p, size_t n);
void m17_lsf_set_crc(uint8_t lsf[M17_LSF_BYTES]);
bool m17_lsf_crc_ok(const uint8_t lsf[M17_LSF_BYTES]);

// ── Stream frames ──
#define M17_LICH_BYTES		6		// 40 bits of the LSF, then the chunk counter (0-5) in bits 7-5
#define M17_LICH_CHUNKS		6
#define M17_C2_BYTES		8		// one Codec2 3200 frame (20 ms)
#define M17_PAYLOAD_BYTES	16		// two of them
#define M17_FN_LAST		0x8000u		// the frame number's end of stream bit
#define M17_FN_MASK		0x7FFFu

// The LICH chunk n of an LSF
void m17_lich_chunk(const uint8_t lsf[M17_LSF_BYTES], uint8_t n, uint8_t lich[M17_LICH_BYTES]);

// Work memory for the decoders (the Viterbi's soft input and decisions)
typedef struct {
	int8_t soft[488];
	uint16_t dec[244];
} m17_fec_work_t;

// A whole frame (M17_FRAME_BYTES of dibits, sync included) from its fields
void m17_preamble_put(uint8_t frame[M17_FRAME_BYTES]);
void m17_lsf_frame_put(uint8_t frame[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES]);
void m17_stream_frame_put(uint8_t frame[M17_FRAME_BYTES], const uint8_t lich[M17_LICH_BYTES], uint16_t fn,
			  const uint8_t payload[M17_PAYLOAD_BYTES]);
void m17_eot_put(uint8_t frame[M17_FRAME_BYTES]);

// Received frames: hard dibits from the sync on, soft values (air_framer.h scale) or NULL.
// The LSF: the Viterbi's corrected bits (0 = clean), or -1 when the CRC fails
int m17_lsf_frame_get(const uint8_t *hard, const int8_t *soft, m17_fec_work_t *w, uint8_t lsf[M17_LSF_BYTES]);
// A stream frame's LICH chunk: how many of its four Golay words decoded (4 = all; the chunk is written only then)
int m17_lich_get(const uint8_t *hard, uint8_t lich[M17_LICH_BYTES]);
// Its FN and payload: the Viterbi's corrected bits (there is no CRC: the count is the only measure)
int m17_stream_get(const uint8_t *hard, const int8_t *soft, m17_fec_work_t *w, uint16_t *fn,
		   uint8_t payload[M17_PAYLOAD_BYTES]);

// The sync word a frame starts with (its first eight symbols, hard), for the receive side's dispatch
uint16_t m17_frame_sync(const uint8_t *hard);

#endif
