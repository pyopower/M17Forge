// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The DMR AES-256 and ARC4 (Motorola Enhanced Privacy) mode module of the Codeplug Editor (docs/spec/channel-modes.md): kind 5 and system type 5. The keys
// are the system's traffic keys (algorithm 0x25 or 0x21), on the shared traffic-key model in channelmodes.js.
import { grow, hex, unhex } from "./modebytes.js?v=60ee5f14a7";

export const AES_KIND = 5, AES_ALG = 0x25, AES_KEY_BYTES = 32;
export const ARC4_ALG = 0x21, ARC4_KEY_BYTES = 5;
const ALGORITHMS = [[AES_ALG, "editor.nxdn.aes256"], [ARC4_ALG, "ARC4"]];
const keyBytes = (alg) => (alg === ARC4_ALG ? ARC4_KEY_BYTES : AES_KEY_BYTES);
// A key as the channel names it (params.id): its key ID, an ARC4 one's 256 up (each algorithm has its own IDs)
export const keyRef = (k) => (k.algorithm === ARC4_ALG ? 256 : 0) + k.id;
const refLabel = (ref) => (ref >= 256 ? `ARC4 ${ref - 256}` : String(ref));
export const keyName = (ref) => (ref >= 256 ? refLabel(ref) : `AES-256 ${ref}`);

// A fresh key from the browser's CSPRNG: typed keys tend to be weak
export function randomAesKey(rng = globalThis.crypto, bytes = AES_KEY_BYTES) {
	return hex(rng.getRandomValues(new Uint8Array(bytes)));
}

export const aesKind = {
	id: AES_KIND, feature: "DMR_AES", systemType: AES_KIND, contacts: true, ownFreqs: true, defaultTx: true,
	recordFields: ["contact", "rxList", "dmrId", "colorCode", "timeslot", "dmo", "noBeep", "aliasTs1", "aliasTs2"],
	flags: {}, newParams: () => ({ id: null }),
	decode: (v) => ({ id: v?.length >= 2 && v[0] === AES_ALG ? v[1] : v?.length >= 2 && v[0] === ARC4_ALG ? 256 + v[1] : null }),
	encode: (p, prev) => {
		const v = grow(prev, 2);
		v.set([p.id == null ? 0 : p.id >= 256 ? ARC4_ALG : AES_ALG, (p.id ?? 0) & 0xFF]);
		return v;
	},
	// the keys are the system's, picked in the same form: the list follows it (dynamic)
	fields: () => [{ key: "id", label: "editor.aes.id", type: "select", dynamic: true, options: (r) => {
		const ids = new Set((r?.system?.trafficKeys ?? []).map(keyRef));
		if (r?.params?.id != null) ids.add(r.params.id);
		return [[null, "editor.none"], ...[...ids].sort((a, b) => a - b).map((id) => [id, refLabel(id)])];
	} }],
	// a key picked: the channel transmits encrypted (None: no AES at all)
	encryptsTx: (c, p) => p?.id != null,
	validate(c, p, problem) {
		if (!c.system?.trafficKeys?.some((k) => keyRef(k) === p.id)) problem.warn("system", "mode_no_secret");
	},
};

// A system's DMR voice keys, a conventional system's (below) and a Tier III one's (mode_t3.js).
// Record: system, algorithm, key ID (u16, the PI header's 8 bits), flags, the key: 32 bytes, ARC4's 5
export const dmrTraffic = {
	max: 512,
	defaults: { algorithm: AES_ALG },
	identity: keyRef,
	labels: { title: "editor.aes.keys", add: "editor.aes.add", show: "editor.aes.show_keys" },
	columns: [
		{ key: "id", label: "editor.aes.id", type: "int", min: 0, max: 255 },
		{ key: "algorithm", label: "editor.nxdn.algorithm", type: "select", options: () => ALGORITHMS },
		{ label: "editor.aes.material", forRow: (row) => ({ key: "key", type: "hexbytes", secret: true,
			label: row.algorithm === ARC4_ALG ? "editor.aes.arc4_key" : "editor.aes.key", bytes: keyBytes(row.algorithm),
			generate: () => randomAesKey(globalThis.crypto, keyBytes(row.algorithm)) }) },
	],
	decode(v) {
		if ((v[1] !== AES_ALG && v[1] !== ARC4_ALG) || v.length !== 5 + keyBytes(v[1]) || v[3] !== 0) return null;
		return { id: v[2], ...(v[1] === ARC4_ALG ? { algorithm: ARC4_ALG } : {}), key: hex(v.subarray(5)), flags: v[4] };
	},
	encode(system, { id, algorithm = AES_ALG, key, flags = 0 }) {
		const bytes = unhex(key);
		if (bytes?.length !== keyBytes(algorithm) || !Number.isInteger(id) || id < 0 || id > 255)
			throw new Error("Invalid AES traffic key");
		const v = new Uint8Array(5 + bytes.length);
		v.set([system, algorithm, id, 0, flags]);
		v.set(bytes, 5);
		return v;
	},
};

export const aesSystem = {
	id: AES_KIND, feature: "DMR_AES", idLen: 1, conventional: true, defaultTx: true,
	sharingHelp: "editor.aes.sharing_help",
	newFields: () => ({ network: 1 }), decode: (v) => ({ network: v?.[0] ?? 1 }),
	encode: (p, prev) => { const v = grow(prev, 1); v[0] = p.network; return v; },
	identity: (p) => String(p.network), classes: [], ownedKeys: () => [], validate() {},
	fields: () => [{ key: "network", label: "editor.aes.network", type: "int", min: 0, max: 255 }],
	traffic: dmrTraffic,
};
