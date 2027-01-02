// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The tools a radio keeps in its data flash (docs/spec/apps.md, tools/apps.py): every release has its own, tied to its
// firmware image, so an install or an update puts them in after the firmware. Over the fast codeplug protocol

import { FastLink, BLOCK } from "../codeplug/fastlink.js?v=60ee5f14a7";
import { concat, crc32, sha256, u16le, u32le } from "./bytes.js?v=60ee5f14a7";

const MAGIC = 0x4150374D, HEAD = 64;
const AREA = 0x880000;		// from the image's start, what the protocol addresses

export class AppsError extends Error {}

// The names in a tools file; [] when it isn't one
export function appNames(d) {
	const out = [];
	for (let o = 0; o + HEAD <= d.length;) {
		if (u32le(d, o) !== MAGIC || u16le(d, o + 4) !== 1 || crc32(d.subarray(o, o + HEAD - 4)) !== u32le(d, o + HEAD - 4)) break;
		const len = u32le(d, o + 16), code = d.subarray(o + HEAD, o + HEAD + len);
		if (code.length !== len || crc32(code) !== u32le(d, o + 28)) return [];
		out.push(new TextDecoder().decode(d.subarray(o + 32, o + 48)).replace(/\0+$/, ""));
		o += Math.ceil((HEAD + len) / BLOCK) * BLOCK;
	}
	return out;
}

export async function fetchApps(url, entry, get = fetch) {
	const r = await get(url);
	if (!r.ok) throw new AppsError(`${url}: ${r.status}`);
	const d = new Uint8Array(await r.arrayBuffer());
	if (d.length !== entry.size || await sha256(d) !== entry.sha256 || !appNames(d).length)
		throw new AppsError("the tools file does not match its manifest");
	return d;
}

// Writes and compares. The first block goes last: until then the radio has the tools from before, or none. Blocks the
// radio already has stay as they are
export async function installApps(link, d, progress = () => {}) {
	const fast = new FastLink(link);
	if (!await fast.info()) throw new AppsError("the radio does not speak the fast protocol");
	const n = Math.floor(d.length / BLOCK) + 1;	// at least a blank end: it ends the list
	const all = concat(d, new Uint8Array(n * BLOCK - d.length).fill(0xFF));
	const block = (i) => all.subarray(i * BLOCK, (i + 1) * BLOCK);
	const differ = async () => (await fast.sums(AREA, n)).map((s, i) => (s.crc === crc32(block(i)) ? -1 : i)).filter((i) => i >= 0);
	const todo = await differ();
	if (!todo.length) return 0;
	const order = [...todo.filter((i) => i !== 0), 0];
	await fast.begin(false);
	try {
		for (const [k, i] of order.entries()) {
			await fast.write(AREA + i * BLOCK, block(i));
			progress(k + 1, order.length);
		}
		await fast.commit();
	} catch (e) {
		await fast.abort();
		throw e;
	}
	if ((await differ()).length) throw new AppsError("the tools read back wrong");
	return order.length;
}
