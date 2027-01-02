// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// Speech tables that are in no image: the user downloads the document or archive that has them and this page copies its
// numbers into the room the image keeps for them, on this computer. Nothing is sent anywhere. The filled block stays in
// this browser, so the next update needs no file. One tableRoom for each codec (tetratables.js, tetrapoltables.js).

import { concat, crc32, le32, u32le } from "./bytes.js?v=60ee5f14a7";
import { getBlob, putBlob } from "./codecsave.js?v=60ee5f14a7";
import { h, notice, filePicker, button, panel } from "./dom.js?v=60ee5f14a7";

const HEAD = 16;

export class TablesError extends Error {}

// magic, version, body: the block's header (its layout is the decoder's); store: this browser's name for it; field: the
// firmware record's (app.js S.firmware) that says how it stands: "filled", "empty", "skipped" (the user goes on without
// them) or absent (no room); url, accept: the file; read(bytes): the block from it; text: its strings (functions, since
// the page's language comes later)
export function tableRoom({ magic, version, body, store, field, url, accept, read, text }) {
	const pack = (b) => concat(le32(magic), le32(version), le32(b.length), le32(crc32(b)), b);
	const whole = (b) => b.length === HEAD + body && u32le(b, 0) === magic && u32le(b, 4) === version && u32le(b, 8) === body
		&& u32le(b, 12) === crc32(b.subarray(HEAD));

	// Where an image keeps them: {at, filled}; null where it has no room
	function room(image) {
		const found = [];
		for (let at = 0; at + HEAD + body <= image.length; at += 4) {
			if (u32le(image, at) !== magic || u32le(image, at + 4) !== version || u32le(image, at + 8) !== body) continue;
			const b = image.subarray(at, at + HEAD + body);
			if (whole(b)) found.push({ at, filled: true });
			else if (b.subarray(HEAD).every((x) => x === 0xFF)) found.push({ at, filled: false });
		}
		return found.length === 1 ? found[0] : null;
	}

	function merge(image, block) {
		const r = room(image);
		if (!r) throw new TablesError("the image has no room for the tables");
		if (!whole(block)) throw new TablesError("damaged tables");
		const out = image.slice();
		out.set(block, r.at);
		return out;
	}

	// fw.plain: the image as downloaded, which its manifest describes
	const fill = (fw, block) => ({ ...fw, image: merge(fw.image, block), plain: fw.plain || fw.image, [field]: "filled" });

	// A firmware record with the tables this browser keeps
	async function withTables(fw, saved = () => getBlob(store)) {
		const r = room(fw.image);
		if (!r) return fw;
		if (r.filled) return { ...fw, [field]: "filled" };
		const block = await saved();
		return block && whole(block) ? fill(fw, block) : { ...fw, [field]: "empty" };
	}

	// What the install step shows of them: nothing without room, a line when filled, and without them how to go back and
	// add them. use(fw): the record to go on with
	function tablesNotice(fw, use) {
		if (fw[field] === "filled") return h("p", { class: "small muted" }, text.filled());
		if (fw[field] !== "skipped") return null;
		return h("div", { class: "notice info" }, h("p", {}, text.skipped()),
			button(text.add(), () => use({ ...fw, [field]: "empty" }), { quiet: true }));
	}

	// Before the install step, for an image with room and no tables: their file, or on without the voice. As a notice
	// beside the install button it was missed. {view, skip: the step's button}; null when there is nothing to ask
	function tablesStep(fw, use) {
		if (fw[field] !== "empty") return null;
		const status = h("div");
		let left = false;		// a file still being read when the step was left changes nothing
		const go = (next) => {
			if (left) return;
			left = true;
			use(next);
		};
		const view = panel(text.title(), h("p", {}, text.text()),
			h("p", {}, h("a", { href: url, target: "_blank", rel: "noopener" }, text.get())),
			filePicker(text.pick(), accept, async (f) => {
				try {
					const block = await read(f.data);
					if (left) return;
					await putBlob(store, block);
					go(fill(fw, block));
				} catch (e) {
					status.replaceChildren(notice(e.message || String(e), "bad"));
				}
			}), status);
		return { view, skip: button(text.skip(), () => go({ ...fw, [field]: "skipped" })) };
	}

	return { pack, room, merge, withTables, tablesNotice, tablesStep };
}
