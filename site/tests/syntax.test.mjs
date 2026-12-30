// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// Every script of the site parses. The pages' own entry scripts (flasher/app.js) need a browser, so no other test loads
// them and a typo there would leave the page at "Loading…"
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { readdirSync, readFileSync } from "node:fs";

test("every site script is a valid module", () => {
	const dir = new URL("../static/js/", import.meta.url);
	const files = readdirSync(dir, { recursive: true }).map((f) => f.replaceAll("\\", "/")).filter((f) => /\.m?js$/.test(f));
	assert.ok(files.includes("flasher/app.js"));
	for (const f of files) {
		const r = spawnSync(process.execPath, ["--input-type=module", "--check", "-"], { input: readFileSync(new URL(f, dir)), encoding: "utf8" });
		assert.equal(r.status, 0, `${f}: ${r.stderr}`);
	}
});
