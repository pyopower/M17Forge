// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 M17Forge contributors
// The footer's share card. The networks are plain links, with nothing loaded from them. The device's own share menu and
// "Copy link" need the browser's help, so their buttons show only where it gives it.

const COPIED_MS = 2000;

export function initShare(box, nav = navigator, title = "M17Forge") {
	if (!box) return;
	const url = box.dataset.url;
	const native = box.querySelector(".share-native");
	const copy = box.querySelector(".share-copy");
	if (nav.share) {
		native.hidden = false;
		native.addEventListener("click", () => nav.share({ title, url }).catch(() => { /* closed without sharing */ }));
	}
	if (nav.clipboard?.writeText) {
		const label = copy.textContent;
		copy.hidden = false;
		copy.addEventListener("click", async () => {
			try {
				await nav.clipboard.writeText(url);
			} catch (e) {
				return;		// refused: the label doesn't say it was copied
			}
			copy.textContent = copy.dataset.done;
			setTimeout(() => { copy.textContent = label; }, COPIED_MS);
		});
	}
}
