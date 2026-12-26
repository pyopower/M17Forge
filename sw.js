// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Codeplug Editor's service worker: keeps the editor in this browser so it opens without an internet connection
// (docs/dev/codeplug-editor.md "As an app"). The site build (site/rfoundrysite/pwa.py) fills in BUILD and FILES.
//
// Only the files in FILES are answered here; the rest of the site goes to the network as if there were no worker.
// The editor's page and data come from the network first, so an online visit always gets the current release, and
// from the cache when there is no network or it doesn't answer soon. Scripts and styles carry their version in the
// address (?v=), so the cached copy is always the right one.

const BUILD = "6ddebf09 2026-12-26T12:33:32Z";
const FILES = {
 "codeplug/": "sha256-bJ6M4j9+p+fjKvbjuy2kc26aFcNlsG1Uc3cxCtc45UM=",
 "codeplug/manifest.webmanifest": "sha256-YYs7AYgGzby/2baeepPSKVeWNtE7QxKacULOBEiysCU=",
 "data/radios.json": "sha256-Y64jb+qTK7CSr+Em5gu4DLobmIDOCSmtVKLMHWuYwA0=",
 "data/releases.json": "sha256-yb2jHbQflmRXQz6GaZeqZ0jYNDp4B0QnkCxl5BsBjgk=",
 "data/site.json": "sha256-ViRzafMfKneUyPYz58mDs7CPe9F8F/0e8H2Lw8LyAkw=",
 "es/codeplug/": "sha256-j+ZnuaLHKnpjpBEzjVm48buHX69zlE+Ka0PxL06fPqo=",
 "es/codeplug/manifest.webmanifest": "sha256-ZFRpqvQRGYE5s46MEx60e0XhyVGpDMoYGgs+WXdgY+Y=",
 "it/codeplug/": "sha256-PuNMndsEBUi5bHb7b62XDJ1Me3sLE5eq5nlQlq6+Tuk=",
 "it/codeplug/manifest.webmanifest": "sha256-EEzH/iVythh3Upfp36cmSNvZl1/WNyGErEDdNJd2lLs=",
 "static/css/site.css?v=c52b1618eb": "sha256-EFZkxx1vHGCkibVmagf8sVFqgJ6lcRqdnj0rsO8iiNI=",
 "static/css/tokens.css?v=c52b1618eb": "sha256-1DCvYSl5LmOJTsTFMxImmEsM37ZZELgyVSzH3QLlbqE=",
 "static/img/apple-touch-icon.png?v=c52b1618eb": "sha256-mjTvItyNnMAXnozdLcSyhgOqrFPjv6OnAEhUMPYf8Go=",
 "static/img/icon-32.png?v=c52b1618eb": "sha256-8k9+HqZceOMWPw3LxQNIjHiEJuKqmdiOW0mkSCo8TcU=",
 "static/img/icon.svg?v=c52b1618eb": "sha256-OTe1Ac/qrZFX1KQ8CKBBrYw+1R76tsn7gtAE2xyUh+c=",
 "static/js/codeplug/channelmodes.js?v=c52b1618eb": "sha256-TJqt6Zjn8QBkutGgdHEoqVRK5w5JNmcDFHusfaWxv7I=",
 "static/js/codeplug/chirp.js?v=c52b1618eb": "sha256-AemTSWAlXx4vmVnqiA9mAGAel6oNL32ZIQ5N6Xxm208=",
 "static/js/codeplug/chirp_img.js?v=c52b1618eb": "sha256-OMVbd6B6CnDDBqXTdeOsIat60ya6Jkh7Gh8mxGwpu2k=",
 "static/js/codeplug/csv.js?v=c52b1618eb": "sha256-I7bFliptOa4H58RFKqv15b7kg4Y0FIOeq34M5dev9t4=",
 "static/js/codeplug/detect.js?v=c52b1618eb": "sha256-BEWSX1j1LUmzKWvaqOZ6RRqTRRUdvirsdO0kLrh5cy0=",
 "static/js/codeplug/fakecps.js?v=c52b1618eb": "sha256-d/NZmBdtNd4Ms8jhUz3Pxo9MCwZFtZF/1Tj4CbWshI0=",
 "static/js/codeplug/fastlink.js?v=c52b1618eb": "sha256-ba3FOmQ7fjkhsg3yRUGmxyAQboVxffr4xnZ6mX2gfl8=",
 "static/js/codeplug/fields.js?v=c52b1618eb": "sha256-CmgBqM6gmE87cg04zOMDQfWSrtbcZCX5yGaVYMHYJnQ=",
 "static/js/codeplug/iddb.js?v=c52b1618eb": "sha256-PDSTVR6QzUwDLqQznQ3jK5T9wUQ0dj9s16mNj4hr2fM=",
 "static/js/codeplug/image.js?v=c52b1618eb": "sha256-KnAmGnJlmPuJTv2zZVbrNG8gtVwAraXyzMp9nk6GNJs=",
 "static/js/codeplug/kv.js?v=c52b1618eb": "sha256-gKzVuT9435Scfjqan46LlluKTrklmrIKZecnkKF0s3I=",
 "static/js/codeplug/merge.js?v=c52b1618eb": "sha256-tJV4b1HWRVhSP7ljoGylsgoa3DqT8ESwFuSPOYE3RNQ=",
 "static/js/codeplug/mode_aes.js?v=c52b1618eb": "sha256-zEHemqtgVhX8T6qYSTkn7ns3q+2pJds0GzJi6KmbJX4=",
 "static/js/codeplug/mode_dstar.js?v=c52b1618eb": "sha256-xrFUJOfDoiaVR+prEtUoerK+jtbbNhwUuyj0+8t6apA=",
 "static/js/codeplug/mode_m17.js?v=c52b1618eb": "sha256-BJC+aE0NKEpnCsNLcuiVSu5xpXOMHpJIRZI644NlO94=",
 "static/js/codeplug/mode_nxdn.js?v=c52b1618eb": "sha256-1ZaHD7Y1dnUZ/MkiR1V0B2Sc2lxCHzObNgn1ZcIOT5s=",
 "static/js/codeplug/mode_p25.js?v=c52b1618eb": "sha256-0ID16+dK0ZQTMngIFlo590h+HepuMibm50oGLSa3X1M=",
 "static/js/codeplug/mode_pocsag.js?v=c52b1618eb": "sha256-R00qPtm6WC2rpcGMGTgXw0ZxWQTTSTgw/rHwNebz918=",
 "static/js/codeplug/mode_t3.js?v=c52b1618eb": "sha256-ZjBHMBIW7FCeo+jwuCYqK1zZEqJXvQZ+00OtC9UpNEc=",
 "static/js/codeplug/mode_tetra.js?v=c52b1618eb": "sha256-CEmudyh7SRklWhjTEB1cjnRmks4OrqFM8s5lwRrdm2A=",
 "static/js/codeplug/mode_ysf.js?v=c52b1618eb": "sha256-QE2B6XITRAaIiIJNqFtpErLI4JkYu0OZYnrv8uOqwis=",
 "static/js/codeplug/modebytes.js?v=c52b1618eb": "sha256-hQYPXSmQV19ZT91c1RxbznjyoxnKgOBPMwcFMmgS4qg=",
 "static/js/codeplug/model.js?v=c52b1618eb": "sha256-S5VAiSDOEP0YiN3To/bu5oqDUFikGBIFkCAXFJBkYD4=",
 "static/js/codeplug/modes.js?v=c52b1618eb": "sha256-ABr/lJtSF1h8lGVpMvYQU9a6zxbgUnFMPiWlRDefaL0=",
 "static/js/codeplug/qdmr.js?v=c52b1618eb": "sha256-soDsp4p9nB4z8QWiZfP8elqQDeyBHa2PEE+g13B6Q/Y=",
 "static/js/codeplug/qdmrmodes.js?v=c52b1618eb": "sha256-4oDAwbySyzCjGC+jUvCIZPDldzwJFEB+eHlvEGGs3zc=",
 "static/js/codeplug/records.js?v=c52b1618eb": "sha256-Cz55jPaeCNsnpmH92s1zjt0aHw0sqU5VzAN7YoiglKE=",
 "static/js/codeplug/sources/output.js?v=c52b1618eb": "sha256-3qkiGqZM3vmU9I3Wn3+lyWjwlcN/x5RP3dU8mFERNSg=",
 "static/js/codeplug/sources/radioid.js?v=c52b1618eb": "sha256-z/gVapdxKYhg/eUnDwlJxZ7ZHGYU7EBnQ+Psgw1RIS4=",
 "static/js/codeplug/sources/regions.js?v=c52b1618eb": "sha256-TK8sCBLRKM88W097UTV47aAPW2Y0W7fHhDeYVNaNOk0=",
 "static/js/codeplug/stock_baofeng.js?v=c52b1618eb": "sha256-5OhFmzgCXEoMbcPXvlR3fUCzBv6X2epxq1Ahu/FpPn0=",
 "static/js/codeplug/stock_tyt.js?v=c52b1618eb": "sha256-xa0dLJi9OZXReSlAZrHLRYvzXCp3mb5RulgtZxX7mOs=",
 "static/js/codeplug/tetra.js?v=c52b1618eb": "sha256-Wh8nPS6WHX+2hRs5VowroxNldSV463prs9p7aZy98u0=",
 "static/js/codeplug/transport.js?v=c52b1618eb": "sha256-CwYr7UEcDmWeSnzkqpQtfSKmI9Uk/pMbfRi5ocNaGxM=",
 "static/js/codeplug/yaml.js?v=c52b1618eb": "sha256-ybjNKEpexsJTY4m9ueKKmI8MON4UEZyx2GYVBs2+m1A=",
 "static/js/diag.js?v=c52b1618eb": "sha256-nRLW5sSY/+pZaHz9O7z22rPuzNL/WmoT5sX/oqytEOw=",
 "static/js/editor/app.js?v=c52b1618eb": "sha256-YPf/wF/4r5JxwzPIDiDf2GT8+RicWk7Wag5DvAoKMMM=",
 "static/js/editor/chirppart.js?v=c52b1618eb": "sha256-P1e40tOsAQUPxWtn76SkWmyK4xp7hx976Gb+C7MiWFQ=",
 "static/js/editor/combo.js?v=c52b1618eb": "sha256-NXb3/2PnI8IPyRkGsnBje79xR3pinXnI66+EYxqdlTU=",
 "static/js/editor/contactspart.js?v=c52b1618eb": "sha256-6eENUW2nY21omheI6UmDiDozqLGGcADbQ/k2i0l/hTU=",
 "static/js/editor/csvpart.js?v=c52b1618eb": "sha256-v0hUYP7P+Y1faaaVaG9PSjUxnx9V99ZiIz43TfVA5GM=",
 "static/js/editor/extensions.js?v=c52b1618eb": "sha256-8bEn3yAFyXMBiCnGt8Jwi4MK3ueRnwTRiJZMSfclaB8=",
 "static/js/editor/files.js?v=c52b1618eb": "sha256-+cd6UuxzQJfbeu7zsU+SbPfSqQHOr9qcp4hTthWn47I=",
 "static/js/editor/grid.js?v=c52b1618eb": "sha256-1f6h4b8YMJ/sap3heUgQha+Ub07ZLySoL/+CyCdhkE8=",
 "static/js/editor/installapp.js?v=c52b1618eb": "sha256-9HDnk+idoIjifUeKhLshjnsaARPrLkRY6Z4OQ/OZSXA=",
 "static/js/editor/modefields.js?v=c52b1618eb": "sha256-exWSYK1HDDuPffWg40PDLeFWaMhqeRo5Hw5Oi8OFB2c=",
 "static/js/editor/modesview.js?v=c52b1618eb": "sha256-NrQ5fDL/BgbpoXGA3XzzAPAnCpsCWCynLYi6n6loaas=",
 "static/js/editor/parts.js?v=c52b1618eb": "sha256-NaYext0Unki/UlJmd6EnMW9X5Y72PHl1JD+YojNB/14=",
 "static/js/editor/qdmrpart.js?v=c52b1618eb": "sha256-kHmffIH8HsblarFidxqTs8kLGlCUC3A4GaYsyMN4aIg=",
 "static/js/editor/undo.js?v=c52b1618eb": "sha256-V0v74WtLEN1bRnvU6BiJaYYLBLIMVcz8oO3JvTMB5nc=",
 "static/js/editor/views.js?v=c52b1618eb": "sha256-JZuX5+Jr3EGQoeHjz13STboT/hOqI5g1OmwC8rZy7TQ=",
 "static/js/flasher/adapter.js?v=c52b1618eb": "sha256-fx61EmPqucibGnmNc/yLZWpxwkJMIJ1Uh9UOhZazcnI=",
 "static/js/flasher/backup.js?v=c52b1618eb": "sha256-C5czs6L2zyp0b3aAHwxhDQaY/e4pTjrOOOWkO0/vQmI=",
 "static/js/flasher/bytes.js?v=c52b1618eb": "sha256-sT3Ly8msTu1Gx66ddzCkZPsDTF3WDdNVYcn3aUllGzU=",
 "static/js/flasher/dom.js?v=c52b1618eb": "sha256-iwbuHhI8C2fW4gblRFaW3CnGTNve60P7ZMIXOO+hBgA=",
 "static/js/flasher/f4stub.js?v=c52b1618eb": "sha256-nuq60Un8QWRf9dtQmvp5pYRz2LWaFBiqev8atirEQFQ=",
 "static/js/flasher/link.js?v=c52b1618eb": "sha256-zhyq8rKF/pqLa2yBk+tuqmtfWFo22VEV9Y62XXtkcSY=",
 "static/js/flasher/lz4.js?v=c52b1618eb": "sha256-BHvy5sFJ781puJ+CJGz8Qlj3isCZgB5qWh8AZXfBcgA=",
 "static/js/flasher/netmode.js?v=c52b1618eb": "sha256-7kcN4QJ/hfPOLhz5Tq0CSDYsdJVfXwOer0yCvVagYH8=",
 "static/js/flasher/protect.js?v=c52b1618eb": "sha256-HBES6RLiFYS8GiWRmmQ07/+Js0fDevG8y6c/NipwTTc=",
 "static/js/flasher/readers.js?v=c52b1618eb": "sha256-kqgtHG8JArhWCVlmBfCuIXNBhXmcFZRNXeAGMyJOkv8=",
 "static/js/flasher/stub.js?v=c52b1618eb": "sha256-J8Ne8h6kzkjiYpMV9Gl2JqnrGQPVMOpmPYRmH2DTdPI=",
 "static/js/flasher/usbserial.js?v=c52b1618eb": "sha256-Fxm2MqXsU6x2Bzpfl8iOil76SiEItagFFdAKqdaaAk8=",
 "static/js/flasher/version.js?v=c52b1618eb": "sha256-dAWP2yuaKufGFFMT1nHtyATA/ky1Roy0H8fRSajSsAc=",
 "static/js/flasher/zip.js?v=c52b1618eb": "sha256-jkXOjnnOmOVW8B1BevQh+KlzVfHS01LsK8qKYmvODjM=",
 "static/js/i18n.js?v=c52b1618eb": "sha256-wOorTP0V94vpgSyfpZyIUpMFTCh2gfxKl5JN0jQv6dE=",
 "static/js/langhint.js?v=c52b1618eb": "sha256-7gA+UyYWs6LVVosMT3hmeaVLruyb4spWz1g4smf8YcE=",
 "static/js/problemreport.js?v=c52b1618eb": "sha256-oJo63YyEJjqAh497P1ytcx+SBXtr1Y+0AdU7kSaUd8E=",
 "static/js/report.js?v=c52b1618eb": "sha256-PMvMA036EDgxAhgDkHQuUpOA31t3dV23IUXv00ew+1U=",
 "static/js/share.js?v=c52b1618eb": "sha256-WG/b+ecTxmrAc4HEyuiAzXksJWaI8xPRaszqUcFCcRA=",
 "static/js/site.js?v=c52b1618eb": "sha256-aXRoqbG/WViBI6vvueXJPeBOfZl8tekqRCIZv4Yn+Fc=",
 "static/vendor/tom-select/tom-select.complete.min.js?v=c52b1618eb": "sha256-XBMV/o5ix7k0LL+CxNVFS4Orl9UHoumAPbrvckM0OLw=",
 "static/vendor/tom-select/tom-select.default.css?v=c52b1618eb": "sha256-hwZl25B4EX9LemUA8SuHd3O2KHj/f/2sDcFHa+s1CKw=",
 "zh/codeplug/": "sha256-7rbVbfCfWQ7mheH/yMAcriDTEpuePUC1kMIkB8kRF50=",
 "zh/codeplug/manifest.webmanifest": "sha256-jJLHaT9Fg9yHVeZAqnURcQX7oDgF8KvYYzW15hu1III="
};	// address under the site root: integrity

const PREFIX = "m17forge-cps:";	// the origin may hold other sites' caches
const CACHE = PREFIX + BUILD;
const ROOT = self.registration.scope;
const NETWORK_WAIT_MS = 4000;

// All or nothing, and each file checked against the build: a host still serving some of the last release's files
// fails the install, which the browser tries again later
self.addEventListener("install", (ev) => {
	ev.waitUntil((async () => {
		const cache = await caches.open(CACHE);
		try {
			await cache.addAll(Object.entries(FILES).map(([url, integrity]) => new Request(ROOT + url, { integrity, cache: "reload" })));
		} catch (e) {
			await caches.delete(CACHE);
			throw e;
		}
	})());
});

self.addEventListener("activate", (ev) => {
	ev.waitUntil((async () => {
		for (const name of await caches.keys()) {
			if (name.startsWith(PREFIX) && name !== CACHE) await caches.delete(name);
		}
	})());
});

// From the page (editor/installapp.js): which build this is, and to take over from the one before
self.addEventListener("message", (ev) => {
	if (ev.data === "build") ev.ports[0]?.postMessage(BUILD);
	if (ev.data === "activate") ev.waitUntil(self.skipWaiting());
});

// A request's entry in FILES, or null
function fileOf(request) {
	if (request.method !== "GET" || !request.url.startsWith(ROOT)) return null;
	const url = new URL(request.url);
	const path = (url.origin + url.pathname).slice(ROOT.length);
	if (request.mode === "navigate") {
		// the page under any of its addresses, whatever its query
		const page = path.replace(/index\.html$/, "").replace(/([^/])$/, "$1/");
		return page in FILES ? page : null;
	}
	return path + url.search in FILES ? path + url.search : null;
}

async function networkFirst(request, kept) {
	// past the browser's own cache, which may hold the last release's page for minutes
	const network = fetch(request.url, { cache: "no-cache", redirect: request.mode === "navigate" ? "manual" : "follow" });
	network.catch(() => {});	// may fail after the wait is over
	let timer;
	const late = new Promise((resolve) => { timer = setTimeout(resolve, NETWORK_WAIT_MS); });
	try {
		const r = await Promise.race([network, late]);
		// a redirect is the browser's to follow
		if (r && (r.ok || r.type === "opaqueredirect")) return r;
	} catch { /* no network */ } finally {
		clearTimeout(timer);
	}
	return (await kept()) || network;
}

self.addEventListener("fetch", (ev) => {
	const file = fileOf(ev.request);
	if (file === null) return;
	const kept = async () => {
		// without its slash the page's relative links would miss: to the right address, as the host does
		if (ev.request.mode === "navigate" && !/\/(index\.html)?$/.test(new URL(ev.request.url).pathname)) return Response.redirect(ROOT + file);
		return (await caches.open(CACHE)).match(ROOT + file);
	};
	if (file.includes("?v=")) ev.respondWith(kept().then((r) => r || fetch(ev.request)));
	else ev.respondWith(networkFirst(ev.request, kept));
});
