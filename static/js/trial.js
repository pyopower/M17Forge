// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// Test builds for one person (docs/dev/test-builds.md): an image published encrypted, opened in the browser by a code.
// The site and its repository are public, so the code is the key and never leaves the browser: the file's name and the
// AES-256-GCM key both come from it. tools/trial.mjs makes the files with the same functions.

const LETTERS = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";	// Crockford's base 32: no I, L, O or U
const CODE_LEN = 16;					// 80 bits: past trying them all on a published file
const ROUNDS = 300000;
const SALT = "M17Forge test build 1";
const IV_BYTES = 12;
const STORE = "m17forge-trial";
export const TRIAL_FORMAT = "m17forge-trial/1";
export const TRIAL_BASE = "https://raw.githubusercontent.com/pyopower/M17Forge/pruebas/";

export class TrialError extends Error {
	constructor(why) {
		super(why);
		this.why = why;		// "code" not a code, "gone" no such test (any more), "expired", "net"
	}
}

// A code as typed, in capitals without separators and with the letters people mistake put right; null when it isn't one
export function cleanCode(text) {
	const s = String(text ?? "").toUpperCase().replace(/[\s-]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
	return s.length === CODE_LEN && [...s].every((c) => LETTERS.includes(c)) ? s : null;
}
export const showCode = (code) => code.match(/.{4}/g).join("-");
export function newCode(rng = globalThis.crypto) {
	return [...rng.getRandomValues(new Uint8Array(CODE_LEN))].map((b) => LETTERS[b & 31]).join("");
}

// The code's file name and key
async function derive(code) {
	const enc = new TextEncoder(), subtle = globalThis.crypto.subtle;
	const base = await subtle.importKey("raw", enc.encode(code), "PBKDF2", false, ["deriveBits"]);
	const bits = new Uint8Array(await subtle.deriveBits({ name: "PBKDF2", hash: "SHA-256", salt: enc.encode(SALT), iterations: ROUNDS }, base, 384));
	return { id: [...bits.subarray(0, 16)].map((b) => b.toString(16).padStart(2, "0")).join(""),
		key: await subtle.importKey("raw", bits.subarray(16), "AES-GCM", false, ["encrypt", "decrypt"]) };
}

const through = async (bytes, stream) => new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer());

// The file for a test: {id, bytes}. test: {format, title, text: {en, es}, expires (Unix seconds), releases}
export async function sealTrial(code, test) {
	const { id, key } = await derive(code);
	const iv = globalThis.crypto.getRandomValues(new Uint8Array(IV_BYTES));
	const plain = await through(new TextEncoder().encode(JSON.stringify(test)), new CompressionStream("gzip"));
	const sealed = new Uint8Array(await globalThis.crypto.subtle.encrypt({ name: "AES-GCM", iv }, key, plain));
	const bytes = new Uint8Array(IV_BYTES + sealed.length);
	bytes.set(iv);
	bytes.set(sealed, IV_BYTES);
	return { id, bytes };
}

// The test a code opens, or a TrialError. fetchFile(name): its bytes, null when there is none
export async function openTrial(typed, fetchFile = fetchTrial, now = Date.now() / 1000) {
	const code = cleanCode(typed);
	if (!code) throw new TrialError("code");
	const { id, key } = await derive(code);
	const file = await fetchFile(`${id}.bin`);
	if (!file) throw new TrialError("gone");
	let test;
	try {
		const plain = await globalThis.crypto.subtle.decrypt({ name: "AES-GCM", iv: file.subarray(0, IV_BYTES) }, key, file.subarray(IV_BYTES));
		test = JSON.parse(new TextDecoder().decode(await through(plain, new DecompressionStream("gzip"))));
	} catch (e) {
		throw new TrialError("gone");
	}
	if (test.format !== TRIAL_FORMAT) throw new TrialError("gone");
	if (!(test.expires > now)) throw new TrialError("expired");
	return test;
}

async function fetchTrial(name) {
	// the site served on this computer (site/build.py --serve): the files next to it
	const local = ["localhost", "127.0.0.1"].includes(globalThis.location?.hostname);
	let r;
	try {
		r = await fetch((local ? "/trials/" : TRIAL_BASE) + name, { cache: "no-cache" });
	} catch (e) {
		throw new TrialError("net");
	}
	if (r.status === 404) return null;
	if (!r.ok) throw new TrialError("net");
	return new Uint8Array(await r.arrayBuffer());
}

// The code this tab uses, until it closes or the user leaves the test. Storage that throws: none
export function trialCode() {
	try { return cleanCode(sessionStorage.getItem(STORE)); } catch (e) { return null; }
}
export function keepTrial(code) {
	try {
		if (code) sessionStorage.setItem(STORE, code);
		else sessionStorage.removeItem(STORE);
		return true;
	} catch (e) { return false; }
}

export const trialText = (test, lang) => test.text?.[lang] || test.text?.en || Object.values(test.text ?? {})[0] || "";
export function fromBase64(s) {
	return Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
}
