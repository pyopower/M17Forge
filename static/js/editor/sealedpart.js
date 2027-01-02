// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// The codeplug and its keys in one file protected by a passphrase (codeplug/sealed.js): Save writes it, Open File asks
// for the passphrase. Everything happens in the browser. The other saves stay as they are.

import { register } from "./extensions.js?v=60ee5f14a7";
import { datedName, fromBytes, saveBytes } from "./files.js?v=60ee5f14a7";
import { validate } from "../codeplug/model.js?v=60ee5f14a7";
import { countSecrets } from "../codeplug/channelmodes.js?v=60ee5f14a7";
import { seal, unseal, canSeal, SEALED_EXT } from "../codeplug/sealed.js?v=60ee5f14a7";

export const PASS_MIN = 12;	// anyone with the file can try passphrases on it as fast as they like

register({
	saveItems: (api) => (canSeal() ? [[api.t("editor.sealed.save"), () => save(api)]] : []),
	async openText(f, name, api) {
		if (f.kind !== "sealed") return false;
		if (canSeal()) open(api, f.bytes, name);
		else api.say(api.t("editor.sealed.no_crypto"), "bad");
		return true;
	},
});

function save(api) {
	const { t } = api;
	const errors = validate(api.model).filter((p) => p.level === "error").length;
	if (errors) return api.say(t("editor.err.fix_first", { n: errors }), "bad");
	const image = api.encode(), n = countSecrets(image.bytes);
	ask(api, "save", { n }, async (pass, again) => {
		if (pass.length < PASS_MIN) return t("editor.sealed.short", { n: PASS_MIN });
		if (pass !== again) return t("editor.sealed.mismatch");
		const file = `${datedName(api.fileName)}.${SEALED_EXT}`;
		api.download(file, await seal(saveBytes(image), pass));
		api.say(t("editor.sealed.saved", { file, n }), "ok");
	});
}

function open(api, bytes, name) {
	const { t } = api;
	ask(api, "open", { name }, async (pass) => {
		if (!pass) return t("editor.sealed.empty");
		const plain = await unseal(bytes, pass);
		if (!plain) return t("editor.sealed.wrong");
		const f = fromBytes(plain);
		if (f.kind !== "image") return t("editor.err.unknown_file", { name });
		const n = countSecrets(f.image.bytes);
		api.load(api.decode(f.image), name.replace(/\.[^.]+$/, ""));
		api.say(t("editor.sealed.opened", { name, n }), "ok");
	});
}

// Asks for the passphrase, twice when saving. go() returns what is wrong, shown in the dialog, or nothing when done
function ask({ t, h, dialog }, what, params, go) {
	const field = (id) => h("input", { type: "password", id, autocomplete: "off", spellcheck: "false" });
	const inputs = [field("sealed-pass"), ...(what === "save" ? [field("sealed-again")] : [])];
	const msg = h("p", { class: "ed-err", role: "alert" });
	let busy = false;
	const run = async (close) => {
		if (busy) return;
		busy = true;
		msg.textContent = t("editor.sealed.working");
		let wrong;
		try {
			wrong = await go(...inputs.map((i) => i.value));
		} catch {
			wrong = t("editor.sealed.failed");	// never the error itself in a report: it is about a file with keys
		}
		busy = false;
		if (wrong) msg.textContent = wrong;
		else close();
	};
	const d = dialog(t(`editor.sealed.${what}`), [
		h("p", {}, t(`editor.sealed.${what}_help`, params)),
		...inputs.map((i, n) => h("div", { class: "form-row" }, h("label", { for: i.id }, t(n ? "editor.sealed.again" : "editor.sealed.pass")), i)), msg],
	t(what === "save" ? "editor.save" : "editor.open"), run, () => inputs.forEach((i) => { i.value = ""; }));
	for (const i of inputs) i.addEventListener("keydown", (e) => {
		if (e.key !== "Enter") return;
		e.preventDefault();
		run(() => d.close());
	});
}
