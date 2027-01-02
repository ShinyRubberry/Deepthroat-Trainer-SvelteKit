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

/** Cell voltage below which an update is refused. */
export const MIN_UPDATE_BATTERY_V = 3.6;

function parseSemver(version: string): { nums: number[]; pre: string[] | null } | null {
	const match = /^v?(\d+(?:\.\d+)*)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$/.exec(version.trim());
	if (!match) return null;
	return { nums: match[1].split('.').map(Number), pre: match[2] ? match[2].split('.') : null };
}

export function isNewerStableRelease(release: Release, current: string): boolean {
	if (release.prerelease || release.draft) return false;
	const candidate = parseSemver(release.tag_name);
	const installed = parseSemver(current);
	if (!candidate || candidate.pre !== null || !installed) return false;
	for (let i = 0; i < Math.max(candidate.nums.length, installed.nums.length); i++) {
		const a = candidate.nums[i] ?? 0;
		const b = installed.nums[i] ?? 0;
		if (a !== b) return a > b;
	}
	// Equal numbers: a stable release is newer than an installed pre-release of that version.
	return installed.pre !== null;
}

/** The app-only OTA image for this board; never the merged webflash image. */
export function otaAsset(release: Release, target: string): ReleaseAsset | undefined {
	const versionDashes = release.tag_name.replace(/^v/, '').replace(/\./g, '-');
	const canonical = `DTT-Trainer_${target}_${versionDashes}.bin`;
	const exact = release.assets.find((asset) => asset.name === canonical);
	if (exact) return exact;
	return release.assets.find(
		(asset) =>
			asset.name.toLowerCase().endsWith('.bin') &&
			asset.name.includes(target) &&
			!asset.name.toLowerCase().includes('_webflash')
	);
}

export function updateBlockReason(state: PowerState): string | null {
	if (state.session_active) return 'A session is running. Stop it in Play before installing an update.';
	if (state.battery_known && state.battery_v < MIN_UPDATE_BATTERY_V) {
		return `Battery is low (${state.battery_v.toFixed(2)} V). Connect USB power before updating.`;
	}
	return null;
}

export function boardLabel(target: string): string {
	if (target === 'amoled-132') return 'AMOLED 1.32';
	if (target === 'amoled-175') return 'AMOLED 1.75';
	return target;
}

/** Only the 1.75 lacks battery telemetry; a 1.32 without a reading yet should not warn. */
export function updatePowerWarning(target: string): string | null {
	return target === 'amoled-175'
		? 'Battery level cannot be read on AMOLED 1.75 — keep USB power connected until the update finishes.'
		: null;
}

export type NotesBlock =
	| { type: 'heading'; text: string }
	| { type: 'list'; items: string[] }
	| { type: 'text'; text: string };

function cleanInline(text: string): string {
	return text.replace(/\*\*(.+?)\*\*/g, '$1').replace(/`([^`]+)`/g, '$1').trim();
}

/** Render GitHub markdown notes as structured text blocks — never raw HTML. */
export function notesToBlocks(body?: string): NotesBlock[] {
	const blocks: NotesBlock[] = [];
	let list: string[] | null = null;
	const flushList = () => {
		if (list && list.length) blocks.push({ type: 'list', items: list });
		list = null;
	};

	for (const rawLine of (body ?? '').split(/\r?\n/)) {
		const line = rawLine.trim();
		if (!line) {
			flushList();
			continue;
		}
		const heading = /^#{1,6}\s+(.*)$/.exec(line);
		const item = /^[-*]\s+(.*)$/.exec(line);
		if (heading) {
			flushList();
			blocks.push({ type: 'heading', text: cleanInline(heading[1]) });
		} else if (item) {
			if (!list) list = [];
			list.push(cleanInline(item[1]));
		} else {
			flushList();
			blocks.push({ type: 'text', text: cleanInline(line) });
		}
	}
	flushList();
	return blocks;
}

/** Title shown for a release — avoids printing the tag twice when name === tag_name. */
export function releaseTitle(release: Release): string {
	const name = (release.name ?? '').trim();
	if (name && name.toLowerCase() !== release.tag_name.toLowerCase() && name !== release.tag_name.replace(/^v/, '')) {
		return name;
	}
	return release.tag_name;
}

/** Client-side guard before manual OTA file upload; returns error message or null. */
export function uploadFileError(name: string, target: string): string | null {
	const lower = name.toLowerCase();
	if (!lower.endsWith('.bin')) {
		return 'Choose a firmware file ending in .bin. Checksum (.md5) and other files are not needed here.';
	}
	if (lower.includes('_webflash')) {
		return `That file is for USB flashing (_webflash.bin). Choose the update image DTT-Trainer_${target}_… .bin without _webflash in its name.`;
	}
	if (target && !name.includes(target)) {
		return `This file does not match this board (${boardLabel(target)}). Choose the OTA image for ${target}, not another board.`;
	}
	return null;
}
