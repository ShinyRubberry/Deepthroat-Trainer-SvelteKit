import { get } from 'svelte/store';
import { page } from '$app/state';
import { user } from '$lib/stores/user';
import { isNewerStableRelease, otaAsset, type Release } from '$lib/firmwareUpdate';

const CHECK_INTERVAL_MS = 60 * 60 * 1000;

/** One shared answer to "is there a firmware update for this board?" across all surfaces. */
class UpdateStore {
	status = $state<'idle' | 'loading' | 'ready' | 'error'>('idle');
	refreshing = $state(false);
	releases = $state<Release[]>([]);
	errorKind = $state<'rate-limit' | 'network'>('network');
	lastSuccess = $state(0);
	restarting = $state(false);
	private timer: ReturnType<typeof setInterval> | undefined;
	private watchingUser = false;

	/** All newer stable releases, newest first (may include ones still uploading images). */
	get newer(): Release[] {
		return this.releases.filter((release) =>
			isNewerStableRelease(release, page.data.features.firmware_version)
		);
	}

	/** Newer stable releases that actually have an OTA image for this board. */
	get installable(): Release[] {
		const target = page.data.features.firmware_built_target;
		return this.newer.filter((release) => !!otaAsset(release, target));
	}

	/** Newer tags that do not yet have an OTA image for this board. */
	get building(): Release[] {
		const target = page.data.features.firmware_built_target;
		return this.newer.filter((release) => !otaAsset(release, target));
	}

	private canSeeUpdates(): boolean {
		if (!page.data.features.download_firmware) return false;
		return !page.data.features.security || get(user).admin;
	}

	/** The single recommended update, shown consistently on navbar, Settings and tab dot. */
	get available(): Release | undefined {
		if (!this.canSeeUpdates()) return undefined;
		return this.installable[0];
	}

	/** True once the check failed and the user is not looking at fresh cached results. */
	get checkFailed(): boolean {
		return this.status === 'error' && this.installable.length === 0;
	}

	start() {
		if (!this.watchingUser) {
			this.watchingUser = true;
			user.subscribe(($u) => {
				if (!$u.admin || !$u.bearer_token) this.reset();
			});
		}
		if (this.timer || !this.canSeeUpdates()) return;
		this.refresh();
		this.timer = setInterval(() => this.refresh(), CHECK_INTERVAL_MS);
	}

	reset() {
		if (this.timer) clearInterval(this.timer);
		this.timer = undefined;
		this.status = 'idle';
		this.refreshing = false;
		this.releases = [];
		this.lastSuccess = 0;
	}

	async refresh() {
		if (this.refreshing) return;
		if (this.releases.length === 0) this.status = 'loading';
		this.refreshing = true;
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
			if (!response.ok) {
				this.errorKind = response.status === 403 || response.status === 429 ? 'rate-limit' : 'network';
				this.status = this.releases.length > 0 ? 'ready' : 'error';
				return;
			}
			this.releases = await response.json();
			this.lastSuccess = Date.now();
			this.status = 'ready';
		} catch {
			this.errorKind = 'network';
			this.status = this.releases.length > 0 ? 'ready' : 'error';
		} finally {
			this.refreshing = false;
		}
	}
}

export const updates = new UpdateStore();
