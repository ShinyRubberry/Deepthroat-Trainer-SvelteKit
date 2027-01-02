import { get } from 'svelte/store';
import { page } from '$app/state';
import { user } from '$lib/stores/user';
import { isNewerStableRelease, otaAsset, type Release } from '$lib/firmwareUpdate';

const CHECK_INTERVAL_MS = 60 * 60 * 1000;

/** One shared view of GitHub releases for the badge, the Settings marker and the Update page. */
class UpdateStore {
	status = $state<'idle' | 'loading' | 'ready' | 'error'>('idle');
	releases = $state<Release[]>([]);
	private lastSuccess = 0;
	private timer: ReturnType<typeof setInterval> | undefined;

	/** Newer stable releases, newest first. */
	get newer(): Release[] {
		return this.releases.filter((release) =>
			isNewerStableRelease(release, page.data.features.firmware_version)
		);
	}

	/** The newest release with an image for this board, if the check is fresh. */
	get available(): Release | undefined {
		const fresh = this.lastSuccess > 0 && Date.now() - this.lastSuccess < CHECK_INTERVAL_MS;
		if (this.status !== 'ready' && !(this.status === 'error' && fresh)) return undefined;
		const target = page.data.features.firmware_built_target;
		return this.newer.find((release) => otaAsset(release, target));
	}

	/** Start the hourly check once; safe to call from every surface that shows updates. */
	start() {
		if (this.timer || !page.data.features.download_firmware) return;
		if (page.data.features.security && !get(user).admin) return;
		this.refresh();
		this.timer = setInterval(() => this.refresh(), CHECK_INTERVAL_MS);
	}

	async refresh() {
		this.status = 'loading';
		try {
			const response = await fetch(
				`https://api.github.com/repos/${page.data.github}/releases`,
				{
					method: 'GET',
					headers: {
						accept: 'application/vnd.github+json',
						'X-GitHub-Api-Version': '2022-11-28'
					}
				}
			);
			if (!response.ok) throw new Error(`GitHub answered ${response.status}`);
			this.releases = await response.json();
			this.lastSuccess = Date.now();
			this.status = 'ready';
		} catch (error) {
			console.warn(error);
			this.status = 'error';
		}
	}
}

export const updates = new UpdateStore();
