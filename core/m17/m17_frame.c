// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 M17Forge contributors
// M17 frames (m17.h): callsigns, the CRC, the LICH, and the coded part of the LSF and stream frames.
#include "m17.h"

#include <string.h>

#include "../air/air_syms.h"
#include "../fec/conv.h"
#include "../fec/golay.h"

static const fec_conv_code_t code = { 0x19, 0x17 };	// G1 = 1 + D3 + D4, G2 = 1 + D + D2 + D4

// The decorrelator's sequence, XORed onto the 368 bits behind the sync
static const uint8_t rand_seq[46] = {
	0xD6, 0xB5, 0xE2, 0x30, 0x82, 0xFF, 0x84, 0x62, 0xBA, 0x4E, 0x96, 0x90, 0xD8, 0x98, 0xDD, 0x5D,
	0x0C, 0xC8, 0x52, 0x43, 0x91, 0x1D, 0xF8, 0x6E, 0x68, 0x2F, 0x35, 0xDA, 0x14, 0xEA, 0xCD, 0x76,
	0x19, 0x8D, 0xD5, 0x80, 0xD1, 0x33, 0x87, 0x13, 0x57, 0x18, 0x2D, 0x29, 0x78, 0xC3,
};

static const char b40[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/.";

static uint8_t bit_get(const uint8_t *p, uint16_t i) { return air_bit_get(p, i); }
static void bit_put(uint8_t *p, uint16_t i, uint8_t b) { air_bit_put(p, i, b); }

// ── Callsigns ──
bool m17_callsign_encode(const char *cs, uint8_t out[6])
{
	uint64_t v = 0, mul = 1;
	uint8_t n = 0;

	if (!cs || !cs[0])
		return false;
	if (!strcmp(cs, "@ALL") || !strcmp(cs, "@all")) {
		v = M17_ADDR_BROADCAST;
	} else {
		for (; cs[n]; n++) {
			char c = cs[n];
			const char *p;

			if (n >= M17_CALLSIGN_CHARS)
				return false;
			if (c >= 'a' && c <= 'z')
				c = (char)(c - 'a' + 'A');
			p = (c == ' ') ? b40 : strchr(b40 + 1, c);
			if (!p || !c)
				return false;
			v += mul * (uint64_t)(p - b40);
			mul *= 40;
		}
	}
	for (uint8_t i = 0; i < 6; i++)
		out[i] = (uint8_t)(v >> (40 - 8 * i));
	return true;
}

void m17_callsign_decode(const uint8_t in[6], char out[M17_CALLSIGN_CHARS + 1])
{
	uint64_t v = 0;
	uint8_t n = 0;

	for (uint8_t i = 0; i < 6; i++)
		v = v << 8 | in[i];
	if (v == M17_ADDR_BROADCAST) {
		memcpy(out, "@ALL", 5);
		return;
	}
	if (v >= 262144000000000ull) {		// 40^9: a reserved or special value
		out[0] = 0;
		return;
	}
	while (v && n < M17_CALLSIGN_CHARS) {
		out[n++] = b40[v % 40];
		v /= 40;
	}
	out[n] = 0;
}

// ── CRC ──
uint16_t m17_crc(const uint8_t *p, size_t n)
{
	uint16_t r = 0xFFFF;

	for (size_t i = 0; i < n; i++) {
		r ^= (uint16_t)(p[i] << 8);
		for (uint8_t b = 0; b < 8; b++)
			r = (uint16_t)((r & 0x8000) ? (r << 1) ^ 0x5935 : r << 1);
	}
	return r;
}

void m17_lsf_set_crc(uint8_t lsf[M17_LSF_BYTES])
{
	uint16_t c = m17_crc(lsf, M17_LSF_CRC);

	lsf[M17_LSF_CRC] = (uint8_t)(c >> 8);
	lsf[M17_LSF_CRC + 1] = (uint8_t)c;
}

bool m17_lsf_crc_ok(const uint8_t lsf[M17_LSF_BYTES])
{
	return m17_crc(lsf, M17_LSF_BYTES) == 0;
}

void m17_lich_chunk(const uint8_t lsf[M17_LSF_BYTES], uint8_t n, uint8_t lich[M17_LICH_BYTES])
{
	n %= M17_LICH_CHUNKS;
	memcpy(lich, lsf + 5 * n, 5);
	lich[5] = (uint8_t)(n << 5);
}

// ── The coded part: 368 bits behind the sync ──
// Air bit p (0..367) holds coded bit i where p = (45 i + 92 i^2) mod 368; the permutation is its own inverse
static uint16_t qpp(uint16_t i)
{
	return (uint16_t)((45u * i + 92u * i * i) % M17_PAYLOAD_BITS);
}

// Frame bit j behind the sync (MSB of each dibit first), decorrelated
static uint8_t rbit(uint16_t j)
{
	return (uint8_t)((rand_seq[j >> 3] >> (7 - (j & 7))) & 1);
}

static void fbit_put(uint8_t *frame, uint16_t j, uint8_t b)
{
	uint16_t s = (uint16_t)(M17_SYNC_SYMS + (j >> 1));
	uint8_t d = air_sym_get(frame, s);

	b ^= rbit(j);
	d = (j & 1) ? (uint8_t)((d & 2) | (b & 1)) : (uint8_t)((b & 1) << 1 | (d & 1));
	air_sym_put(frame, s, d);
}

static uint8_t fbit_get(const uint8_t *hard, uint16_t j)
{
	uint8_t d = air_sym_get(hard, (uint16_t)(M17_SYNC_SYMS + (j >> 1)));

	return (uint8_t)(((j & 1) ? d : d >> 1) & 1) ^ rbit(j);
}

// As a soft value (conv.h: positive says 1): the high bit from the sign (negative symbols are 1x), the low bit from
// the size (outer symbols are x1); decorrelation flips the sign of the value
static int8_t fbit_soft(const uint8_t *hard, const int8_t *soft, uint16_t j)
{
	int v;

	if (!soft) {
		v = fbit_get(hard, j) ? 32 : -32;
		return (int8_t)v;
	}
	v = soft[M17_SYNC_SYMS + (j >> 1)];
	v = (j & 1) ? (v < 0 ? -v : v) - 2 * 96 / 3 : -v;	// 96: AIR_SOFT_OUTER
	if (rbit(j))
		v = -v;
	return (int8_t)(v > 127 ? 127 : v < -127 ? -127 : v);
}

// Puncturing: P1 (LSF) erases coded bit k of each 61 where k % 4 == 2 (46 of 61 kept, 488 -> 368); P2 (stream)
// erases the 12th of every 12 (296 -> 272)
static bool p1_kept(uint16_t i) { return (i % 61) % 4 != 2; }
static bool p2_kept(uint16_t i) { return i % 12 != 11; }

// in: nin input bits (tail included) coded, punctured and written from coded position `at` on
static void code_put(uint8_t *frame, uint16_t at, const uint8_t *in, uint16_t nin, bool (*kept)(uint16_t))
{
	uint8_t enc[61];
	uint16_t y = at;

	fec_conv_encode(&code, in, nin, enc);
	for (uint16_t i = 0; i < 2 * nin; i++)
		if (kept(i))
			fbit_put(frame, qpp(y++), bit_get(enc, i));
}

static int code_get(const uint8_t *hard, const int8_t *soft, m17_fec_work_t *w, uint16_t at, uint16_t nin,
		    bool (*kept)(uint16_t), uint8_t *out)
{
	uint16_t y = at;

	for (uint16_t i = 0; i < 2 * nin; i++)
		w->soft[i] = kept(i) ? fbit_soft(hard, soft, qpp(y++)) : 0;
	return fec_conv_decode(&code, w->soft, nin, w->dec, out);
}

static void sync_put(uint8_t *frame, uint16_t sync)
{
	frame[0] = (uint8_t)(sync >> 8);
	frame[1] = (uint8_t)sync;
}

uint16_t m17_frame_sync(const uint8_t *hard)
{
	return (uint16_t)(hard[0] << 8 | hard[1]);
}

void m17_preamble_put(uint8_t frame[M17_FRAME_BYTES])
{
	memset(frame, M17_PREAMBLE_BYTE, M17_FRAME_BYTES);
}

void m17_eot_put(uint8_t frame[M17_FRAME_BYTES])
{
	for (uint8_t i = 0; i < M17_FRAME_BYTES; i += 2)
		sync_put(frame + i, M17_SYNC_EOT);
}

void m17_lsf_frame_put(uint8_t frame[M17_FRAME_BYTES], const uint8_t lsf[M17_LSF_BYTES])
{
	uint8_t in[31] = { 0 };

	memset(frame, 0, M17_FRAME_BYTES);
	sync_put(frame, M17_SYNC_LSF);
	memcpy(in, lsf, M17_LSF_BYTES);
	code_put(frame, 0, in, 244, p1_kept);
}

int m17_lsf_frame_get(const uint8_t *hard, const int8_t *soft, m17_fec_work_t *w, uint8_t lsf[M17_LSF_BYTES])
{
	uint8_t out[31];
	int errs = code_get(hard, soft, w, 0, 244, p1_kept, out);

	if (m17_crc(out, M17_LSF_BYTES) != 0)
		return -1;
	memcpy(lsf, out, M17_LSF_BYTES);
	return errs;
}

void m17_stream_frame_put(uint8_t frame[M17_FRAME_BYTES], const uint8_t lich[M17_LICH_BYTES], uint16_t fn,
			  const uint8_t payload[M17_PAYLOAD_BYTES])
{
	uint8_t in[19] = { 0 };

	memset(frame, 0, M17_FRAME_BYTES);
	sync_put(frame, M17_SYNC_STREAM);
	// LICH: four 12-bit pieces, each a Golay (24,12) word, the first 96 coded bits
	for (uint8_t k = 0; k < 4; k++) {
		uint16_t d = 0;
		uint32_t cw;

		for (uint8_t b = 0; b < 12; b++)
			d = (uint16_t)(d << 1 | bit_get(lich, (uint16_t)(12 * k + b)));
		cw = fec_golay24_encode(d);
		for (uint8_t b = 0; b < 24; b++)
			fbit_put(frame, qpp((uint16_t)(24 * k + b)), (uint8_t)((cw >> (23 - b)) & 1));
	}
	in[0] = (uint8_t)(fn >> 8);
	in[1] = (uint8_t)fn;
	memcpy(in + 2, payload, M17_PAYLOAD_BYTES);
	code_put(frame, 96, in, 148, p2_kept);
}

int m17_lich_get(const uint8_t *hard, uint8_t lich[M17_LICH_BYTES])
{
	uint8_t tmp[M17_LICH_BYTES] = { 0 };
	int good = 0;

	for (uint8_t k = 0; k < 4; k++) {
		uint32_t cw = 0;
		uint16_t d;

		for (uint8_t b = 0; b < 24; b++)
			cw = cw << 1 | fbit_get(hard, qpp((uint16_t)(24 * k + b)));
		if (fec_golay24_decode(cw, &d) < 0)
			continue;
		good++;
		for (uint8_t b = 0; b < 12; b++)
			bit_put(tmp, (uint16_t)(12 * k + b), (uint8_t)((d >> (11 - b)) & 1));
	}
	if (good == 4)
		memcpy(lich, tmp, M17_LICH_BYTES);
	return good;
}

int m17_stream_get(const uint8_t *hard, const int8_t *soft, m17_fec_work_t *w, uint16_t *fn,
		   uint8_t payload[M17_PAYLOAD_BYTES])
{
	uint8_t out[19];
	int errs = code_get(hard, soft, w, 96, 148, p2_kept, out);

	*fn = (uint16_t)(out[0] << 8 | out[1]);
	memcpy(payload, out + 2, M17_PAYLOAD_BYTES);
	return errs;
}
