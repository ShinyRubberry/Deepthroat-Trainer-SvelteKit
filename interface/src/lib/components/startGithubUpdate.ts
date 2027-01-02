import { modals } from 'svelte-modals';
import { get } from 'svelte/store';
import { page } from '$app/state';
import { user } from '$lib/stores/user';
import { telemetry } from '$lib/stores/telemetry';
import { openModal } from '$lib/components/openModal';
import InfoDialog from '$lib/components/InfoDialog.svelte';
import FirmwareInstallDialog from '$lib/components/FirmwareInstallDialog.svelte';
import FirmwareUpdateDialog from '$lib/components/FirmwareUpdateDialog.svelte';
import { boardLabel, otaAsset, type Release } from '$lib/firmwareUpdate';
import Check from '~icons/tabler/check';

export type StartResult = { ok: true } | { ok: false; error: string };

export function startGithubUpdate(release: Release) {
	const asset = otaAsset(release, page.data.features.firmware_built_target);
	if (!asset) {
		openModal(InfoDialog, {
			title: 'No image for this board yet',
			message: `Release ${release.tag_name} does not include an update image for ${boardLabel(page.data.features.firmware_built_target)} yet. The build may still be running on GitHub — check again in a few minutes.`,
			dismiss: { label: 'Got it', icon: Check },
			onDismiss: () => modals.close()
		});
		return;
	}

	openModal(FirmwareInstallDialog, {
		release,
		onConfirm: async (): Promise<StartResult> => {
			try {
				const response = await fetch('/rest/downloadUpdate', {
					method: 'POST',
					headers: {
						Authorization: page.data.features.security ? 'Bearer ' + get(user).bearer_token : 'Basic',
						'Content-Type': 'application/json'
					},
					body: JSON.stringify({ download_url: asset.browser_download_url })
				});
				if (!response.ok) {
					const raw = (await response.text()).trim();
					if (response.status === 409) {
						return { ok: false, error: raw || 'The trainer is busy. Stop any running session or update and try again.' };
					}
					if (response.status === 401 || response.status === 403) {
						return { ok: false, error: 'Admin sign-in expired or is not allowed to install updates. Sign in again as admin.' };
					}
					return { ok: false, error: raw || `The trainer could not start the update (HTTP ${response.status}).` };
				}
				telemetry.setOTAStatus({ status: 'preparing', progress: 0, error: '' });
				return { ok: true };
			} catch {
				return { ok: false, error: 'Could not reach the trainer. Check Wi-Fi and try again — no update was started.' };
			}
		},
		onStarted: () => {
			openModal(FirmwareUpdateDialog, {
				title: 'Updating Firmware',
				targetVersion: release.tag_name,
				mode: 'download'
			});
		}
	});
}
