// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The page of what the radio heard (templates/radio_files.html). The pictures carry their credit in a band under them,
// never over them

import { readFiles, clearFiles, writeBook, checkBook, BOOK_LIMITS, localText, csv, adif, farthest, band, rgba } from "./radio-files.js?v=60ee5f14a7";
import { Link, SerialStream, RFOUNDRY_USB, CABLES, browserErrorKey, probe, serialApi, serialSupported } from "./flasher/link.js?v=60ee5f14a7";
import { download, h } from "./flasher/dom.js?v=60ee5f14a7";
import { page } from "./i18n.js?v=60ee5f14a7";

const { t } = page;
const $ = (id) => document.getElementById(id);
const read = $("files-read"), status = $("files-status"), home = $("files-home"), clear = $("files-clear").querySelector("button");
const write = $("files-groups-write");
const SITE = "pyopower.github.io/M17Forge", SCALE = 4, BAND = 44;
let port, files = { log: [], pictures: [], groups: [] }, was = [];	// was: the groups as they were read

const say = (key, args) => { status.textContent = t(`tools.files.status.${key}`, args); };
const stamp = () => new Date().toISOString().slice(0, 10);

function credit(g, w, y, text) {
	g.fillStyle = "#111820";
	g.fillRect(0, y, w, BAND);
	g.textBaseline = "middle";
	g.fillStyle = "#ffffff";
	g.font = "bold 18px sans-serif";
	g.fillText("M17Forge", 12, y + BAND / 2);
	const x = 24 + g.measureText("M17Forge").width;
	g.font = "15px sans-serif";
	g.fillStyle = "#b8c4d0";
	g.fillText(text, x, y + BAND / 2, w - x - 12);
}

function canvas(w, height) {
	const c = h("canvas", {});
	c.width = w;
	c.height = height;
	return c;
}

const save = (c, name) => c.toBlob(async (b) => download(name, new Uint8Array(await b.arrayBuffer()), "image/png"), "image/png");

function drawPicture(p) {
	const small = canvas(p.w, p.h), c = canvas(p.w * SCALE, p.h * SCALE + BAND), g = c.getContext("2d");
	small.getContext("2d").putImageData(new ImageData(rgba(p), p.w, p.h), 0, 0);
	g.drawImage(small, 0, 0, p.w * SCALE, p.h * SCALE);
	credit(g, c.width, p.h * SCALE, [`SSTV ${p.mode}`, `${(p.hz / 1e6).toFixed(3)} MHz`, localText(p.time), SITE].filter(Boolean).join(" · "));
	return c;
}

function showPictures() {
	$("files-pictures").querySelector("div").replaceChildren(...files.pictures.map((p, i) => {
		const c = drawPicture(p), name = `m17forge-sstv-${(localText(p.time) || String(i + 1)).replace(/[ :]/g, "-")}.png`;
		const b = h("button", { class: "btn", type: "button" }, t("tools.files.save"));
		b.addEventListener("click", () => save(c, name));
		return h("figure", {}, c, b);
	}));
	$("files-pictures").hidden = !files.pictures.length;
}

const locator = () => home.value.trim().toUpperCase();
const homeOk = () => /^[A-R]{2}[0-9]{2}$/.test(locator());

function showLog() {
	const { log } = files;
	$("files-log").hidden = !log.length;
	$("files-count").textContent = t("tools.files.count", { n: log.length, calls: new Set(log.map((r) => r.call)).size });
	$("files-card").disabled = !homeOk() || !farthest(log, locator(), 1).length;
}

function card() {
	const best = farthest(files.log, locator(), 8), w = 800, top = 96, row = 46, c = canvas(w, top + best.length * row + 16 + BAND), g = c.getContext("2d");
	g.fillStyle = "#0b1016";
	g.fillRect(0, 0, w, c.height);
	g.textBaseline = "middle";
	g.fillStyle = "#ffffff";
	g.font = "bold 30px sans-serif";
	g.fillText(t("tools.files.card_title"), 24, 48, w - 48);
	for (const [i, r] of best.entries()) {
		const y = top + i * row + row / 2;
		g.font = "bold 24px monospace";
		g.fillStyle = "#4ade80";
		g.fillText(r.call, 24, y);
		g.fillStyle = "#b8c4d0";
		g.font = "22px monospace";
		g.fillText(`${r.grid}  ${band(r.hz)}  ${r.snr} dB`, 250, y);
		g.fillStyle = "#ffffff";
		g.font = "bold 24px monospace";
		const d = `${r.km} km`;
		g.fillText(d, w - 24 - g.measureText(d).width, y);
	}
	credit(g, w, c.height - BAND, `${t("tools.files.card_by")} · ${SITE}`);
	return c;
}

// --- TETRA's groups: a row each, its boxes written to the group as they change ---

function groupRow(g) {
	const box = (label, value, put, attrs = {}) => {
		const i = h("input", { type: "text", value, "aria-label": t(`tools.files.groups.${label}`), autocomplete: "off", ...attrs });
		i.addEventListener("input", () => put(i.value.trim()));
		return h("td", {}, i);
	};
	const number = (s) => (/^\d+$/.test(s) ? Number(s) : NaN);
	const del = h("button", { class: "btn", type: "button" }, t("tools.files.groups.delete"));
	const row = h("tr", {},
		box("number", g.ssi || "", (s) => { g.ssi = number(s); }, { inputmode: "numeric", maxlength: 8, size: 9 }),
		box("name", g.name, (s) => { g.name = s; }, { maxlength: BOOK_LIMITS.name, size: 13 }),
		box("network", g.mcc ? `${g.mcc}/${g.mnc}` : "", (s) => {
			const [mcc, mnc, more] = s.split("/");
			[g.mcc, g.mnc] = s === "" ? [0, 0] : more === undefined ? [number(mcc), number(mnc ?? "")] : [NaN, NaN];
		}, { maxlength: 10, size: 10, placeholder: "214/1" }),
		h("td", {}, del));
	del.addEventListener("click", () => {
		files.groups.splice(files.groups.indexOf(g), 1);
		row.remove();
	});
	return row;
}

function showGroups(known) {
	$("files-groups").hidden = !known;
	$("files-groups-list").replaceChildren(...files.groups.map(groupRow));
}

$("files-groups-add").addEventListener("click", () => {
	const g = { ssi: 0, mcc: 0, mnc: 0, name: "" }, row = groupRow(g);
	files.groups.unshift(g);
	$("files-groups-list").prepend(row);
	row.querySelector("input").focus();
});

const copy = (groups) => groups.map((g) => ({ ...g }));

write.addEventListener("click", () => {
	const wrong = checkBook(files.groups);
	if (wrong) return say("failed", { error: t(`tools.files.groups.err.${wrong}`) });
	return withRadio(async (link) => {
		say("writing");
		const got = await writeBook(link, files.groups, was);
		if (!got) return say("unsupported");
		if (got.error) return say("failed", { error: t(`tools.files.groups.err.${got.error}`) });
		files.groups = got.groups;
		was = copy(got.groups);
		showGroups(true);
		return say("written");
	});
});

function show() {
	showPictures();
	showLog();
	$("files-clear").hidden = !files.log.length && !files.pictures.length;
}

// work(link) with the radio, its errors on the page
async function withRadio(work) {
	let stream;
	read.disabled = clear.disabled = write.disabled = true;
	try {
		if (!serialSupported()) throw new Error(t("flash.err.no_serial"));
		say("connecting");
		port ||= await serialApi().requestPort({ filters: [RFOUNDRY_USB, ...CABLES] });
		stream = await SerialStream.open(port);
		const link = new Link(stream);
		if (!await probe(link)) throw new Error(t("tools.files.status.not_found"));
		await work(link);
	} catch (error) {
		const key = error.translationKey || browserErrorKey(error);
		port = undefined;
		say("failed", { error: key ? t(key) : error.message });
	} finally {
		if (stream) await stream.close();
		read.disabled = clear.disabled = write.disabled = false;
	}
}

read.addEventListener("click", () => withRadio(async (link) => {
	say("reading", { n: 0 });
	const got = await readFiles(link, (a, b) => say("reading", { n: Math.round(a * 100 / b) }));
	files = got || { log: [], pictures: [], groups: [] };
	was = copy(files.groups);
	show();
	showGroups(!!got);
	say(!got ? "unsupported" : got.log.length || got.pictures.length || got.groups.length ? "done" : "empty");
}));

clear.addEventListener("click", () => {
	if (!globalThis.confirm(t("tools.files.clear_ask"))) return;
	withRadio(async (link) => {
		await clearFiles(link);
		say("cleared");
		$("files-clear").hidden = true;
	});
});

home.addEventListener("input", showLog);
$("files-csv").addEventListener("click", () => download(`m17forge-ft8-${stamp()}.csv`, new TextEncoder().encode(csv(files.log, locator())), "text/csv"));
$("files-adif").addEventListener("click", () => download(`m17forge-ft8-${stamp()}.adi`, new TextEncoder().encode(adif(files.log)), "text/plain"));
$("files-card").addEventListener("click", () => save(card(), `m17forge-ft8-${stamp()}.png`));
