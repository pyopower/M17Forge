// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// A pasted list of traffic keys (the system form, modesview.js): one key a line, "key ID, algorithm, key", or "key ID,
// key" in a table with one algorithm. Read against the table's own columns, so every mode with keys takes one. An error
// names the line and never repeats what is in it.

import { parseSpec, formatSpec, label } from "./modefields.js?v=60ee5f14a7";

const SHOWN = 8;	// errors listed; the rest are counted

// An algorithm's name as people write it: "AES-256", "aes 256" and "AES" are one
const plain = (s) => {
	const x = String(s).toUpperCase().replace(/[^\p{L}\p{N}]/gu, "");
	return x === "AES" ? "AES256" : x;
};
// The names a choice goes by: as the page shows it, and in English (its i18n key's last part)
const names = (t, text) => [plain(label(t, text)), plain(String(text).split(".").pop())];

const columnsOf = (traffic, row) => traffic.columns.map((col) => col.forRow?.(row) ?? col);
const identityOf = (traffic, key) => traffic.identity?.(key) ?? key.id;

// The ID in a row of the table as it stands, typed text included; null while it isn't one
function rowId(traffic, row, t) {
	const col = traffic.columns.find((c) => c.key === "id");
	const raw = row._text?.id ?? formatSpec(col, row.id, t);
	const res = raw.trim() ? parseSpec(col, raw, t) : { error: true };
	return res.error ? null : res.value;
}

// text read against the table's rows: {rows: the table with the list in it, added, replaced, same, errors: [text],
// more: errors not listed}. The rows given are left alone
export function readKeyList(text, traffic, rows, t) {
	const alg = traffic.columns.find((c) => c.type === "select");
	const out = rows.map((r) => ({ ...r }));
	const at = new Map();
	out.forEach((r, i) => {
		const id = rowId(traffic, r, t);
		if (id != null) at.set(identityOf(traffic, { ...r, id }), i);
	});
	const seen = new Set(), errors = [];
	let added = 0, replaced = 0, same = 0, first = true;
	String(text).replace(/^\uFEFF/, "").split(/\r\n|\r|\n/).forEach((line, n) => {
		const fields = line.split(/[,;\t]/).map((x) => x.trim().replace(/^"(.*)"$/, "$1").trim());
		while (fields.length && !fields.at(-1)) fields.pop();	// a spreadsheet's empty cells
		if (!fields.length) return;
		const heading = first && fields[0] && !/\d/.test(fields[0]);
		first = false;
		if (heading) return;
		const bad = (why) => errors.push(t("editor.keylist.line", { n: n + 1, error: why }));
		// a table with one algorithm takes its name too, when it has one
		const one = !alg && fields.length === 3 && traffic.algorithm && plain(fields[1]) === plain(traffic.algorithm);
		if (one) fields.splice(1, 1);
		if (fields.length !== (alg ? 3 : 2)) return bad(t(alg ? "editor.keylist.fields3" : "editor.keylist.fields2"));
		const key = { ...traffic.defaults };
		if (alg) {
			const choice = alg.options().find(([, text]) => names(t, text).includes(plain(fields[1])));
			if (!choice) return bad(t("editor.keylist.algorithm", { list: alg.options().map(([, x]) => label(t, x)).join(", ") }));
			key[alg.key] = choice[0];
		}
		for (const col of columnsOf(traffic, key)) {
			if (col.type === "select") continue;
			const raw = col.key === "id" ? fields[0] : fields.at(-1);
			const res = raw || col.type === "hexbytes" ? parseSpec(col, raw, t) : { error: t("editor.err.range", { min: col.min, max: col.max }) };
			if (res.error) return bad(`${label(t, col.label)}: ${res.error}`);
			if (res.value === "") return bad(t("editor.err.hex_bytes", { n: col.bytes }));
			key[col.key] = res.value;
		}
		const id = identityOf(traffic, key);
		if (seen.has(id)) return bad(t("editor.nxdn.duplicate_key", { id: key.id }));
		seen.add(id);
		const i = at.get(id);
		if (i === undefined) {
			out.push(key);
			added++;
			return;
		}
		const secret = columnsOf(traffic, key).find((c) => c.secret);
		const was = parseSpec(secret, out[i]._text?.[secret.key] ?? formatSpec(secret, out[i][secret.key], t), t);
		if (!was.error && was.value === key[secret.key]) return void same++;
		const { _text, ...row } = out[i];
		out[i] = { ...row, ...key };
		replaced++;
	});
	if (out.length > traffic.max && added) errors.push(t("editor.keylist.full", { max: traffic.max }));
	return { rows: out, added, replaced, same, errors: errors.slice(0, SHOWN), more: Math.max(0, errors.length - SHOWN) };
}

// The "Paste a list" part under a system's key table: rows() its rows now, set(rows) puts the new ones in
export function keyListPart({ t, h, button }, traffic, rows, set) {
	const alg = traffic.columns.some((c) => c.type === "select");
	const box = h("textarea", { rows: 6, class: "members-list", spellcheck: "false", autocomplete: "off", autocapitalize: "off",
		"aria-label": t("editor.keylist.open"), placeholder: t(alg ? "editor.keylist.format3" : "editor.keylist.format2") });
	const says = h("div", { class: "small", role: "status" });
	const apply = button(t("editor.keylist.apply"), () => {
		const r = readKeyList(box.value, traffic, rows(), t);
		if (r.errors.length || !(r.added + r.replaced)) return;
		set(r.rows);
		box.value = "";		// the keys don't stay in view
		look();
		says.replaceChildren(h("p", {}, t("editor.keylist.done", r)));
	});
	const look = () => {
		if (!box.value.trim()) {
			says.replaceChildren();
			apply.disabled = true;
			return;
		}
		const r = readKeyList(box.value, traffic, rows(), t);
		apply.disabled = !!r.errors.length || !(r.added + r.replaced);
		says.replaceChildren(h("p", {}, t("editor.keylist.preview", r)),
			...r.errors.map((e) => h("p", { class: "ed-err" }, e)),
			...(r.more ? [h("p", { class: "ed-err" }, t("editor.keylist.more", { n: r.more }))] : []));
	};
	box.addEventListener("input", look);
	const body = h("div", {}, h("p", { class: "small muted" }, t(alg ? "editor.keylist.help3" : "editor.keylist.help2")), box, says, apply);
	body.hidden = true;
	look();
	const open = button(t("editor.keylist.open"), () => {
		body.hidden = !body.hidden;
		open.setAttribute("aria-expanded", String(!body.hidden));
		if (!body.hidden) {
			look();
			box.focus?.();
		}
	}, { quiet: true });
	open.setAttribute("aria-expanded", "false");
	return { open, body };
}
