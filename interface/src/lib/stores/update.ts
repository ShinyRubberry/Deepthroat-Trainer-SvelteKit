import { writable, get } from 'svelte/store';
import { page } from '$app/state';
import { user } from '$lib/stores/user';
import { isNewerStableRelease, otaAsset, type Release } from '$lib/firmwareUpdate';

/* One shared answer to "is there a firmware update?" so the navbar pill, the
 * System tab badge and the Update card all say the same thing. */
export const availableRelease = writable<Release | undefined>(undefined);

let started = false;

export async function checkForUpdate() {
	try {
		const response = await fetch(`https://api.github.com/repos/${page.data.github}/releases/latest`, {
			method: 'GET',
			headers: {
				accept: 'application/vnd.github+json',
				'X-GitHub-Api-Version': '2022-11-28'
			}
		});
		// 404: the repository has no releases yet.
		if (response.status === 404) {
			availableRelease.set(undefined);
			return;
		}
		if (!response.ok) return;
		const results: Release = await response.json();
		if (
			isNewerStableRelease(results, page.data.features.firmware_version) &&
			otaAsset(results, page.data.features.firmware_built_target)
		) {
			availableRelease.set(results);
		} else {
			availableRelease.set(undefined);
		}
	} catch (error) {
		console.warn(error);
	}
}

export function ensureUpdateCheck() {
	if (started) return;
	if (!page.data.features.download_firmware) return;
	if (page.data.features.security && !get(user).admin) return;
	started = true;
	checkForUpdate();
	setInterval(checkForUpdate, 60 * 60 * 1000);
}
