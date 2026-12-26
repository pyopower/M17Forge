// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Codeplug Editor's service worker: keeps the editor in this browser so it opens without an internet connection
// (docs/dev/codeplug-editor.md "As an app"). The site build (site/rfoundrysite/pwa.py) fills in BUILD and FILES.
//
// Only the files in FILES are answered here; the rest of the site goes to the network as if there were no worker.
// The editor's page and data come from the network first, so an online visit always gets the current release, and
// from the cache when there is no network or it doesn't answer soon. Scripts and styles carry their version in the
// address (?v=), so the cached copy is always the right one.

const BUILD = "423cb4d4 2026-12-26T13:13:52Z";
const FILES = {
 "codeplug/": "sha256-djmNMMtssyqaB2BOEGCOAmBHzIYTEJrxSyaqT3xUQ3o=",
 "codeplug/manifest.webmanifest": "sha256-HkKorKcCdzZzekYAj0/tkiv8gJ0Afe5YpEXOyMOJuLc=",
 "data/radios.json": "sha256-Y64jb+qTK7CSr+Em5gu4DLobmIDOCSmtVKLMHWuYwA0=",
 "data/releases.json": "sha256-yb2jHbQflmRXQz6GaZeqZ0jYNDp4B0QnkCxl5BsBjgk=",
 "data/site.json": "sha256-WT80SuahDF2gv2QpFNInrXOccyJ12X55o55FEGOofes=",
 "es/codeplug/": "sha256-/iMwZdek2RzxDsOhCTWInvWLHFYQ1GVkelJT+Vl4P2U=",
 "es/codeplug/manifest.webmanifest": "sha256-YItHOLEZjAy6lN+7myF2uZK8sCTH5DKuiMPaAZc88gY=",
 "it/codeplug/": "sha256-OCbp4ad4GzzJag76YJpCe8r4pHXjtEIok7vjQhyOCS8=",
 "it/codeplug/manifest.webmanifest": "sha256-x3CQ1AphM1b3As+Z2odTx+jRwlRjBwUuOzalaaCSX48=",
 "static/css/site.css?v=e7e77489f4": "sha256-EFZkxx1vHGCkibVmagf8sVFqgJ6lcRqdnj0rsO8iiNI=",
 "static/css/tokens.css?v=e7e77489f4": "sha256-1DCvYSl5LmOJTsTFMxImmEsM37ZZELgyVSzH3QLlbqE=",
 "static/img/apple-touch-icon.png?v=e7e77489f4": "sha256-mjTvItyNnMAXnozdLcSyhgOqrFPjv6OnAEhUMPYf8Go=",
 "static/img/icon-32.png?v=e7e77489f4": "sha256-8k9+HqZceOMWPw3LxQNIjHiEJuKqmdiOW0mkSCo8TcU=",
 "static/img/icon.svg?v=e7e77489f4": "sha256-OTe1Ac/qrZFX1KQ8CKBBrYw+1R76tsn7gtAE2xyUh+c=",
 "static/js/codeplug/channelmodes.js?v=e7e77489f4": "sha256-p8NBs+0yXF8UNPbkn4/3I3/VTwww9aXWQNpPN4HCNic=",
 "static/js/codeplug/chirp.js?v=e7e77489f4": "sha256-tfYOgQjv0VeeJH2l1vr61QswyrQ/gmm1C6dAfYYEcdQ=",
 "static/js/codeplug/chirp_img.js?v=e7e77489f4": "sha256-7z7xvDEqZGhC+bP+eVFqlZDEbN4dXYVY+y7rZjxOEu4=",
 "static/js/codeplug/csv.js?v=e7e77489f4": "sha256-CHBBy3Xxw2t+jmp8cPUApbyUR6PEs9lMmW0XOTkFzkY=",
 "static/js/codeplug/detect.js?v=e7e77489f4": "sha256-6j8lqM6zP+P+Luo2zL+4uY2ERKh8WUoqwoECp38I0dI=",
 "static/js/codeplug/fakecps.js?v=e7e77489f4": "sha256-57l4rTnFN4e8dyBD4JYRD/BUee+dO5OUVmg/K3H1veU=",
 "static/js/codeplug/fastlink.js?v=e7e77489f4": "sha256-mEKtiTpX/MKKzqYjhND2zk7ae8hxUFGSfvU09EmtDT0=",
 "static/js/codeplug/fields.js?v=e7e77489f4": "sha256-CmgBqM6gmE87cg04zOMDQfWSrtbcZCX5yGaVYMHYJnQ=",
 "static/js/codeplug/iddb.js?v=e7e77489f4": "sha256-OzV2Cg7mWx99XlHpAlZQwT/S7PxtMIX7ZujDB3gaE3c=",
 "static/js/codeplug/image.js?v=e7e77489f4": "sha256-KnAmGnJlmPuJTv2zZVbrNG8gtVwAraXyzMp9nk6GNJs=",
 "static/js/codeplug/kv.js?v=e7e77489f4": "sha256-65sLX/wVFX6+E/87hiZkHd9wAEhHpQshXmn0FzEn3Ug=",
 "static/js/codeplug/merge.js?v=e7e77489f4": "sha256-qYWhvT8vrUPQvz9XwpO1lXmuLGlho26kCu2RS8BB0Nk=",
 "static/js/codeplug/mode_aes.js?v=e7e77489f4": "sha256-CL/0ZS6ZEh8D7rLpPKn+f7I/XvlQBtm2l4nFylmQwkw=",
 "static/js/codeplug/mode_dstar.js?v=e7e77489f4": "sha256-c9pCIBMVFnDNsJaVd2JWE6Pjvk18Eb7CKu7+K03qp9M=",
 "static/js/codeplug/mode_m17.js?v=e7e77489f4": "sha256-iFQ8w/UmArPJiyOAY2NRTossw+fDS19rvVSOzUm78UM=",
 "static/js/codeplug/mode_nxdn.js?v=e7e77489f4": "sha256-DUmevuOlg1yHXumSka8QUb+dZiMHfEzDjpp4Gx1yIts=",
 "static/js/codeplug/mode_p25.js?v=e7e77489f4": "sha256-Q1oUXBv9VtPWIYgwXs+5LngJW4+GgEwfd3eYXotcoAc=",
 "static/js/codeplug/mode_pocsag.js?v=e7e77489f4": "sha256-R00qPtm6WC2rpcGMGTgXw0ZxWQTTSTgw/rHwNebz918=",
 "static/js/codeplug/mode_t3.js?v=e7e77489f4": "sha256-siD9XuXqAjAXV4LB7zaRqPr/crd0AU1/6AQSYGPzULw=",
 "static/js/codeplug/mode_tetra.js?v=e7e77489f4": "sha256-FPRwXJanGxl0WhWVo5Z858Y31fzAHPZeRbkiLMAB3e8=",
 "static/js/codeplug/mode_ysf.js?v=e7e77489f4": "sha256-OyqZgBfQPv+WwowkvP2P+px2PrQIHOjkZVQXV08jKs0=",
 "static/js/codeplug/modebytes.js?v=e7e77489f4": "sha256-J1fxTyO6cV1ZEHS7g5+4GpYqli5qzqoDazAoR5PerTM=",
 "static/js/codeplug/model.js?v=e7e77489f4": "sha256-YPllbHp2dsXUvkN0/8j8cbaInhjr0VE55Re+M4KB17M=",
 "static/js/codeplug/modes.js?v=e7e77489f4": "sha256-TFRRi3DrNjQh0CFtcdw5v7uDP9CHj8N1F9XzgtTMSV8=",
 "static/js/codeplug/qdmr.js?v=e7e77489f4": "sha256-fYaWTu69pyYBo13JZ+dOkky+D8863R9YeY4mS9GfwqM=",
 "static/js/codeplug/qdmrmodes.js?v=e7e77489f4": "sha256-YGfbNrlEuic4zy/U97Kz4BRfioyzWbrqZ+KFMAXg1bU=",
 "static/js/codeplug/records.js?v=e7e77489f4": "sha256-9UzeN6+XQArTnT7HYIzRJLvmxqqVu1GW8SsHr1cW5Co=",
 "static/js/codeplug/sources/output.js?v=e7e77489f4": "sha256-kZ/Eeyasn3yx54NNCtPiFWKQFxWroh7UtuXU856SIfQ=",
 "static/js/codeplug/sources/radioid.js?v=e7e77489f4": "sha256-Q8RRoOCp3yy8b0UBx+TBes5oTGJd1xh7jnAoFvVOPEg=",
 "static/js/codeplug/sources/regions.js?v=e7e77489f4": "sha256-TK8sCBLRKM88W097UTV47aAPW2Y0W7fHhDeYVNaNOk0=",
 "static/js/codeplug/stock_baofeng.js?v=e7e77489f4": "sha256-gsig/ZRBZVpg5NDshSVpq5Agex+NF+ce11BNbQFbt3U=",
 "static/js/codeplug/stock_tyt.js?v=e7e77489f4": "sha256-VB/Hp7JFSTrTtis+HRUa0CWSzdjP0CKtytyUVWzqYx8=",
 "static/js/codeplug/tetra.js?v=e7e77489f4": "sha256-rC95pzlexhh7U7CKDVe3YtdSSfDo9bEV2UaLF6fu63k=",
 "static/js/codeplug/transport.js?v=e7e77489f4": "sha256-DZE26uFhTwx7rJiJI4mlpfyzbuFkKXqocp9bpKKpBqk=",
 "static/js/codeplug/yaml.js?v=e7e77489f4": "sha256-ybjNKEpexsJTY4m9ueKKmI8MON4UEZyx2GYVBs2+m1A=",
 "static/js/diag.js?v=e7e77489f4": "sha256-nRLW5sSY/+pZaHz9O7z22rPuzNL/WmoT5sX/oqytEOw=",
 "static/js/editor/app.js?v=e7e77489f4": "sha256-p28DXRcoe8GNXgR9Bxt/pw7VbcXtaThl0uWgWLMc448=",
 "static/js/editor/chirppart.js?v=e7e77489f4": "sha256-2IcOfbzgkzRYJ2cqEp4c4p/6keQRLIZd/wdj5gCP4sE=",
 "static/js/editor/combo.js?v=e7e77489f4": "sha256-WGdJCSk2nDT15xGqfH7kz1zGYk3zqKiD/nB/6jH0jr4=",
 "static/js/editor/contactspart.js?v=e7e77489f4": "sha256-sz4hoxTJRPqSKkPWSNyr9q1499gmmwapEZV/Udtd3Fk=",
 "static/js/editor/csvpart.js?v=e7e77489f4": "sha256-I5Yv0pBxqpGqBC9JZ5DQCAFyvR/65WYoYFMwETSMFDw=",
 "static/js/editor/extensions.js?v=e7e77489f4": "sha256-8bEn3yAFyXMBiCnGt8Jwi4MK3ueRnwTRiJZMSfclaB8=",
 "static/js/editor/files.js?v=e7e77489f4": "sha256-QvbPanp4rjAKwJssBcuxthex3pK7C5s/OFOmsW/cpOo=",
 "static/js/editor/grid.js?v=e7e77489f4": "sha256-h6cc9r5ag2ZTd/AxYCvYruZdeqy5EsGAkjxXygppcx4=",
 "static/js/editor/installapp.js?v=e7e77489f4": "sha256-lxyHUnl1r8kz3mJIaOY+la7chbvlIBwmbuTcjCfiCyg=",
 "static/js/editor/modefields.js?v=e7e77489f4": "sha256-m2RU95+dXN5fHBB/lHNXGbjsP3n91vzW1gYJgfiuZio=",
 "static/js/editor/modesview.js?v=e7e77489f4": "sha256-DnG4Ox98w2bZPHhne78+0laOctQY1ul7qe0JYIu+2cM=",
 "static/js/editor/parts.js?v=e7e77489f4": "sha256-hpeExGlpvVRz0n1zaX5De34G5SCNGey7IvROuehDyQQ=",
 "static/js/editor/qdmrpart.js?v=e7e77489f4": "sha256-UEUPCh1slUYoNO7zKXVmxXeasYiPqJrI/zdKwVhkO+w=",
 "static/js/editor/undo.js?v=e7e77489f4": "sha256-V0v74WtLEN1bRnvU6BiJaYYLBLIMVcz8oO3JvTMB5nc=",
 "static/js/editor/views.js?v=e7e77489f4": "sha256-3xouInKBbPOl9XivwbIENhxSi+Sh81qKQoX9sjuikag=",
 "static/js/flasher/adapter.js?v=e7e77489f4": "sha256-fx61EmPqucibGnmNc/yLZWpxwkJMIJ1Uh9UOhZazcnI=",
 "static/js/flasher/backup.js?v=e7e77489f4": "sha256-eNW5h/IbddSYz2b9HaVCLol21M85AGMy3GBo5HqyfK8=",
 "static/js/flasher/bytes.js?v=e7e77489f4": "sha256-sT3Ly8msTu1Gx66ddzCkZPsDTF3WDdNVYcn3aUllGzU=",
 "static/js/flasher/dom.js?v=e7e77489f4": "sha256-qgFSPStlbs09lq9GIR686fG7aEz0NXXNoui3LSsmUmY=",
 "static/js/flasher/f4stub.js?v=e7e77489f4": "sha256-anehjTlNNpG/TKn+44I3GHA+ZnKCDorvq/h4AuCE3Rw=",
 "static/js/flasher/link.js?v=e7e77489f4": "sha256-Q80AM+f8Tf+V/xs7zyA8uxWIb4h6JbqglkrnrNAiDEE=",
 "static/js/flasher/lz4.js?v=e7e77489f4": "sha256-BHvy5sFJ781puJ+CJGz8Qlj3isCZgB5qWh8AZXfBcgA=",
 "static/js/flasher/netmode.js?v=e7e77489f4": "sha256-SzXNdR8G1CQFdxhL0/Ld0vrZPHhcXu+rKtscoWOx6So=",
 "static/js/flasher/protect.js?v=e7e77489f4": "sha256-HBES6RLiFYS8GiWRmmQ07/+Js0fDevG8y6c/NipwTTc=",
 "static/js/flasher/readers.js?v=e7e77489f4": "sha256-VWvZzc8QErR2BAEf38Qys0z8YOlRGAh4WtPm9HdA6AQ=",
 "static/js/flasher/stub.js?v=e7e77489f4": "sha256-FrhfkPLfxKWbq1rkRoPHT/IzlC1QcYlnGHwYDYxKDUw=",
 "static/js/flasher/usbserial.js?v=e7e77489f4": "sha256-47FMCSVsi4VTH96lQL4qniIVI1ZWk9nScPUyEEEGus0=",
 "static/js/flasher/version.js?v=e7e77489f4": "sha256-dAWP2yuaKufGFFMT1nHtyATA/ky1Roy0H8fRSajSsAc=",
 "static/js/flasher/zip.js?v=e7e77489f4": "sha256-zvPQS7loISeNgACHyyVIzLCW0a3QJ7OF4GE8AymcTnI=",
 "static/js/i18n.js?v=e7e77489f4": "sha256-wOorTP0V94vpgSyfpZyIUpMFTCh2gfxKl5JN0jQv6dE=",
 "static/js/langhint.js?v=e7e77489f4": "sha256-7gA+UyYWs6LVVosMT3hmeaVLruyb4spWz1g4smf8YcE=",
 "static/js/problemreport.js?v=e7e77489f4": "sha256-oJo63YyEJjqAh497P1ytcx+SBXtr1Y+0AdU7kSaUd8E=",
 "static/js/report.js?v=e7e77489f4": "sha256-+UvYrgkqXuxwkXDbH2Nch4nl9EsBAz82TXYYFe/YJyU=",
 "static/js/share.js?v=e7e77489f4": "sha256-WG/b+ecTxmrAc4HEyuiAzXksJWaI8xPRaszqUcFCcRA=",
 "static/js/site.js?v=e7e77489f4": "sha256-RQDeXHeZ8xwkXyDbtGhti7mDu24JeuYhTE3iwbhyy6w=",
 "static/vendor/tom-select/tom-select.complete.min.js?v=e7e77489f4": "sha256-XBMV/o5ix7k0LL+CxNVFS4Orl9UHoumAPbrvckM0OLw=",
 "static/vendor/tom-select/tom-select.default.css?v=e7e77489f4": "sha256-hwZl25B4EX9LemUA8SuHd3O2KHj/f/2sDcFHa+s1CKw=",
 "zh/codeplug/": "sha256-NM/JmC2ebYbc52BptzmG9PPpQt52MaprwkPI1h4jc+k=",
 "zh/codeplug/manifest.webmanifest": "sha256-ks2epqIYbrm3RsLJAHGLKR7CyWvlJUFfIHMbHk4Ksx4="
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
