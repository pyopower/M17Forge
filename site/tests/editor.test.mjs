// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Codeplug Editor's record forms (static/js/editor/views.js): what a field shows and what typing into it stores.
// Run with site/tests/run.sh.

import { test } from "node:test";
import assert from "node:assert/strict";

import { bulkColumns, bulkOptions, channelForm, columns, parseAreaKey } from "../static/js/editor/views.js";
import { empty } from "../static/js/codeplug/model.js";
import { newSystem } from "../static/js/codeplug/channelmodes.js";
import { KEYS } from "../static/js/codeplug/kv.js";
import { History } from "../static/js/editor/undo.js";
import { Grid } from "../static/js/editor/grid.js";
import { comboText } from "../static/js/editor/combo.js";

const t = (k) => (k === "editor.tot.default" ? "Radio Default" : k);
const field = (key) => channelForm(empty(), t).find((f) => f.key === key);

test("channel TX timeout: a list of the radio default and the 15 s steps the record stores", () => {
	const f = field("tot");
	assert.equal(f.type, "select");
	const opts = f.options({ tot: 0 });
	assert.deepEqual(opts[0], [0, "Radio Default"]);
	assert.deepEqual(opts.slice(1, 5).map(([v]) => v), [15, 30, 45, 60]);
	assert.equal(opts.length, 1 + 255);
	assert.deepEqual(opts.at(-1)[0], 3825);
	assert.deepEqual(opts.find(([v]) => v === 90), [90, "1:30 (90 s)"]);
	// the steps only: every import rounds up to them
	assert.ok(opts.every(([v]) => v % 15 === 0));
});

test("tone fields list every standard CTCSS tone and DCS code, and still take any valid tone typed", () => {
	const spec = field("txTone").combo({});
	const tones = spec.values;
	assert.equal(tones.length, 50 + 104 * 2);
	assert.ok(tones.includes("88.5") && tones.includes("D023N") && tones.includes("D754I"));
	assert.ok(field("rxTone").combo({}).values.includes("254.1"));
	const col = columns("channels", empty(), t).find((c) => c.key === "rxTone");
	assert.equal(col.combo({}).values.length, tones.length);
	// typed text: normalized when it is a tone (the list's "Use ..." row), refused otherwise ("Not a CTCSS tone ...")
	assert.equal(spec.accept("69.4"), "69.4");
	assert.equal(spec.accept("d23"), "D023N");
	assert.equal(spec.accept("none"), "");
	assert.equal(spec.accept("abc"), null);
	assert.equal(spec.accept("400"), null);
	assert.equal(spec.none, t("editor.none"));
	assert.equal(spec.use("69.4"), "editor.tone.use");
	assert.ok(spec.noMatch);
	const r = {};
	assert.equal(field("rxTone").parse(r, "rxTone", "69.4"), undefined);
	assert.equal(r.rxTone, "69.4");
});

test("an RX frequency in the air band or the broadcast band makes the channel RX only and names the band", () => {
	const freqs = channelForm(empty(), t).find((f) => f.key === "freqs").fields;
	const rx = freqs.find((f) => f.key === "rxHz");
	const typed = (s) => {
		const r = { rxHz: 446006250, txHz: 446006250, rxOnly: false };
		rx.parse(r, "rxHz", s);
		return r.rxOnly;
	};
	assert.deepEqual(["118.1", "98.5", "136.975", "145.5", "107.9"].map(typed), [true, true, true, false, true]);
	// TX goes to RX there, so no stray TX frequency stays behind; elsewhere TX is left as it was
	const tx = (s) => {
		const r = { rxHz: 446006250, txHz: 446006250, rxOnly: false };
		rx.parse(r, "rxHz", s);
		return r.txHz;
	};
	assert.deepEqual(["118.1", "145.5"].map(tx), [118100000, 446006250]);
	// the form's TX box and the RX/TX buttons are locked to RX while RX is in such a band
	const txField = freqs.find((f) => f.key === "txHz");
	const pair = channelForm(empty(), t).find((f) => f.key === "freqs");
	assert.equal(txField.follows, "rxHz");
	const off = () => false;
	assert.deepEqual(["121.5", "462.5625"].map((v) => [txField.disabled(null, () => v, off), pair.disabled(null, () => v, off)]), [[true, true], [false, false]]);
	// RX Only ticked outside those bands locks TX too (and the TX tone and power), but TX doesn't follow RX there
	const on = (k) => k === "rxOnly";
	const form = channelForm(empty(), t);
	assert.deepEqual(["power", "tot", "txTone", "vox", "toneBurst"].map((k) => form.find((f) => f.key === k).disabled(null, () => "462.5625", on)), [true, true, true, true, true]);
	assert.deepEqual(["power", "tot", "txTone", "vox", "toneBurst"].map((k) => form.find((f) => f.key === k).disabled(null, () => "462.5625", off)), [false, false, false, false, false]);
	assert.deepEqual([txField.disabled(null, () => "462.5625", on), txField.followsIf(() => "462.5625"), txField.followsIf(() => "121.5")], [true, false, true]);
	const note = channelForm(empty(), t).find((f) => f.key === "band");
	assert.deepEqual(["121.5", "88.1", "462.5625", "x"].map((v) => note.text(() => v)), ["editor.band.air", "editor.band.bcast", "", ""]);
	// the form's RX Only box follows the RX frequency as it is typed
	const rxOnly = field("rxOnly");
	assert.deepEqual(["121.5", "88.1", "462.5625", "x"].map((v) => rxOnly.implied(() => v)), [true, true, false, false]);
});

test("the channel table grays and locks TX, TX tone and power on an RX Only channel (#924)", () => {
	const cols = columns("channels", empty(), t);
	const na = (key, r) => cols.find((c) => c.key === key).readOnly(r);
	const ch = (rxOnly) => ({ rxHz: 146520000, txHz: 146520000, mode: "fm", rxOnly });
	assert.deepEqual(["txHz", "power", "txTone"].map((k) => [na(k, ch(true)), na(k, ch(false))]), [[true, false], [true, false], [true, false]]);
	// and blank there: no TX frequency, power or tone that the channel never uses
	const shown = (key, r) => {
		const c = cols.find((x) => x.key === key);
		return c.format(r[key], r);
	};
	assert.deepEqual(["txHz", "power"].map((k) => shown(k, ch(true))), ["", ""]);
	assert.deepEqual(shown("txHz", ch(false)), "146.520");
});

test("a TX frequency typed in the air or broadcast band is refused and the channel is left as it was (#924)", () => {
	const say = (k, p) => (k === "editor.err.tx_listen" ? `${p.mhz} MHz is not a supported transmit frequency.` : k);
	const ch = () => ({ rxHz: 146520000, txHz: 146520000, mode: "fm", rxOnly: false });
	const col = (key) => columns("channels", empty(), say).find((c) => c.key === key);
	const formTx = channelForm(empty(), say).find((f) => f.key === "freqs").fields.find((f) => f.key === "txHz");
	// the table and the form refuse it alike, with the same warning, and keep the old TX frequency and RX Only
	for (const typeTx of [(r, v) => col("txHz").set(r, v), (r, v) => formTx.parse(r, "txHz", v)]) {
		for (const [v, mhz] of [["121.5", "121.500"], ["98.1", "98.100"]]) {
			const r = ch();
			assert.equal(typeTx(r, v), `${mhz} MHz is not a supported transmit frequency.`);
			assert.deepEqual([r.txHz, r.rxOnly], [146520000, false]);
		}
		// a transmit frequency is taken as before
		const r = ch();
		assert.equal(typeTx(r, "146.55"), undefined);
		assert.deepEqual([r.txHz, r.rxOnly], [146550000, false]);
		// a TX frequency already there (an import) is kept when it isn't changed, so the form still saves
		const imported = { ...ch(), txHz: 121500000, rxOnly: true };
		assert.equal(typeTx(imported, "121.5"), undefined);
		assert.equal(imported.txHz, 121500000);
	}
	// an RX frequency in a listen band still makes the channel RX only with TX on RX
	const r = ch();
	assert.equal(col("rxHz").set(r, "121.5"), undefined);
	assert.deepEqual([r.rxHz, r.txHz, r.rxOnly], [121500000, 121500000, true]);
	// and the form's TX, following RX there, saves
	const w = ch();
	formTx.parse(w, "txHz", "121.5");
	assert.equal(w.txHz, 146520000);
	const rx = channelForm(empty(), say).find((f) => f.key === "freqs").fields.find((f) => f.key === "rxHz");
	rx.parse(w, "rxHz", "121.5");
	assert.equal(formTx.parse(w, "txHz", "121.5"), undefined);
	// an imported TX frequency in a listen band stays shown and open in the table, so it can be corrected there
	const tx = col("txHz");
	const imp = { ...ch(), txHz: 121500000, rxOnly: true };
	assert.deepEqual([tx.readOnly(imp), tx.format(imp.txHz, imp)], [false, "121.500"]);
	assert.equal(tx.set(imp, "146.55"), undefined);
	assert.deepEqual([imp.txHz, tx.readOnly(imp), tx.format(imp.txHz, imp)], [146550000, true, ""]);
});

test("the channel table shows the mode the radio uses in a receive-only band", () => {
	const mode = columns("channels", empty(), t).find((c) => c.key === "mode");
	assert.deepEqual([[118100000, "fm"], [98500000, "fm"], [146520000, "fm"], [118100000, "dmr"]].map(([rxHz, m]) => mode.format(m, { rxHz, mode: m })),
		["editor.mode.air", "editor.mode.bcast", "FM", "DMR"]);
});

test("Tier III channels expose the talk target and RX group list in the grid and form", () => {
	const model = empty();
	const contact = { number: 1, name: "TestGroup", id: 147862, type: "group" };
	const rxList = { number: 1, name: "Test groups", contacts: [contact] };
	model.contacts.push(contact);
	model.rxLists.push(rxList);
	const channel = { kind: 1, mode: "dmr" };
	const grid = columns("channels", model, t);
	const form = channelForm(model, t);
	for (const [key, entry] of [["contact", contact], ["rxList", rxList]]) {
		const column = grid.find((c) => c.key === key);
		const selector = form.find((f) => f.key === key);
		assert.equal(column.readOnly(channel), false);
		assert.equal(selector.show(channel), true);
		column.set(channel, entry);
		assert.equal(channel[key], entry);
		assert.equal(column.format(entry, channel), entry.name);
	}
	for (const key of ["colorCode", "timeslot"]) {
		assert.equal(grid.find((c) => c.key === key).readOnly(channel), true);
		assert.equal(form.find((f) => f.key === key).show(channel), false);
	}
});

test("Bulk Edit sets no names or numbers, and has nothing to set on zones and RX lists", () => {
	const keys = (table) => bulkColumns(table, empty(), t).map((c) => c.key);
	assert.deepEqual([keys("zones"), keys("rxLists")], [[], []]);
	assert.ok(keys("channels").includes("power"));
	assert.ok(!keys("channels").includes("name") && !keys("contacts").includes("number"));
	assert.ok(keys("contacts").includes("type"));
});

test("Bulk Edit gives DMR channels a system's key, takes it away, and refuses other modes", () => {
	const m = empty();
	const col = () => bulkColumns("channels", m, t).find((c) => c.key === "encryption");
	assert.equal(col(), undefined);		// no key to choose
	const sys = (name, keys) => Object.assign(newSystem(m, 5, name), { trafficKeys: keys });
	m.systems.push(sys("One", [{ id: 7, key: "11" }, { id: 7, algorithm: 0x21, key: "22" }]), sys("Two", [{ id: 7, key: "33" }]));
	const ch = (name, extra) => ({ name, mode: "dmr", kind: 0, rxOnly: false, colorCode: 3, ...extra });
	const a = ch("A"), b = ch("B", { rxOnly: true }), fm = ch("F", { mode: "fm" });
	m.channels.push(a, b, fm);
	const c = col();
	assert.deepEqual(c.options().map(([v, l]) => [v, l]), [["", "editor.none"], ["0:7", "One: AES-256 7"], ["0:263", "One: ARC4 7"], ["1:7", "Two: AES-256 7"]]);
	assert.ok(!JSON.stringify(c.options()).includes("33"));		// never the key itself
	assert.deepEqual([bulkOptions(c, [a, b], t).at, bulkOptions(c, [a, b], t).opts.length], [0, 4]);
	for (const r of [a, b]) assert.equal(c.set(r, "1:7"), undefined);
	assert.deepEqual([a.kind, a.system.name, a.params.id, a.tagTx, a.colorCode], [5, "Two", 7, true, 3]);
	assert.equal(b.tagTx, false);		// a receive-only channel stays so
	assert.equal(bulkOptions(c, [a, b], t).at, 3);
	c.set(a, "0:263");
	assert.deepEqual([c.get(a), a.system.name, a.params.id], ["0:263", "One", 263]);
	// different values: the list starts on an entry that changes nothing
	const mixed = bulkOptions(c, [a, b], t);
	assert.deepEqual([mixed.at, mixed.opts[0][0], mixed.opts.length], [0, undefined, 5]);
	assert.equal(c.set(fm, "1:7"), "editor.err.encryption_dmr");
	assert.deepEqual([fm.kind, fm.mode], [0, "fm"]);
	for (const r of [a, b]) c.set(r, "");
	assert.deepEqual([a.kind, a.mode, a.rxOnly, b.rxOnly, a.system], [0, "dmr", false, true, null]);
	// a radio without the mode: not offered
	assert.equal(bulkColumns("channels", m, t, { features: ["FM", "DMR"] }).find((x) => x.key === "encryption"), undefined);
});

test("a DMR channel's basic privacy: in its form and in Bulk Edit, not on FM or on a mode with keys of its own", () => {
	const m = empty(), c = bulkColumns("channels", m, t).find((x) => x.key === "privacy");
	const f = channelForm(m, t).find((x) => x.key === "privacy");
	const ch = (name, extra) => ({ name, mode: "dmr", kind: 0, privacy: 0, ...extra });
	const dmr = ch("D"), fm = ch("F", { mode: "fm" }), aes = ch("A", { kind: 5 }), t3 = ch("T", { kind: 1 });
	assert.deepEqual([dmr, fm, aes, t3].map((r) => !!f.show(r)), [true, false, false, true]);
	assert.deepEqual([c.options().length, c.options().at(-1)[0], f.options().length], [257, 255, 257]);
	assert.equal(c.set(dmr, 7), undefined);
	assert.equal(dmr.privacy, 7);
	for (const r of [fm, aes]) assert.equal(c.set(r, 7), "editor.err.encryption_dmr");
	assert.deepEqual([fm.privacy, aes.privacy], [0, 0]);
});

test("a Bulk Edit refused on one channel leaves the ones before it as they were", () => {
	const m = empty(), h = new History();
	m.systems.push(Object.assign(newSystem(m, 5, "One"), { trafficKeys: [{ id: 7, key: "11" }] }));
	m.channels.push({ name: "A", mode: "dmr", kind: 0, rxOnly: false }, { name: "F", mode: "fm", kind: 0, rxOnly: false });
	const [a] = m.channels, c = bulkColumns("channels", m, t).find((x) => x.key === "encryption");
	h.record(m);
	assert.equal(c.set(a, "0:7"), undefined);
	assert.ok(c.set(m.channels[1], "0:7"));
	h.cancel(m);
	assert.deepEqual([m.channels[0] === a, a.kind, a.rxOnly, "params" in a, h.canUndo], [true, 0, false, false, false]);
});

test("the table filter and sort take every column's text, numbers too", () => {
	// a bare Grid: shown() filters and sorts without the DOM
	const m = empty();
	m.contacts.push({ number: 12, name: "Local", id: 9, type: "group", timeslot: 0 }, { number: 3, name: "World", id: 91, type: "group", timeslot: 0 });
	const g = Object.assign(Object.create(Grid.prototype), { columns: columns("contacts", m, t), rows: m.contacts, filter: "", sort: null });
	for (const c of g.columns) for (const r of g.rows) assert.equal(typeof g.text(c, r), "string", c.key);
	g.filter = "12";
	assert.deepEqual(g.shown().map((r) => r.name), ["Local"]);
	g.filter = "";
	g.sort = { key: "number", dir: 1 };
	assert.deepEqual(g.shown().map((r) => r.number), [3, 12]);
});

// A stand-in for Tom Select with what the grid and the form use. blur(text) leaves the field as Tom Select does:
// the "before onBlur" hooks see the text, then the text is cleared and "blur" fires
function fakeTs(value, text) {
	const on = {}, before = [];
	const ts = {
		value, text, textOnBlur: "", isOpen: false, activeOption: null,
		wrapper: { addEventListener() {} }, control_input: {},
		getValue: () => ts.value, inputValue: () => ts.text,
		hook: (when, method, fn) => before.unshift(fn),
		on: (ev, fn) => (on[ev] ??= []).push(fn),
		focus() {}, open() {}, close() {}, destroy() {}, positionDropdown() {},
		blur() {
			for (const fn of before) fn();
			ts.text = "";
			for (const fn of on.blur ?? []) fn();
		},
	};
	// what combo() installs: the text the field held when it lost focus
	ts.hook("before", "onBlur", () => { if (ts.inputValue().trim()) ts.textOnBlur = ts.inputValue().trim(); });
	ts.on("focus", () => { ts.textOnBlur = ""; });
	ts.refocus = () => { for (const fn of on.focus) fn(); };
	return ts;
}

test("leaving a tone cell with text that isn't a tone leaves the cell as it was", () => {
	const m = empty();
	const g = Object.assign(Object.create(Grid.prototype), { columns: columns("channels", m, t), render() {}, moveTo() {} });
	const c = g.columns.find((x) => x.key === "rxTone"), spec = c.combo({});
	const td = { closest: () => null };
	const edit = (value, typed) => {
		const saved = [];
		g.onChange = (r, col, v) => { saved.push(v); };
		const ts = fakeTs(value, typed);
		g.editCombo(td, 0, 0, {}, c, ts, spec);
		ts.blur();
		return saved;
	};
	// an edit started by typing has no item: "xyz" (or a half-typed tone) used to save None over 88.5
	assert.deepEqual(edit("", "xyz"), []);
	assert.deepEqual(edit("", "8"), []);
	assert.deepEqual(edit("88.5", "q"), []);
	// a valid tone typed and not yet taken (the window lost focus) is saved; no text keeps the selected value
	assert.deepEqual(edit("", "d23"), ["D023N"]);
	assert.deepEqual(edit("88.5", ""), ["88.5"]);
});

test("the form saves the tone text left in the field, so text that isn't a tone gets its error", () => {
	const ts = fakeTs("88.5", "6.7");
	const input = { value: "88.5", tomselect: ts };
	assert.equal(comboText(input), "6.7");
	ts.blur();
	assert.equal(comboText(input), "6.7");
	// Tom Select's second onBlur, text already gone, keeps it; focusing the field again and leaving it empty drops it
	ts.blur();
	assert.equal(comboText(input), "6.7");
	ts.refocus();
	ts.blur();
	assert.equal(comboText(input), "88.5");
	assert.equal(comboText({ value: "100.0" }), "100.0");
	// what Save then does with "6.7": the tone's error, and the record keeps its tone
	const r = { rxTone: "88.5" };
	assert.ok(field("rxTone").parse(r, "rxTone", comboText({ value: "88.5", tomselect: fakeTs("88.5", "6.7") })));
	assert.equal(r.rxTone, "88.5");
});

test("Radio tab ARS server and IP gateway: empty is an absent key, 0 is off", () => {
	const typed = (s) => parseAreaKey(KEYS[0], s, (k, p) => `${k} ${p.min}-${p.max}`);
	for (const s of ["", " ", null]) assert.deepEqual(typed(s), { value: null }, JSON.stringify(s));
	assert.deepEqual(typed("0"), { value: 0 });
	assert.deepEqual(typed(" 3100500 "), { value: 3100500 });
	assert.deepEqual(typed("16776415"), { value: 16776415 });
	for (const s of ["16776416", "-1", "1.5", "abc"]) assert.deepEqual(typed(s), { error: "editor.err.range 0-16776415" }, s);
});
