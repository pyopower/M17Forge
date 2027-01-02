// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// The test builds page: a code in, what is being tested and the way to the installer out (trial.js)
import { h, t, button, notice, LANG } from "./flasher/dom.js?v=60ee5f14a7";
import { openTrial, cleanCode, showCode, keepTrial, trialText } from "./trial.js?v=60ee5f14a7";

const form = document.getElementById("trial-form"), box = document.getElementById("trial-code");
const out = document.getElementById("trial-result"), go = form.querySelector("button");

async function open() {
	go.disabled = true;
	out.replaceChildren(h("p", { class: "muted", role: "status" }, t("trial.opening")));
	try {
		const test = await openTrial(box.value);
		const code = cleanCode(box.value);
		const day = new Intl.DateTimeFormat(LANG, { dateStyle: "long" }).format(new Date(test.expires * 1000));
		out.replaceChildren(h("div", { class: "panel" }, h("h2", {}, test.title),
			...trialText(test, LANG).split("\n").filter(Boolean).map((x) => h("p", {}, x)),
			h("p", {}, t("trial.radios", { list: [...new Set(test.releases.map((r) => r.radio || r.board))].join(", ") })),
			h("p", { class: "small muted" }, t("trial.until", { date: day })),
			notice(t("trial.warn"), "warn"),
			button(t("trial.install"), () => {
				if (keepTrial(code)) location.href = "../flash/index.html";
				else out.append(notice(t("trial.no_storage"), "bad"));
			}, { primary: true })));
		form.hidden = true;
	} catch (e) {
		out.replaceChildren(notice(t(`trial.err.${e.why || "net"}`), "bad"));
	}
	go.disabled = false;
}

form.addEventListener("submit", (e) => {
	e.preventDefault();
	open();
});
// a link with the code: after the #, which the browser doesn't send to anyone
const linked = cleanCode(location.hash.slice(1));
if (linked) {
	box.value = showCode(linked);
	history.replaceState(null, "", location.pathname);
	open();
}
