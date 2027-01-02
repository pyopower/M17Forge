// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// TETRAPOL voice needs three tables of PAS 0001-7, which are in no image (docs/spec/tetrapol.md, "Voice"): the user
// downloads the document and this page fills them in (tableroom.js). The same rules as tools/tetrapol_tables.py; the
// layout is tetrapol_voice_tables_t's (core/tetrapol/tetrapol_voice.h).

import { sha256 } from "./bytes.js?v=60ee5f14a7";
import { t } from "./dom.js?v=60ee5f14a7";
import { TablesError, tableRoom } from "./tableroom.js?v=60ee5f14a7";

export const URL_PAS = "https://www.criticalcommunications.airbus.com/sites/g/files/jlcbta221/files/2024-10/17080916172323088_7v103.pdf";
export const KNOWN = ["241f3da25f7bc879602138fa7385aa3887785590c0aa7b98f72dc8a95d6e648a"];	// V1.0.3
export const BODY = 2 * (8 + 32 + 10);

// PDF's LZWDecode
export function lzw(data) {
	const out = [];
	let acc = 0, bits = 0, width = 9, table = [], prev = null;
	for (const c of data) {
		acc = acc << 8 | c;
		bits += 8;
		while (bits >= width) {
			bits -= width;
			const k = acc >> bits;
			acc &= (1 << bits) - 1;
			if (k === 256) {
				table = Array.from({ length: 258 }, (_, i) => (i < 256 ? [i] : []));
				width = 9;
				prev = null;
				continue;
			}
			if (k === 257) return Uint8Array.from(out);
			if (k > table.length || (k === table.length && !prev)) throw new TablesError("damaged stream");
			const e = k < table.length ? table[k] : [...prev, prev[0]];
			for (const x of e) out.push(x);
			if (prev) table.push([...prev, e[0]]);
			prev = e;
			width = Math.min(12, Math.max(9, 32 - Math.clz32(table.length + 1)));
		}
	}
	return Uint8Array.from(out);
}

// A page's text: a line a text block, its cells (far apart) by spaces
export function text(stream) {
	let out = "";
	for (const m of stream.matchAll(/\[((?:\((?:\\.|[^\\()])*\)|[^\]()])*)\]\s*TJ|\(((?:\\.|[^\\()])*)\)\s*Tj|\bET\b/g)) {
		if (m[1] !== undefined)
			for (const k of m[1].matchAll(/\(((?:\\.|[^\\()])*)\)|(-?[\d.]+)/g)) out += k[1] !== undefined ? k[1] : Number(k[2]) < -1000 ? " " : "";
		else out += m[2] !== undefined ? m[2] : "\n";
	}
	return out;
}

const latin1 = (b) => {
	let s = "";
	for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode(...b.subarray(i, i + 8192));
	return s;
};

function pages(pdf) {
	const s = latin1(pdf), out = [];
	for (const m of s.matchAll(/\/Filter \/LZWDecode\s*>>\s*stream\r?\n/g)) {
		const at = m.index + m[0].length;
		try {
			out.push(text(latin1(lzw(pdf.subarray(at, s.indexOf("endstream", at))))));
		} catch (e) {
			if (!(e instanceof TablesError)) throw e;
		}
	}
	return out;
}

function between(texts, start, end) {
	for (const x of texts) {
		const j = x.indexOf(end), i = j < 0 ? -1 : x.lastIndexOf(start, j);
		if (i >= 0) return x.slice(i, j);
	}
	throw new TablesError(`${end} is not in the document`);
}

export function bodyFrom(texts) {
	const third = [...between(texts, "Table 3. ", "Table 5. ").matchAll(/^(\d) (-?\d+) \/ 8192 -?\d+ \/ 8192/gm)];
	const gain = [...between(texts, "Table 5. ", "Table 6. ").matchAll(/^(\d)(?: \d\.\d{3})? (\d\.\d\d)\b(?!\d)/gm)];
	const pulse = new Map();
	for (const [, a, b, c, d] of between(texts, "Table 7. ", "Table 8. ").matchAll(/^(\d+) (\d+) (\d+) (\d+)\b/gm))
		pulse.set(Number(a), Number(b)).set(Number(c), Number(d));
	const inOrder = (l, n) => l.length === n && l.every((m, i) => Number(m[1]) === i);
	if (!inOrder(third, 10) || !inOrder(gain, 8) || pulse.size !== 32 || !Array.from({ length: 32 }, (_, i) => i).every((i) => pulse.has(i)))
		throw new TablesError("the tables are not where they should be");
	const body = new Uint8Array(BODY), v = new DataView(body.buffer);
	[...gain.map((m) => Math.round(Number(m[2]) * 4096)), ...Array.from({ length: 32 }, (_, i) => pulse.get(i)), ...third.map((m) => Number(m[2]))]
		.forEach((x, i) => v.setInt16(2 * i, x, true));
	return body;
}

export async function fromDocument(bytes) {
	if (!KNOWN.includes(await sha256(bytes))) throw new TablesError(t("flash.tetrapol.unknown"));
	return pack(bodyFrom(pages(bytes)));
}

export const { pack, room, merge, withTables, tablesNotice, tablesStep } = tableRoom({ magic: 0x4C505443, version: 1, body: BODY,
	store: "tetrapol-tables", field: "tetrapol", url: URL_PAS, accept: ".pdf", read: fromDocument,
	text: { title: () => t("flash.tetrapol.title"), text: () => t("flash.tetrapol.text"), get: () => t("flash.tetrapol.get"),
		pick: () => t("flash.tetrapol.pick"), filled: () => t("flash.tetrapol.filled"), skip: () => t("flash.tetrapol.skip"),
		skipped: () => t("flash.tetrapol.skipped"), add: () => t("flash.tetra.add") } });
