// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// What the tools keep in the radio (radio-files.js): the records, the pictures and the files made of them

import test from "node:test";
import assert from "node:assert/strict";
import { parseBook, encodeBook, checkBook, mergeBook, parseLog, parsePicture, localText, csv, adif, km, farthest, rgba } from "../static/js/radio-files.js";
import { crc32 } from "../static/js/flasher/bytes.js";

const TIME = Date.UTC(2026, 11, 26, 19, 1) / 1000;

function record(seq, call, grid, snr = -12, hz = 28074000) {
	const b = new Uint8Array(32).fill(0xFF), v = new DataView(b.buffer);
	v.setUint32(0, seq, true);
	v.setUint32(4, TIME, true);
	v.setUint32(8, hz, true);
	b.fill(0, 12, 23);
	b.set(new TextEncoder().encode(call), 12);
	v.setInt8(23, snr);
	v.setUint32(24, crc32(b.subarray(0, 24)), true);
	b.set(new TextEncoder().encode(grid), 28);
	return b;
}

const log = () => parseLog(Uint8Array.from([...record(7, "W9XYZ", "EN37"), ...record(5, "K1ABC", "FN42", -6), ...new Uint8Array(32).fill(0xFF), ...record(6, "PJ4/K1ABC", "")]));

test("the log: in order, nothing blank or damaged", () => {
	assert.deepEqual(log().map((r) => [r.call, r.grid, r.snr]), [["K1ABC", "FN42", -6], ["PJ4/K1ABC", "", -12], ["W9XYZ", "EN37", -12]]);
	const bad = record(1, "K1ABC", "FN42");
	bad[12] ^= 1;
	assert.deepEqual(parseLog(bad), []);
	assert.equal(localText(TIME), "2026-12-26 19:01");
	assert.equal(localText(0), "");
});

test("distances and the farthest, a station once", () => {
	assert.ok(Math.abs(km("JN01", "FN42") - 5828) < 80);
	assert.equal(km("", "FN42"), null);
	assert.equal(km("JN18", "RR73") > 0, true);
	const l = [...log(), ...parseLog(record(9, "W9XYZ", "EN37", 3, 50313000))];
	assert.deepEqual(farthest(l, "JN18", 5).map((r) => r.call), ["W9XYZ", "K1ABC"]);
});

test("CSV and ADIF", () => {
	const c = csv(log(), "JN18").trim().split("\r\n");
	assert.equal(c.length, 4);
	assert.match(c[1], /^2026-12-26 19:01,K1ABC,FN42,\d+,28\.074,10m,FT8,-6$/);
	const a = adif(log());
	assert.match(a, /<PROGRAMID:8>M17Forge <EOH>\n<CALL:5>K1ABC <GRIDSQUARE:4>FN42 <QSO_DATE:8>2026\d{4} <TIME_ON:6>\d{4}00 <FREQ:6>28\.074 <BAND:3>10m <MODE:3>FT8 <RST_RCVD:3>-06 <SWL:1>Y /);
	assert.equal(a.split("<EOR>").length, 4);
	assert.ok(!/<CALL:9>PJ4\/K1ABC <GRID/.test(a));
});

test("a picture, and one whose bytes are not all there", () => {
	const d = new Uint8Array(0x5000).fill(0xFF), v = new DataView(d.buffer);
	d.fill(0, 0, 64);
	d.fill(0xE0, 64, 64 + 12);
	v.setUint32(0, 0x43495037, true);
	v.setUint32(4, 3, true);
	v.setUint32(12, 145500000, true);
	v.setUint16(16, 4, true);
	v.setUint16(18, 3, true);
	d.set(new TextEncoder().encode("Robot 36"), 24);
	v.setUint32(40, crc32(d.subarray(64, 76)), true);
	v.setUint32(60, crc32(d.subarray(0, 60)), true);
	const p = parsePicture(d);
	assert.deepEqual([p.mode, p.w, p.h, p.hz], ["Robot 36", 4, 3, 145500000]);
	assert.deepEqual([...rgba(p).slice(0, 4)], [255, 0, 0, 255]);
	d[70] = 0;
	assert.equal(parsePicture(d), null);
	assert.equal(parsePicture(new Uint8Array(0x5000).fill(0xFF)), null);
});

test("TETRA's groups: as written, the newer half, nothing deleted or damaged", () => {
	const list = [{ ssi: 701, mcc: 901, mnc: 9999, name: "Montaña" }, { ssi: 0xFFFFFE, mcc: 0, mnc: 0, name: "" }, { ssi: 5, mcc: 214, mnc: 1, name: "ABCDEFGHIJKL" }];
	const d = new Uint8Array(0x4000).fill(0xFF);
	assert.deepEqual(parseBook(d), { seq: 0, half: 0, groups: [] });
	d.set(encodeBook(list, 7), 0);
	assert.deepEqual(parseBook(d), { seq: 7, half: 0, groups: list });
	d.set(encodeBook(list.slice(1), 8), 0x2000);
	assert.deepEqual(parseBook(d), { seq: 8, half: 1, groups: list.slice(1) });
	d[0x2000] = 0;		// its header not written: the other one
	assert.equal(parseBook(d).groups.length, 3);
	d[20 + 3] = 0;		// deleted: the last of the list is the first record
	d[40 + 9] ^= 1;		// damaged
	assert.deepEqual(parseBook(d).groups, [list[0]]);
	const full = Array.from({ length: 256 }, (_, i) => ({ ssi: i + 1, mcc: 1, mnc: 1, name: "x" }));
	assert.equal(checkBook(full), null);
	d.set(encodeBook(full, 9), 0);
	assert.deepEqual(parseBook(d).groups, full);
});

// As core/tetra/tetra_book.c writes it (tests/host/tetraBookTest.c has the same record)
test("a record's bytes", () => {
	assert.equal(Buffer.from(encodeBook([{ ssi: 701, mcc: 901, mnc: 9999, name: "Mountain" }], 1).subarray(0, 40)).toString("hex"),
		"5447424b01000000feffffffffffffffffffffffbd0200ff0f67e1244d6f756e7461696e00000000");
});

test("the list before it is written", () => {
	const g = (ssi, more) => ({ ssi, mcc: 1, mnc: 1, name: "", ...more });
	assert.equal(checkBook([g(1), g(1, { mnc: 2 })]), null);
	assert.equal(checkBook([g(1), g(1)]), "twice");
	assert.equal(checkBook([g(NaN)]), "number");
	assert.equal(checkBook([g(0xFFFFFF)]), "number");
	assert.equal(checkBook([g(1, { mnc: NaN })]), "network");
	assert.equal(checkBook([g(1, { name: "ABCDEFGHIJKLM" })]), "name");
	assert.equal(checkBook(Array.from({ length: 257 }, (_, i) => g(i + 1))), "full");
	assert.deepEqual(mergeBook([g(2)], [g(1), g(2)], [g(3), g(1), g(2)]).map((x) => x.ssi), [3, 2]);	// 3 heard since, 1 deleted
});
