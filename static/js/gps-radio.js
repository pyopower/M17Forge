// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
import { satelliteCrc32 as crc32 } from "./satellite-radio.js?v=60ee5f14a7";

// What a radio's GPS needs for its first position, over the cable: roughly where it is, the time, and the satellites'
// orbits (site/gps_ephemeris.py). The radio keeps them and gives them to its GPS, now and at each power-on. docs/spec/debuglink.md 3.31

const COMMAND = 0x29;
const OP = Object.freeze({ INFO: 0, PLACE: 1, PUT: 2, KEEP: 3 });
const FLAG = Object.freeze({ PRESENT: 1, RUNNING: 2, SEND: 4, FIX: 8 });
const PIECE = 56;
const ORBIT_BYTES = 72;
const GPS_EPOCH_S = 315964800;
const LEAP_S = 18;	// GPS time ahead of UTC, since 2017
const HOLDS_S = 8100;	// a set, either side of its time

function failure(key) {
	const e = new Error(key);
	e.translationKey = key;
	return e;
}

// data/gps-eph.bin: {madeAt, orbits, until}: the sets that still hold or will, and up to when there are any (Unix s)
export function parseOrbits(bytes, nowS = Date.now() / 1000) {
	const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	if (bytes.length < 8 || String.fromCharCode(...bytes.subarray(0, 4)) !== "GPE1" || (bytes.length - 8) % ORBIT_BYTES)
		throw failure("tools.gps.status.bad_file");
	const orbits = [];
	let until = 0;
	for (let o = 8; o < bytes.length; o += ORBIT_BYTES) {
		const at = v.getUint16(o + 50, true) * 604800 + v.getUint16(o + 48, true) * 16 + GPS_EPOCH_S - LEAP_S;
		if (at + HOLDS_S <= nowS) continue;
		orbits.push(bytes.subarray(o, o + ORBIT_BYTES));
		until = Math.max(until, at + HOLDS_S);
	}
	return { madeAt: v.getUint32(4, true), orbits, until };
}

export function placePayload({ lat, lon, alt }, date) {
	const p = new Uint8Array(21), v = new DataView(p.buffer);
	p[0] = OP.PLACE;
	v.setInt32(1, Math.round(lat * 1e7), true);
	v.setInt32(5, Math.round(lon * 1e7), true);
	v.setInt32(9, Number.isFinite(alt) ? Math.round(alt) : -0x80000000, true);
	v.setUint32(13, date.getUTCDate() * 10000 + (date.getUTCMonth() + 1) * 100 + date.getUTCFullYear() % 100, true);
	v.setUint32(17, date.getUTCHours() * 10000 + date.getUTCMinutes() * 100 + date.getUTCSeconds(), true);
	return p;
}

export function putPieces(orbits) {
	const all = new Uint8Array(orbits.length * ORBIT_BYTES), out = [];
	orbits.forEach((o, i) => all.set(o, i * ORBIT_BYTES));
	for (let at = 0; at < all.length; at += PIECE) {
		const part = all.subarray(at, at + PIECE), p = new Uint8Array(5 + part.length), v = new DataView(p.buffer);
		p[0] = OP.PUT;
		v.setUint16(1, all.length, true);
		v.setUint16(3, at, true);
		p.set(part, 5);
		out.push(p);
	}
	return { pieces: out, total: all.length, crc: crc32(all) };
}

export function keepPayload(total, crc, date) {
	const p = new Uint8Array(13), v = new DataView(p.buffer);
	p[0] = OP.KEEP;
	v.setUint16(1, total, true);
	v.setUint32(3, crc, true);
	v.setUint32(7, Math.round(date.getTime() / 1000), true);
	v.setInt16(11, -date.getTimezoneOffset(), true);
	return p;
}

export async function gpsInfo(link) {
	let a;
	try {
		a = await link.request(COMMAND, new Uint8Array([OP.INFO]));
	} catch (e) {
		throw failure("tools.gps.status.unsupported");
	}
	if (a[0] < 2) throw failure("tools.gps.status.unsupported");
	return { present: !!(a[1] & FLAG.PRESENT), running: !!(a[1] & FLAG.RUNNING), send: !!(a[1] & FLAG.SEND),
		fix: !!(a[1] & FLAG.FIX), inView: a[2], used: a[3], given: a[4] === 0xFF ? null : a[4] };
}

// The place, the orbits and the time into the radio. {info, sent}: what its GPS is like, how many orbits it has
export async function startGps(link, place, orbits, step = () => {}, clock = () => new Date()) {
	const info = await gpsInfo(link);
	if (!info.present && !info.running) throw failure("tools.gps.status.no_gps");
	await link.request(COMMAND, placePayload(place, clock()));
	const { pieces, total, crc } = putPieces(info.send ? orbits : []);
	for (const [i, p] of pieces.entries()) {
		step(Math.round((i + 1) * 100 / pieces.length));
		await link.request(COMMAND, p);
	}
	await link.request(COMMAND, keepPayload(total, crc, clock()));
	return { info, sent: total / ORBIT_BYTES };
}

// Until the radio has given them to its GPS (some 5 s): how many, null when it didn't in time
export async function gpsGiven(link, wait, tries = 12) {
	for (let i = 0; i < tries; i++) {
		await wait(1000);
		const info = await gpsInfo(link);
		if (info.given !== null) return info;
	}
	return null;
}
