<script lang="ts">
	import { onDestroy } from 'svelte';
	import { modals, onBeforeClose } from 'svelte-modals';
	import { fly } from 'svelte/transition';
	import { page } from '$app/state';
	import { telemetry } from '$lib/stores/telemetry';
	import { updates } from '$lib/updateStore.svelte';
	import { modalFlyParams, modalFocus } from './modalA11y';
	import Check from '~icons/tabler/check';
	import AlertCircle from '~icons/tabler/alert-circle';
	import AlertTriangle from '~icons/tabler/alert-triangle';
	import Refresh from '~icons/tabler/refresh';
	import Loader from '~icons/tabler/loader-2';
	import External from '~icons/tabler/external-link';

	interface Props {
		isOpen: boolean;
		title?: string;
		targetVersion?: string;
		mode?: 'download' | 'upload';
	}

	let { isOpen, title = 'Updating Firmware', targetVersion, mode = 'download' }: Props = $props();

	let currentStatus = $derived($telemetry.ota_status.status);
	let currentProgress = $derived($telemetry.ota_status.progress);
	let currentBytes = $derived($telemetry.ota_status.bytes_written ?? 0);
	let totalBytes = $derived($telemetry.ota_status.total_bytes ?? 0);
	let currentError = $derived($telemetry.ota_status.error);

	type Phase = 'working' | 'restarting' | 'verifying-manual' | 'done' | 'timeout';
	let phase = $state<Phase>('working');
	let rechecking = $state(false);
	let runId = 0;
	let verifyStarted = false;
	let timerId: ReturnType<typeof setInterval> | undefined;
	let elapsedTimer: ReturnType<typeof setInterval> | undefined;
	let elapsed = $state(0);
	let countdownValue = $state(10);

	function stopTimers() {
		if (timerId) clearInterval(timerId);
		if (elapsedTimer) clearInterval(elapsedTimer);
	}

	function resetOtaTelemetry() {
		telemetry.setOTAStatus({ status: 'none', progress: 0, error: '' });
	}

	function hardReload() {
		stopTimers();
		updates.restarting = false;
		resetOtaTelemetry();
		const url = new URL(window.location.href);
		url.searchParams.set('t', String(Date.now()));
		window.location.href = url.toString();
	}

	const view = $derived.by<Phase | 'error'>(() => {
		if (phase !== 'working') return phase;
		return currentStatus === 'error' ? 'error' : 'working';
	});

	function plainError(raw: string): string {
		const text = raw.toLowerCase();
		if (text.includes('ssl') || text.includes('cert') || text.includes('handshake')) {
			return "The trainer couldn't make a secure connection to GitHub's download server.";
		}
		if (text.includes('connection') || text.includes('timeout') || text.includes('refused')) {
			return 'The download was interrupted before it finished. The trainer still runs its previous firmware.';
		}
		if (text.includes('md5')) {
			return "The file didn't match its checksum, so the old firmware is still in place.";
		}
		if (text.includes('space') || text.includes('size')) {
			return 'The file is too large for the free application slot on this trainer.';
		}
		return 'The update did not finish. Your previous firmware is still running.';
	}

	const viewMessage = $derived.by(() => {
		switch (view) {
			case 'done':
				return targetVersion ? `Updated to ${targetVersion}.` : 'Trainer is back online after the update.';
			case 'timeout':
				return 'The trainer has not come back yet.';
			case 'error':
				return plainError(currentError || '');
			case 'restarting':
				return 'Restarting the trainer…';
			case 'verifying-manual':
				return 'Restarting the trainer and checking it comes back…';
			default:
				if (mode === 'upload') {
					return currentStatus === 'progress' ? 'Uploading and writing firmware…' : 'Sending firmware to the trainer…';
				}
				return currentStatus === 'progress' ? 'Downloading and installing update…' : 'Starting secure download…';
		}
	});

	const mbText = $derived(
		totalBytes > 0 ? `${(currentBytes / 1048576).toFixed(2)} / ${(totalBytes / 1048576).toFixed(2)} MB` : ''
	);

	const srAnnouncement = $derived.by(() => {
		if (view === 'done') return 'Update complete. Reloading page in 10 seconds.';
		if (view === 'error') return `Update failed. ${viewMessage}`;
		if (view === 'timeout') return 'The trainer has not come back yet.';
		if (view === 'restarting' || view === 'verifying-manual') return 'Restarting trainer and checking version.';
		if (currentStatus === 'progress' && currentProgress > 0) {
			return `Update progress ${Math.floor(currentProgress / 10) * 10} percent`;
		}
		return 'Update starting';
	});

	async function pollUntilBack(maxMs: number, requireVersion: boolean, isManualCheck = false) {
		const myRun = ++runId;
		if (isManualCheck) rechecking = true;
		phase = requireVersion ? 'restarting' : 'verifying-manual';
		const want = (targetVersion ?? '').replace(/^v/, '');
		const deadline = Date.now() + maxMs;
		const startedAt = Date.now();
		let sawOffline = false;
		if (elapsedTimer) clearInterval(elapsedTimer);
		elapsed = 0;
		elapsedTimer = setInterval(() => {
			elapsed = Math.floor((Date.now() - startedAt) / 1000);
		}, 1000);

		while (myRun === runId && Date.now() < deadline) {
			try {
				const response = await fetch('/rest/features?t=' + Date.now(), { cache: 'no-store' });
				if (response.ok) {
					const features = await response.json();
					const versionOk = !requireVersion || features.firmware_version === want;
					const enoughGrace = isManualCheck || sawOffline || Date.now() - startedAt > 5000;
					if (versionOk && (requireVersion || enoughGrace)) {
						if (myRun === runId) {
							stopTimers();
							phase = 'done';
							updates.restarting = false;
							rechecking = false;
						}
						return;
					}
				}
			} catch {
				sawOffline = true;
			}
			await new Promise((resolve) => setTimeout(resolve, 2000));
		}
		if (myRun === runId) {
			if (elapsedTimer) clearInterval(elapsedTimer);
			rechecking = false;
			phase = 'timeout';
			updates.restarting = false;
		}
	}

	function cancelRecheck() {
		runId++;
		rechecking = false;
		if (elapsedTimer) clearInterval(elapsedTimer);
		phase = 'timeout';
		updates.restarting = false;
	}

	function leaveDialog(clearStatus: boolean) {
		stopTimers();
		runId++;
		rechecking = false;
		updates.restarting = false;
		if (clearStatus) resetOtaTelemetry();
	}

	$effect(() => {
		if (currentStatus === 'finished' && !verifyStarted) {
			verifyStarted = true;
			updates.restarting = true;
			pollUntilBack(90_000, !!targetVersion);
		}
	});

	$effect(() => {
		if (view !== 'done') return;
		countdownValue = 10;
		if (timerId) clearInterval(timerId);
		timerId = setInterval(() => {
			countdownValue--;
			if (countdownValue <= 0) hardReload();
		}, 1000);
		return () => {
			if (timerId) clearInterval(timerId);
		};
	});

	onBeforeClose(() => {
		if (phase === 'done') {
			hardReload();
			return false;
		}
		// Leaving the dialog never stops the trainer's own task; keep telemetry live in background.
		leaveDialog(false);
		return true;
	});

	onDestroy(() => {
		stopTimers();
		runId++;
	});
</script>

{#if isOpen}
	<div
		role="dialog"
		aria-modal="true"
		aria-labelledby="firmware-update-title"
		class="pointer-events-none fixed inset-0 z-50 flex items-center justify-center p-4 backdrop-blur-sm"
		transition:fly={modalFlyParams()}
		use:modalFocus
	>
		<div
			class="dialog-panel rounded-box bg-base-100 pointer-events-auto flex max-h-[90dvh] w-full max-w-md flex-col overflow-hidden"
		>
			<div class="dialog-head shrink-0">
				<h2 id="firmware-update-title" class="dialog-title">{title}</h2>
			</div>

			<div
				class="dialog-body flex min-h-0 flex-1 flex-col items-center justify-center space-y-5 overflow-y-auto text-center"
			>
				<p class="sr-only" aria-live="polite">{srAnnouncement}</p>

				<div class="flex h-40 w-40 shrink-0 items-center justify-center">
					{#if view === 'error'}
						<div class="flex h-24 w-24 items-center justify-center rounded-full bg-error/10">
							<AlertCircle class="text-error h-14 w-14" />
						</div>
					{:else if view === 'timeout'}
						<div class="flex h-24 w-24 items-center justify-center rounded-full bg-warning/10">
							<AlertTriangle class="text-warning h-14 w-14" />
						</div>
					{:else if view === 'done'}
						<div class="flex h-24 w-24 items-center justify-center rounded-full bg-success/10">
							<Check class="text-success h-14 w-14" />
						</div>
					{:else if currentStatus === 'progress' && currentProgress > 0 && view === 'working'}
						<div
							class="radial-progress"
							style="--value:{currentProgress}; --size:10rem; --thickness: 0.5rem; color: var(--dtt-cyan);"
							role="progressbar"
							aria-label="Update progress"
							aria-valuemin="0"
							aria-valuemax="100"
							aria-valuenow={currentProgress}
						>
							<span class="text-3xl font-bold">{currentProgress}%</span>
						</div>
					{:else}
						<Loader class="h-16 w-16 animate-spin" style="color: var(--dtt-cyan);" />
					{/if}
				</div>

				<p
					class="text-lg font-medium {view === 'error'
						? 'text-error'
						: view === 'timeout'
							? 'text-warning'
							: 'text-base-content'}"
				>
					{viewMessage}
				</p>

				{#if view === 'working' && mbText}
					<p class="text-base-content/70 text-sm tabular-nums">{mbText}</p>
				{:else if view === 'restarting' || view === 'verifying-manual'}
					<p class="text-base-content/70 text-sm tabular-nums">
						{elapsed}s elapsed — keep the trainer powered on Wi-Fi.
					</p>
				{/if}

				{#if view === 'done'}
					<p class="text-base-content/70 text-sm">
						Reloading page in {countdownValue} {countdownValue === 1 ? 'second' : 'seconds'}…
					</p>
				{:else if view === 'timeout'}
					<ol class="text-base-content/80 mx-auto max-w-xs list-decimal space-y-1.5 text-left text-sm">
						<li>Press “Check again” — the trainer may still be joining Wi-Fi.</li>
						<li>If it stays offline, switch the trainer's power off and on once, wait 20 seconds, then check.</li>
						<li>
							Last resort: flash
							<span class="font-mono text-xs">DTT-Trainer_{page.data.features.firmware_built_target}_…_webflash.bin</span>
							over USB at offset 0x0 (not the smaller OTA .bin).
						</li>
					</ol>
				{:else if view === 'error'}
					<p class="text-base-content/70 text-sm">Your trainer was not changed and still runs its previous firmware.</p>
					{#if currentError}
						<details class="text-base-content/60 w-full text-left text-xs">
							<summary class="cursor-pointer">Technical details</summary>
							<p class="mt-1 break-words font-mono">{currentError}</p>
						</details>
					{/if}
				{:else}
					<p class="text-base-content/70 text-sm">
						Keep the trainer powered on Wi-Fi. Closing this dialog does not stop the update on the trainer.
					</p>
				{/if}
			</div>

			<div class="dialog-foot shrink-0">
				{#if rechecking}
					<button class="btn btn-ghost" onclick={cancelRecheck}>Stop checking</button>
				{:else if view === 'timeout'}
					<button class="btn btn-ghost" onclick={() => { leaveDialog(true); modals.closeAll(); }}>Close</button>
					<button
						class="btn btn-primary inline-flex items-center gap-2"
						onclick={() => pollUntilBack(30_000, !!targetVersion, true)}
					>
						<Refresh class="h-4 w-4" />
						Check again
					</button>
				{:else if view === 'done'}
					<button class="btn btn-primary inline-flex items-center gap-2" onclick={hardReload}>
						<Refresh class="h-4 w-4" />
						Reload now
					</button>
				{:else if view === 'error'}
					<button class="btn btn-primary" onclick={() => { leaveDialog(true); modals.closeAll(); }}>Close</button>
				{:else}
					<button
						class="btn btn-ghost"
						onclick={() => { leaveDialog(false); modals.closeAll(); }}
						data-autofocus
					>
						<External class="h-4 w-4" />
						Run in background
					</button>
				{/if}
			</div>
		</div>
	</div>
{/if}
