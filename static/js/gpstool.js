// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The GPS start page (templates/gps_start.html)

import { parseOrbits, startGps, gpsGiven } from "./gps-radio.js?v=60ee5f14a7";
import { Link, SerialStream, RFOUNDRY_USB, CABLES, browserErrorKey, probe, serialApi, serialSupported } from "./flasher/link.js?v=60ee5f14a7";
import { page } from "./i18n.js?v=60ee5f14a7";

const { t } = page;
const $ = (id) => document.getElementById(id);
const here = $("gps-here"), lat = $("gps-lat"), lon = $("gps-lon"), send = $("gps-send"), status = $("gps-status");
let alt = NaN;

const say = (key, args) => { status.textContent = t(`tools.gps.status.${key}`, args); };
const wait = (ms) => new Promise((r) => { setTimeout(r, ms); });

const hour = (s) => new Date(s * 1000).toLocaleString([], { weekday: "short", hour: "2-digit", minute: "2-digit" });

function place() {
	const a = lat.valueAsNumber, b = lon.valueAsNumber;
	return Math.abs(a) <= 90 && Math.abs(b) <= 180 ? { lat: a, lon: b, alt } : null;
}

function ready() {
	send.disabled = !place();
}

for (const field of [lat, lon]) field.addEventListener("input", () => { alt = NaN; ready(); });

here.addEventListener("click", () => {
	if (!navigator.geolocation) { say("no_place"); return; }
	say("locating");
	here.disabled = true;
	navigator.geolocation.getCurrentPosition(({ coords }) => {
		lat.value = coords.latitude.toFixed(4);
		lon.value = coords.longitude.toFixed(4);
		alt = coords.altitude ?? NaN;
		here.disabled = false;
		ready();
		say("ready");
	}, () => { here.disabled = false; say("no_place"); }, { timeout: 20000, maximumAge: 600000 });
});

async function orbits() {
	try {
		const r = await fetch(new URL("../../data/gps-eph.bin", import.meta.url).href, { cache: "no-store" });
		return r.ok ? parseOrbits(new Uint8Array(await r.arrayBuffer())) : { orbits: [] };
	} catch (e) {
		return { orbits: [] };
	}
}

send.addEventListener("click", async () => {
	const at = place();
	let stream;
	if (!at) return;
	send.disabled = here.disabled = true;
	try {
		if (!serialSupported()) throw new Error(t("flash.err.no_serial"));
		say("connecting");
		const port = await serialApi().requestPort({ filters: [RFOUNDRY_USB, ...CABLES] });
		const { orbits: sets, until } = await orbits();
		stream = await SerialStream.open(port);
		const link = new Link(stream);
		if (!await probe(link)) throw new Error(t("tools.gps.status.not_found"));
		const { info, sent } = await startGps(link, at, sets, (n) => say("sending", { n }));
		if (!sent) {
			say("done_place");
		} else if (!info.running) {
			say("gps_off");
		} else {
			say("giving");
			const after = await gpsGiven(link, wait);
			say(after?.given ? "done" : "kept", { n: after?.given, until: hour(until) });
		}
	} catch (error) {
		const key = error.translationKey || browserErrorKey(error);
		say("failed", { error: key ? t(key) : error.message });
	} finally {
		if (stream) await stream.close();
		here.disabled = false;
		ready();
	}
});
ready();
