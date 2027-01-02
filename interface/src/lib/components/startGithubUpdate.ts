import { modals } from 'svelte-modals';
import { get } from 'svelte/store';
import { page } from '$app/state';
import { user } from '$lib/stores/user';
import { telemetry } from '$lib/stores/telemetry';
import { notifications } from '$lib/components/toasts/notifications';
import { openModal } from '$lib/components/openModal';
import ConfirmDialog from '$lib/components/ConfirmDialog.svelte';
import InfoDialog from '$lib/components/InfoDialog.svelte';
import FirmwareUpdateDialog from '$lib/components/FirmwareUpdateDialog.svelte';
import {
	otaAsset,
	updateBlockReason,
	updatePowerWarning,
	type PowerState,
	type Release
} from '$lib/firmwareUpdate';
import Cancel from '~icons/tabler/x';
import Check from '~icons/tabler/check';
import CloudDown from '~icons/tabler/cloud-download';

export function startGithubUpdate(release: Release, state: PowerState) {
	const asset = otaAsset(release, page.data.features.firmware_built_target);
	if (!asset) {
		openModal(InfoDialog, {
			title: 'No matching firmware found',
			message:
				'No matching firmware was found for the current device. Upload the firmware manually or build from sources.',
			dismiss: { label: 'OK', icon: Check },
			onDismiss: () => modals.close()
		});
		return;
	}

	const blocked = updateBlockReason(state);
	if (blocked) {
		notifications.error(blocked, 5000);
		return;
	}

	const warning = updatePowerWarning(state);
	openModal(ConfirmDialog, {
		title: `Install ${release.tag_name}?`,
		message:
			'The trainer downloads the update from GitHub, installs it and restarts. Keep it powered until the update finishes.' +
			(warning ? ' ' + warning : ''),
		labels: {
			cancel: { label: 'Cancel', icon: Cancel },
			confirm: { label: 'Install', icon: CloudDown }
		},
		onConfirm: async () => {
			telemetry.setOTAStatus({ status: 'none', progress: 0, error: '' });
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
					const reason = (await response.text()).trim();
					notifications.error(reason || `Update rejected (${response.status})`, 6000);
					return;
				}
				openModal(FirmwareUpdateDialog, { title: 'Updating Firmware' });
			} catch (error) {
				console.error('Error:', error);
				notifications.error('Could not reach the device.', 5000);
			}
		}
	});
}
