// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Codeplug Editor's service worker: keeps the editor in this browser so it opens without an internet connection
// (docs/dev/codeplug-editor.md "As an app"). The site build (site/rfoundrysite/pwa.py) fills in BUILD and FILES.
//
// Only the files in FILES are answered here; the rest of the site goes to the network as if there were no worker.
// The editor's page and data come from the network first, so an online visit always gets the current release, and
// from the cache when there is no network or it doesn't answer soon. Scripts and styles carry their version in the
// address (?v=), so the cached copy is always the right one.

const BUILD = "eee25685 2027-01-02T18:42:19Z";
const FILES = {
 "codeplug/": "sha256-LK3vtKI6Cq5zW9aWxzISCYqLLdwYeWOJRj0bCG8rZKM=",
 "codeplug/manifest.webmanifest": "sha256-GTZvqgOQ1KoTMrB47EyZU8e68CnvzkZCWrRIakfN9Dc=",
 "data/radios.json": "sha256-2fUCmNTMgPXA/w9EriT8MGzHTtk2g1FDnXXU5sqjtx8=",
 "data/releases.json": "sha256-EBoyUS7nhcrL8pU9dSGI/OT2gVZkwxH5ybS4ds3SX+s=",
 "data/site.json": "sha256-mZp7zpNJZB6FtRL5hwIFVEMbv/Z0H9k50wxY0iQCEEg=",
 "es/codeplug/": "sha256-evMlGGrmn0NfowcusDxHwueX6LBHh07RUm0oPN2lOkA=",
 "es/codeplug/manifest.webmanifest": "sha256-p/K1oszs3oT52GBJXNwtMZSrDHum/di5eFf3lgvJSjs=",
 "it/codeplug/": "sha256-a/aZbOwTwK5Ajq80NEVS8fjT9ypWamQKc2mkOUoPJaE=",
 "it/codeplug/manifest.webmanifest": "sha256-x+EzncgDZVDWqGx7+zt2mNZZbqK/3wYfNJTmSTJ2HDk=",
 "static/css/site.css?v=60ee5f14a7": "sha256-2pkqRBLyZbapDNgChrRgFj6kBPI9xHtylJ15i2z63D8=",
 "static/css/tokens.css?v=60ee5f14a7": "sha256-1DCvYSl5LmOJTsTFMxImmEsM37ZZELgyVSzH3QLlbqE=",
 "static/img/apple-touch-icon.png?v=60ee5f14a7": "sha256-mjTvItyNnMAXnozdLcSyhgOqrFPjv6OnAEhUMPYf8Go=",
 "static/img/icon-32.png?v=60ee5f14a7": "sha256-8k9+HqZceOMWPw3LxQNIjHiEJuKqmdiOW0mkSCo8TcU=",
 "static/img/icon.svg?v=60ee5f14a7": "sha256-OTe1Ac/qrZFX1KQ8CKBBrYw+1R76tsn7gtAE2xyUh+c=",
 "static/js/codeplug/channelmodes.js?v=60ee5f14a7": "sha256-qDa+HMSJ5hH5rCesgkdxDkx1TIYtTVZpekByEwYh9ao=",
 "static/js/codeplug/chirp.js?v=60ee5f14a7": "sha256-MQXpfjqvZSD5JOsEPklxSrIm8Nld3IaCXaxVDyP7T90=",
 "static/js/codeplug/chirp_img.js?v=60ee5f14a7": "sha256-di+XeJsJ3thx4mMAIJpmyTKEdNCahAcprhWagP94/KA=",
 "static/js/codeplug/csv.js?v=60ee5f14a7": "sha256-thT8vZ4KRn8BMk6Kz8nootst5HzBWM51fsbzfqTORpU=",
 "static/js/codeplug/detect.js?v=60ee5f14a7": "sha256-wYZB5ZQhNA4/HOrVgefbHeETZRr7pWTBxO6ngxebEGI=",
 "static/js/codeplug/fakecps.js?v=60ee5f14a7": "sha256-dOucBHzvlpw2lycQ2g1lwgqDBBoCU7yaFUywKBj1bNQ=",
 "static/js/codeplug/fastlink.js?v=60ee5f14a7": "sha256-n8cvUv18VYDR3YVRwic7ic8YbwON5Lf0AkpoFBYBNVA=",
 "static/js/codeplug/fields.js?v=60ee5f14a7": "sha256-CmgBqM6gmE87cg04zOMDQfWSrtbcZCX5yGaVYMHYJnQ=",
 "static/js/codeplug/iddb.js?v=60ee5f14a7": "sha256-0VyMyaJupIJqmn+RU910+rqxWH8OaJl2S/6jIma+t6M=",
 "static/js/codeplug/image.js?v=60ee5f14a7": "sha256-KnAmGnJlmPuJTv2zZVbrNG8gtVwAraXyzMp9nk6GNJs=",
 "static/js/codeplug/kv.js?v=60ee5f14a7": "sha256-2JNEvxfnhF+H3GiKErbkFnB9y/1GHYGl+yrMbb5Iyao=",
 "static/js/codeplug/merge.js?v=60ee5f14a7": "sha256-4k5fFyr8n6GZEALSYWTMvMwFhPEbcSNhROxBy9snYyU=",
 "static/js/codeplug/mode_aes.js?v=60ee5f14a7": "sha256-TiHnVdNPSJwKFtySwriYkO7EZpaUSTiT1HjOsr6QV9A=",
 "static/js/codeplug/mode_dstar.js?v=60ee5f14a7": "sha256-RpTDsMueH+ipCxmOpYO+SRybiZhPPnc5kuJBuikJSmI=",
 "static/js/codeplug/mode_m17.js?v=60ee5f14a7": "sha256-/eVD7TxRSzr0YFnDC3u6ju3dpdegRhtgj9ub3MftMMU=",
 "static/js/codeplug/mode_nxdn.js?v=60ee5f14a7": "sha256-agiv2TwZznI47w424uZAvC/VpX9+DC9VPWwRSkpi95o=",
 "static/js/codeplug/mode_nxdn_type_c.js?v=60ee5f14a7": "sha256-n6K40nchuZt9X2V19xTZP0rlWYkVcSlW5EoEL5vLj4I=",
 "static/js/codeplug/mode_p25.js?v=60ee5f14a7": "sha256-+CAdt1q/OY6ukiV8xCsSIBt+SYP58by7htWa2gNoQfY=",
 "static/js/codeplug/mode_pocsag.js?v=60ee5f14a7": "sha256-R00qPtm6WC2rpcGMGTgXw0ZxWQTTSTgw/rHwNebz918=",
 "static/js/codeplug/mode_t3.js?v=60ee5f14a7": "sha256-1jY95CC4SRuR3U9OkwxBUH41WPBERVIqaseiRw8Of2g=",
 "static/js/codeplug/mode_tetra.js?v=60ee5f14a7": "sha256-5TRu2VHmAHKAEU+eHPkpNKfw+3KgFfXeaR56u1mCdOc=",
 "static/js/codeplug/mode_ysf.js?v=60ee5f14a7": "sha256-vJ1QxiFxrWLCZnxsivILEWJcvAeKxYrN5geo6XUV9tc=",
 "static/js/codeplug/modebytes.js?v=60ee5f14a7": "sha256-cgV0CQFkfaSQT5ec6zv0wXrgP9nzVwAJYGmAXhKXias=",
 "static/js/codeplug/model.js?v=60ee5f14a7": "sha256-b7N1ghVDBEeS6NxpdiSTCydBMptnMAaiicAonO1Pv/E=",
 "static/js/codeplug/modes.js?v=60ee5f14a7": "sha256-OISo8GGnGuG7OBPGrtoUi260JTn61M6hpCrxs/24DWM=",
 "static/js/codeplug/qdmr.js?v=60ee5f14a7": "sha256-v6cxQ4LEeMtB5vaMTRIRthQ3I+hK9XBD7f7bZQsThf4=",
 "static/js/codeplug/qdmrmodes.js?v=60ee5f14a7": "sha256-wrNXT2kPa7e5iuXzl0BNOJlFlmu+fITdgWCWFA0tOes=",
 "static/js/codeplug/records.js?v=60ee5f14a7": "sha256-XyguVFxHHH0Tqhuh0VxHMH3A7JHEZ2xbFLBRfiB1pHc=",
 "static/js/codeplug/sealed.js?v=60ee5f14a7": "sha256-Eex0BP1eME+hhrps0edghONi1xJnpyc0y5ufm1B17NE=",
 "static/js/codeplug/sources/output.js?v=60ee5f14a7": "sha256-oh0gEaabD0bTR3h0P3a4SdHTu519+YKqSPDUWz3Csnk=",
 "static/js/codeplug/sources/radioid.js?v=60ee5f14a7": "sha256-69YaYn3AiR5dTfcXAAyxp8AK0os5h4NsKH0XGdlSlMU=",
 "static/js/codeplug/sources/regions.js?v=60ee5f14a7": "sha256-TK8sCBLRKM88W097UTV47aAPW2Y0W7fHhDeYVNaNOk0=",
 "static/js/codeplug/stock_baofeng.js?v=60ee5f14a7": "sha256-CkajCqk0PBR6JrJxC/JEaMv4cdGbKkadcJeZrQtMAMY=",
 "static/js/codeplug/stock_tyt.js?v=60ee5f14a7": "sha256-ATBL45Q2580+LEi9F5X/3jrYja0BpXUSNLPqB/DoSfk=",
 "static/js/codeplug/tetra.js?v=60ee5f14a7": "sha256-SgdQhAVTMktGfcKmHDEIVFEIirGPP/Nyi7spY2aRXN0=",
 "static/js/codeplug/transport.js?v=60ee5f14a7": "sha256-XlnBE64jlpHb+aIFAOkgn5paLz5pdRH+g5ABt5TNS2Q=",
 "static/js/codeplug/yaml.js?v=60ee5f14a7": "sha256-ybjNKEpexsJTY4m9ueKKmI8MON4UEZyx2GYVBs2+m1A=",
 "static/js/diag.js?v=60ee5f14a7": "sha256-nRLW5sSY/+pZaHz9O7z22rPuzNL/WmoT5sX/oqytEOw=",
 "static/js/editor/app.js?v=60ee5f14a7": "sha256-IvOGh3vf02JkeKgxTsWMkduEXy7lppi45gdJCFCvKJE=",
 "static/js/editor/chirppart.js?v=60ee5f14a7": "sha256-Yc+MsOSqocELmT8gsxHy4/9EgE2Vb3y462/gqY7CaH4=",
 "static/js/editor/combo.js?v=60ee5f14a7": "sha256-cfR9YmYJOqApaqIawZsuPuzVW26W3HJaQRXwlzlU3II=",
 "static/js/editor/contactspart.js?v=60ee5f14a7": "sha256-nWD4dNaUuEiix59+SKIrboUWmunM4SQCTWo5gnHkw2E=",
 "static/js/editor/csvpart.js?v=60ee5f14a7": "sha256-6olHRXF0wQ2qsSwxtYbbZPUBx4SddlrmcwM64M+I/vk=",
 "static/js/editor/extensions.js?v=60ee5f14a7": "sha256-8bEn3yAFyXMBiCnGt8Jwi4MK3ueRnwTRiJZMSfclaB8=",
 "static/js/editor/files.js?v=60ee5f14a7": "sha256-4H7DkKqq9nqqLnFIaHPyBPjwWAjHNIRMb4LwrCAHjIY=",
 "static/js/editor/grid.js?v=60ee5f14a7": "sha256-4aphm6gEopZSYtGVqUtoEhQVRh/tLSh4ubOSdTfwXyQ=",
 "static/js/editor/installapp.js?v=60ee5f14a7": "sha256-nzxVJ6bifzPOssjkiii+WSYQSs9L7Lbxff+RHT2/Wfo=",
 "static/js/editor/keypaste.js?v=60ee5f14a7": "sha256-7VTYq0RMYFog2Do/7y+EoBMAcohQg5FKMvX4ijrUyp0=",
 "static/js/editor/modefields.js?v=60ee5f14a7": "sha256-2HeZ1bm/23c3KZXE/ScEoszuBg6agX2I2BxsHxOg86o=",
 "static/js/editor/modesview.js?v=60ee5f14a7": "sha256-GwIeigx1+c6JWEQusSDzGqjBrvo4OFdqxE5b1IaQZ6U=",
 "static/js/editor/parts.js?v=60ee5f14a7": "sha256-hIFQhuwBdyTcULfz+5w0ttty+hYyzDmwlYQEwugYsmU=",
 "static/js/editor/qdmrpart.js?v=60ee5f14a7": "sha256-9clfzsajaMqCP9KKry2MTDAQCcbY40IVbbPp7u6HYZU=",
 "static/js/editor/sealedpart.js?v=60ee5f14a7": "sha256-6TZ3DL/vb5vUPTIBEfWjCGd8EESEXYERR6+w7NJrr14=",
 "static/js/editor/undo.js?v=60ee5f14a7": "sha256-SIUczGW6WPTpMIex2kcywBEHslewJpFMoP64YEmpq4Q=",
 "static/js/editor/views.js?v=60ee5f14a7": "sha256-ZXbZT2Lm0gvxEQfSkkzC5eOw/dFG6YLz6PsiFqzX7Z0=",
 "static/js/flasher/adapter.js?v=60ee5f14a7": "sha256-fx61EmPqucibGnmNc/yLZWpxwkJMIJ1Uh9UOhZazcnI=",
 "static/js/flasher/backup.js?v=60ee5f14a7": "sha256-J8/Kqmkvs4lBZm8v8KZTnKSceBfhKXd8iPnGwsOE9gk=",
 "static/js/flasher/bytes.js?v=60ee5f14a7": "sha256-sT3Ly8msTu1Gx66ddzCkZPsDTF3WDdNVYcn3aUllGzU=",
 "static/js/flasher/dom.js?v=60ee5f14a7": "sha256-5OGAK1KAtaVDetJtM6XOcEklKlQh9XHUI4PpfQsReVo=",
 "static/js/flasher/f4stub.js?v=60ee5f14a7": "sha256-kVlVSndszoBVP4p7ogSvfk8iM0q2pGkJQO9P58WoY3Q=",
 "static/js/flasher/link.js?v=60ee5f14a7": "sha256-MWhD/byeqVyyHmHlzo4UqtEzOtNZusP2OZXByfGfdOM=",
 "static/js/flasher/lz4.js?v=60ee5f14a7": "sha256-BHvy5sFJ781puJ+CJGz8Qlj3isCZgB5qWh8AZXfBcgA=",
 "static/js/flasher/netmode.js?v=60ee5f14a7": "sha256-7uGjEa5JJCQJCKiPhNc5ncEj1FpfFf6n0c8AHoHadYM=",
 "static/js/flasher/protect.js?v=60ee5f14a7": "sha256-HBES6RLiFYS8GiWRmmQ07/+Js0fDevG8y6c/NipwTTc=",
 "static/js/flasher/readers.js?v=60ee5f14a7": "sha256-Ai1KrbqXmhNEKagzFOH5QhLzdkuePfMNa/fao7XxogM=",
 "static/js/flasher/stub.js?v=60ee5f14a7": "sha256-AIRJLT0OEKj2cQNcFI9JkgGNaTD87VAPcXoNTg2A2JU=",
 "static/js/flasher/usbserial.js?v=60ee5f14a7": "sha256-yGyJ0mtd8/rPE9I8c1Qqt9pUkuOLjRhlW1jSuN7FvP4=",
 "static/js/flasher/version.js?v=60ee5f14a7": "sha256-dAWP2yuaKufGFFMT1nHtyATA/ky1Roy0H8fRSajSsAc=",
 "static/js/flasher/zip.js?v=60ee5f14a7": "sha256-PfX6Aw0kmgk0LwTddKTpRbs9ZyW3WkjA7HwiiNd3Z6s=",
 "static/js/i18n.js?v=60ee5f14a7": "sha256-wOorTP0V94vpgSyfpZyIUpMFTCh2gfxKl5JN0jQv6dE=",
 "static/js/langhint.js?v=60ee5f14a7": "sha256-7gA+UyYWs6LVVosMT3hmeaVLruyb4spWz1g4smf8YcE=",
 "static/js/problemreport.js?v=60ee5f14a7": "sha256-oJo63YyEJjqAh497P1ytcx+SBXtr1Y+0AdU7kSaUd8E=",
 "static/js/report.js?v=60ee5f14a7": "sha256-bSA/I89JRoUplcDI92UePYtEPZmNthyeHSq1kO3yo6o=",
 "static/js/share.js?v=60ee5f14a7": "sha256-WG/b+ecTxmrAc4HEyuiAzXksJWaI8xPRaszqUcFCcRA=",
 "static/js/site.js?v=60ee5f14a7": "sha256-qjifXL9NmKYFUVCvCfhk0J13AhWxAZlNkOnvS2wFDpw=",
 "static/vendor/tom-select/tom-select.complete.min.js?v=60ee5f14a7": "sha256-XBMV/o5ix7k0LL+CxNVFS4Orl9UHoumAPbrvckM0OLw=",
 "static/vendor/tom-select/tom-select.default.css?v=60ee5f14a7": "sha256-hwZl25B4EX9LemUA8SuHd3O2KHj/f/2sDcFHa+s1CKw=",
 "zh/codeplug/": "sha256-cDbPAwRGM8f7ZJcKLVgsAiuXOkU3ezV5uAVlNBo+zrs=",
 "zh/codeplug/manifest.webmanifest": "sha256-UsS2ZyGa+02p7d1idvaEPAL/Dtscz7rwW+S/gYqdOWE="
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
