// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// TETRA voice needs ETSI's speech codebooks, which are in no image (docs/spec/tetra.md, "Voice"): the user downloads the
// archive from ETSI and this page fills them in (tableroom.js). The same rules as tools/tetra_tables.py; the layout is tetra_tables_t's (core/tetra/tetra_acelp.h).

import { sha256 } from "./bytes.js?v=60ee5f14a7";
import { unzip } from "./zip.js?v=60ee5f14a7";
import { t } from "./dom.js?v=60ee5f14a7";
import { TablesError, tableRoom } from "./tableroom.js?v=60ee5f14a7";

export const URL_ETSI = "https://www.etsi.org/deliver/etsi_en/300300_300399/30039502/01.03.03_60/en_30039502v010303p0.zip";
// The archives whose tables are known to be the right ones, V1.3.1 and V1.3.3 (both hold the same)
export const KNOWN = ["1fe18c4773c8ccb52ef23ca5b4a0b0841b38d54ddd5d9c7d86eb8b060f132f39",
	"06fa7611fc92d46a2c0fb173aa3e007dc80a0c3f03b94eb8ed181c9b7e5f3034"];
const TABLES = [["C-CODE/CLSP_334.TAB", "dico1_clsp", 256 * 3], ["C-CODE/CLSP_334.TAB", "dico2_clsp", 512 * 3],
	["C-CODE/CLSP_334.TAB", "dico3_clsp", 512 * 4], ["C-CODE/ENER_QUA.TAB", "t_qua_ener", 64 * 2]];
export const BODY = 2 * TABLES.reduce((a, [, , n]) => a + n, 0);

// The numbers of `static Word16 name[...] = { ... };`, each a literal or a product of two ("16231 * 2")
export function parse(text, name, count) {
	const m = new RegExp(`\\b${name}\\s*\\[[^\\]]*\\]\\s*=\\s*\\{([^}]*)\\}\\s*;`).exec(text.replace(/\/\*[\s\S]*?\*\//g, " "));
	const out = (m ? m[1].split(",") : []).map((e) => e.trim()).filter(Boolean).map((e) => {
		const p = /^(-?\d+)(?:\s*\*\s*(\d+))?$/.exec(e);
		return p ? Number(p[1]) * Number(p[2] || 1) : NaN;
	});
	if (out.length !== count || !out.every((v) => v >= -32768 && v <= 32767)) throw new TablesError(`${name}: not ${count} 16-bit numbers`);
	return out;
}

// The block from the archive's members (Map name -> bytes)
export function blockFrom(members) {
	const body = new Uint8Array(BODY), v = new DataView(body.buffer);
	let at = 0;
	for (const [file, name, n] of TABLES) {
		if (!members.get(file)) throw new TablesError(`${file} is not in the archive`);
		for (const x of parse(new TextDecoder("latin1").decode(members.get(file)), name, n)) {
			v.setInt16(at, x, true);
			at += 2;
		}
	}
	return pack(body);
}

export async function fromArchive(bytes) {
	if (!KNOWN.includes(await sha256(bytes))) throw new TablesError(t("flash.tetra.unknown"));
	return blockFrom(await unzip(bytes));
}

export const { pack, room, merge, withTables, tablesNotice, tablesStep } = tableRoom({ magic: 0x54545443, version: 1, body: BODY,
	store: "tetra-tables", field: "tetra", url: URL_ETSI, accept: ".zip", read: fromArchive,
	text: { title: () => t("flash.tetra.title"), text: () => t("flash.tetra.text"), get: () => t("flash.tetra.get"),
		pick: () => t("flash.tetra.pick"), filled: () => t("flash.tetra.filled"), skip: () => t("flash.tetra.skip"),
		skipped: () => t("flash.tetra.skipped"), add: () => t("flash.tetra.add") } });
