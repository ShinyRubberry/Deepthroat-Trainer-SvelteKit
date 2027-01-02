export type ReleaseAsset = { name: string; browser_download_url: string };
export type Release = {
	tag_name: string;
	name?: string;
	html_url?: string;
	published_at?: string;
	body?: string;
	prerelease?: boolean;
	draft?: boolean;
	assets: ReleaseAsset[];
};
export type PowerState = { session_active: boolean; battery_known: boolean; battery_v: number };

/** Cell voltage below which an update is refused; about a third of charge. */
export const MIN_UPDATE_BATTERY_V = 3.6;

function versionParts(version: string): number[] | null {
	const match = /^v?(\d+(?:\.\d+)*)(?:[-+].*)?$/i.exec(version.trim());
	return match ? match[1].split('.').map(Number) : null;
}

export function isNewerStableRelease(release: Release, current: string): boolean {
	if (release.prerelease || release.draft) return false;
	const candidate = versionParts(release.tag_name);
	const installed = versionParts(current);
	if (!candidate || !installed) return false;
	for (let i = 0; i < Math.max(candidate.length, installed.length); i++) {
		const a = candidate[i] ?? 0;
		const b = installed[i] ?? 0;
		if (a !== b) return a > b;
	}
	return false;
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
	if (state.session_active) return 'Stop the running session in Play before installing an update.';
	if (state.battery_known && state.battery_v < MIN_UPDATE_BATTERY_V) {
		return `Battery too low (${state.battery_v.toFixed(2)} V). Connect USB power to install an update.`;
	}
	return null;
}

export function boardLabel(target: string): string {
	if (target === 'amoled-132') return 'AMOLED 1.32';
	if (target === 'amoled-175') return 'AMOLED 1.75';
	return target;
}

export function updatePowerWarning(state: PowerState): string | null {
	return state.battery_known
		? null
		: 'Battery level is unknown on this board — keep USB power connected until the update finishes.';
}
