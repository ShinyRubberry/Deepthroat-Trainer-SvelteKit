<script lang="ts">
	import { openModal } from '$lib/components/openModal';
	import { modals } from 'svelte-modals';
	import { user } from '$lib/stores/user';
	import { page } from '$app/state';
	import { telemetry } from '$lib/stores/telemetry';
	import ConfirmDialog from '$lib/components/ConfirmDialog.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import FirmwareUpdateDialog from '$lib/components/FirmwareUpdateDialog.svelte';
	import { trainer } from '$lib/trainer/client.svelte';
	import { boardLabel, updateBlockReason, uploadFileError } from '$lib/firmwareUpdate';
	import FileUpload from '~icons/tabler/file-upload';
	import AlertCircle from '~icons/tabler/alert-circle';
	import AlertTriangle from '~icons/tabler/alert-triangle';
	import Check from '~icons/tabler/check';
import Cancel from '~icons/tabler/x';

	let open = $state(false);
	let files: FileList | undefined = $state();
	let fileInput: HTMLInputElement = $state()!;
	let validationError = $state('');
	let busy = $state(false);
	let manualUploadActive = false;

	const target = $derived(page.data.features.firmware_built_target);
	const board = $derived(boardLabel(target));
	const expectedHint = $derived(`DTT-Trainer_${target}_<version>.bin`);
	const blocked = $derived(updateBlockReason(trainer.state));

	$effect(() => {
		const status = $telemetry.ota_status.status;
		if (manualUploadActive && (status === 'finished' || status === 'error')) {
			busy = false;
			manualUploadActive = false;
		}
	});

	function handleFileChange() {
		validationError = '';
		if (!files || files.length === 0) return;
		const err = uploadFileError(files[0].name, target);
		if (err) {
			validationError = err;
			if (fileInput) {
				fileInput.value = '';
				files = undefined;
			}
			return;
		}
		confirmUpload(files[0]);
	}

	function confirmUpload(file: File) {
		const sizeMb = (file.size / (1024 * 1024)).toFixed(2);
		const note =
			target === 'amoled-175'
				? '\n\nKeep USB power connected — battery level cannot be read on AMOLED 1.75.'
				: '';
		openModal(ConfirmDialog, {
			title: `Upload ${file.name}?`,
			message: `This replaces the trainer's firmware with the selected file.\n\nFile: ${file.name} (${sizeMb} MB)\nBoard: ${board}\n\nKeep the trainer powered on Wi-Fi — it restarts when finished.${note}`,
			labels: {
				cancel: { label: 'Cancel', icon: Cancel },
				confirm: { label: 'Upload and install', icon: FileUpload }
			},
			onConfirm: async () => {
				modals.close();
				await runUpload();
			}
		});
	}

	async function runUpload() {
		if (!files || files.length === 0 || busy) return;
		busy = true;
		manualUploadActive = true;
		telemetry.setOTAStatus({ status: 'none', progress: 0, error: '' });
		openModal(FirmwareUpdateDialog, {
			title: 'Installing from file',
			mode: 'upload'
		});

		try {
			const formData = new FormData();
			formData.append('file', files[0]);
			const response = await fetch('/rest/uploadFirmware', {
				method: 'POST',
				headers: {
					Authorization: page.data.features.security ? 'Bearer ' + $user.bearer_token : 'Basic'
				},
				body: formData
			});
			if (!response.ok) {
				const detail = (await response.text()).trim();
				telemetry.setOTAStatus({
					status: 'error',
					progress: 0,
					error: detail || `Upload rejected (HTTP ${response.status})`
				});
				busy = false;
				manualUploadActive = false;
			}
		} catch {
			if ($telemetry.ota_status.status === 'none' || $telemetry.ota_status.status === 'preparing') {
				telemetry.setOTAStatus({
					status: 'error',
					progress: 0,
					error: 'Connection to the trainer dropped during upload. Check Wi-Fi and try again.'
				});
			}
			busy = false;
			manualUploadActive = false;
		} finally {
			if (fileInput) {
				fileInput.value = '';
				files = undefined;
			}
		}
	}
</script>

<SettingsCard bind:open collapsible={true}>
	{#snippet icon()}
		<FileUpload />
	{/snippet}
	{#snippet title()}
		<span>Install from a file</span>
	{/snippet}

	<p class="text-base-content/80 text-sm leading-relaxed">
		For recovery or a specific version. Choose the OTA update image for
		<strong>{board}</strong>, named like <code class="font-mono text-xs">{expectedHint}</code> — never
		a file ending in <code class="font-mono text-xs">_webflash.bin</code> (that one is only for USB
		flashing) and never another board's file.
	</p>

	{#if blocked}
		<div class="alert alert-warning" role="status">
			<AlertTriangle class="h-5 w-5 shrink-0" />
			<span>{blocked}</span>
		</div>
	{/if}

	<label for="binFile" class="label text-sm font-semibold text-base-content">OTA firmware file (.bin)</label>
	<input
		type="file"
		id="binFile"
		bind:this={fileInput}
		bind:files
		class="file-input w-full"
		accept=".bin"
		aria-describedby="upload-file-help"
		disabled={!!blocked || busy}
		onchange={handleFileChange}
	/>
	<p id="upload-file-help" class="sr-only">
		Must be the OTA update image for {board}, ending in .bin without _webflash in its name.
	</p>

	{#if validationError}
		<div class="alert alert-error" role="alert">
			<AlertCircle class="h-5 w-5 shrink-0" />
			<span>{validationError}</span>
		</div>
	{/if}

	<div class="text-base-content/60 flex items-start gap-2 text-xs">
		<Check class="mt-0.5 h-4 w-4 shrink-0" />
		<span>No checksum file is needed — the trainer checks the firmware image itself.</span>
	</div>
</SettingsCard>
