// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The footer's share buttons (static/js/share.js)
import assert from "node:assert/strict";
import { test } from "node:test";
import { initShare } from "../static/js/share.js";

function card() {
	const button = (text, dataset = {}) => ({ hidden: true, textContent: text, dataset, addEventListener(_, f) { this.click = f; } });
	const native = button("Share"), copy = button("Copy link", { done: "Copied" });
	return { native, copy, dataset: { url: "https://example.org/es/" }, querySelector: (q) => (q === ".share-native" ? native : copy) };
}

test("without the browser's help only the links stay", () => {
	const c = card();
	initShare(c, {});
	assert.ok(c.native.hidden && c.copy.hidden);
	initShare(null, {});	// a page without the card
});

test("the device's share menu gets the address; closing it is no error", async () => {
	const c = card();
	let got;
	initShare(c, { share: (d) => { got = d; return Promise.reject(new Error("AbortError")); } });
	assert.equal(c.native.hidden, false);
	await c.native.click();
	assert.deepEqual(got, { title: "M17Forge", url: "https://example.org/es/" });
});

test("copy says so only when it was copied", async (t) => {
	t.mock.timers.enable({ apis: ["setTimeout"] });
	const c = card();
	let ok = false, got;
	initShare(c, { clipboard: { writeText: async (u) => { if (!ok) throw new Error("refused"); got = u; } } });
	await c.copy.click();
	assert.equal(c.copy.textContent, "Copy link");
	ok = true;
	await c.copy.click();
	assert.equal(got, "https://example.org/es/");
	assert.equal(c.copy.textContent, "Copied");
	t.mock.timers.tick(2000);
	assert.equal(c.copy.textContent, "Copy link");
});
