// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 WaveX (github.com/uv32-wavex/wavex-dm32, src/board.c; the RTC by Eric, its PR 157)
// Copyright (C) 2026 Manuel - EA7JRS (github.com/EA7JRS/wavexplus)
// Copyright (c) 2026 M17Forge contributors
// The HR_C7000's real-time clock on its internal I2C2 (hrc_rtc.h). Seconds, minutes, hours and a 16-bit count of days
// from 1970; new values go to the load registers and are taken at once
#include "config.h"
#if CONFIG_CLOCK
#include "platform.h"
#include "hal_time.h"
#include "hrc_rtc.h"

#define I2C(o)		REG32(0x14080000u + (o))
#define CON		I2C(0x00)
#define TAR		I2C(0x04)
#define DATA_CMD	I2C(0x10)
#define SCL_HCNT	I2C(0x1C)
#define SCL_LCNT	I2C(0x20)
#define INTR_MASK	I2C(0x30)
#define RAW_INTR	I2C(0x34)
#define RX_TL		I2C(0x38)
#define TX_TL		I2C(0x3C)
#define CLR_INTR	I2C(0x40)
#define ENABLE		I2C(0x6C)
#define STATUS		I2C(0x70)
#define ENABLE_STATUS	I2C(0x9C)
#define START		I2C(0xA0)

#define DEVICE		0x70u
#define CMD_READ	0x100u
#define ST_TX_EMPTY	0x04u
#define ST_BUSY		0x01u
#define ST_RX		0x08u
#define TX_ABORT	0x40u
#define WAIT_MS		5u

enum { R_NOW = 0x00, R_LOAD = 0x0C, R_CCR = 0x11, R_VALID = 0x12 };	// NOW, LOAD: s, min, h, day low, day high
#define CCR_RUN		0x02u
#define CCR_LOAD	0x04u

static bool wait(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
	uint32_t t = hal_millis();

	while ((*reg & mask) != value)
		if (hal_millis() - t >= WAIT_MS)
			return false;
	return true;
}

static bool setup(void)
{
	ENABLE = 0;
	if (!wait(&ENABLE_STATUS, 1u, 0))
		return false;
	START = 0;
	CON = 0x65;
	SCL_HCNT = 0x61;
	SCL_LCNT = 0x68;
	INTR_MASK = 0;
	RX_TL = TX_TL = 6;
	return true;
}

// One register: cmd CMD_READ into *val, else the value to write
static bool xfer(uint8_t reg, uint32_t cmd, uint8_t *val)
{
	for (uint8_t i = 0; i < 16u && (STATUS & ST_RX); i++)
		(void)DATA_CMD;
	(void)CLR_INTR;
	TAR = DEVICE;
	ENABLE = 1;
	DATA_CMD = reg;
	DATA_CMD = cmd;
	START = 1;
	bool ok = val != NULL ? wait(&STATUS, ST_RX, ST_RX) : wait(&STATUS, ST_TX_EMPTY | ST_BUSY, ST_TX_EMPTY);
	ok = ok && !(RAW_INTR & TX_ABORT);
	if (ok && val != NULL)
		*val = (uint8_t)DATA_CMD;
	START = 0;
	ENABLE = 0;
	return wait(&ENABLE_STATUS, 1u, 0) && ok;
}

static bool wr(uint8_t reg, uint8_t v) { return xfer(reg, v, NULL); }

static bool now(uint32_t *s)
{
	uint8_t b[5], again;

	for (uint8_t tries = 0; tries < 3u; tries++) {		// the seconds stood still: the rest belongs to them
		for (uint8_t i = 0; i < 5u; i++)
			if (!xfer((uint8_t)(R_NOW + i), CMD_READ, &b[i]))
				return false;
		if (!xfer(R_NOW, CMD_READ, &again))
			return false;
		if (again == b[0]) {
			*s = (((uint32_t)(b[4] << 8 | b[3]) * 24u + b[2]) * 60u + b[1]) * 60u + b[0];
			return b[0] < 60u && b[1] < 60u && b[2] < 24u;
		}
	}
	return false;
}

static bool rtc_read(uint32_t *s)
{
	uint8_t ccr, valid;

	return setup() && xfer(R_CCR, CMD_READ, &ccr) && xfer(R_VALID, CMD_READ, &valid) && (ccr & CCR_RUN) != 0 &&
	       (valid & 1u) != 0 && now(s);
}

static bool rtc_write(uint32_t s)
{
	uint32_t day = s / 86400u, t = s % 86400u, got = 0;
	const uint8_t v[5] = { (uint8_t)(t % 60u), (uint8_t)(t / 60u % 60u), (uint8_t)(t / 3600u), (uint8_t)day,
			       (uint8_t)(day >> 8) };

	if (day > 0xFFFFu || !setup() || !wr(R_VALID, 0))	// not valid until it reads back
		return false;
	for (uint8_t i = 0; i < 5u; i++)
		if (!wr((uint8_t)(R_LOAD + i), v[i]))
			return false;
	if (!wr(R_CCR, CCR_RUN | CCR_LOAD))
		return false;
	for (uint32_t t0 = hal_millis(); hal_millis() - t0 < 100u;)	// the load takes a moment
		if (now(&got) && got - s <= 1u)
			return wr(R_VALID, 1);
	return false;
}

const hal_rtc_t hrc_rtc = { .read = rtc_read, .write = rtc_write };
#endif
