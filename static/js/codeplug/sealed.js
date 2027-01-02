// SPDX-License-Identifier: MIT
// Copyright (c) 2026 M17Forge contributors
// A codeplug file encrypted with a passphrase (.rfcps), in the format of lyra XE1POC's editor, so either opens the
// other's: "RFCPS", version 1, a 16-byte salt and a 12-byte IV, then the image under AES-256-GCM with that header as
// additional data. The key is PBKDF2-HMAC-SHA-256 of the passphrase's UTF-8 with the salt, 600000 rounds.

const MAGIC = [0x52, 0x46, 0x43, 0x50, 0x53, 1];
const SALT = MAGIC.length, IV = SALT + 16, HEADER = IV + 12, TAG = 16;
const ROUNDS = 600000;

export const SEALED_EXT = "rfcps";
export const canSeal = () => !!globalThis.crypto?.subtle;	// only on https and localhost
export const isSealed = (b) => b.length > HEADER + TAG && MAGIC.every((v, i) => b[i] === v);

async function cipher(header, passphrase, use) {
	const base = await crypto.subtle.importKey("raw", new TextEncoder().encode(passphrase), "PBKDF2", false, ["deriveKey"]);
	const key = await crypto.subtle.deriveKey({ name: "PBKDF2", hash: "SHA-256", salt: header.slice(SALT, IV), iterations: ROUNDS },
		base, { name: "AES-GCM", length: 256 }, false, [use]);
	return [{ name: "AES-GCM", iv: header.slice(IV, HEADER), additionalData: header, tagLength: 8 * TAG }, key];
}

export async function seal(bytes, passphrase) {
	const header = new Uint8Array(HEADER);
	header.set(MAGIC);
	crypto.getRandomValues(header.subarray(SALT));
	const body = new Uint8Array(await crypto.subtle.encrypt(...await cipher(header, passphrase, "encrypt"), bytes));
	const out = new Uint8Array(HEADER + body.length);
	out.set(header);
	out.set(body, HEADER);
	return out;
}

// The image in the file, or null: another passphrase, or a file that isn't as it was written
export async function unseal(b, passphrase) {
	const header = b.slice(0, HEADER);
	const args = await cipher(header, passphrase, "decrypt");
	try {
		return new Uint8Array(await crypto.subtle.decrypt(...args, b.slice(HEADER)));
	} catch {
		return null;
	}
}
