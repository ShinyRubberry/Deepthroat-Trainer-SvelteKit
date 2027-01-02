import { compareVersions } from 'compare-versions';

export type ReleaseAsset = { name: string; browser_download_url: string };
export type Release = {
	tag_name: string;
	prerelease?: boolean;
	draft?: boolean;
	assets: ReleaseAsset[];
};
export type PowerState = { session_active: boolean; battery_known: boolean; battery_v: number };

/** Cell voltage below which an update is refused; about a third of charge. */
export const MIN_UPDATE_BATTERY_V = 3.6;

export function isNewerStableRelease(release: Release, current: string): boolean {
	if (release.prerelease || release.draft) return false;
	try {
		return compareVersions(release.tag_name, current) === 1;
	} catch {
		return false;
	}
}

/** The app-only OTA image for this board; never the merged webflash image. */
export function otaAsset(release: Release, target: string): ReleaseAsset | undefined {
	return release.assets.find(
		(asset) =>
			asset.name.endsWith('.bin') &&
			asset.name.includes(target) &&
			!asset.name.includes('_webflash')
	);
}

export function updateBlockReason(state: PowerState): string | null {
	if (state.session_active) return 'A session is running. Stop it before updating.';
	if (state.battery_known && state.battery_v < MIN_UPDATE_BATTERY_V) {
		return 'Battery too low. Connect USB power before updating.';
	}
	return null;
}

export function updatePowerWarning(state: PowerState): string | null {
	return state.battery_known
		? null
		: 'Battery level is unknown on this board — keep USB power connected until the update finishes.';
}
