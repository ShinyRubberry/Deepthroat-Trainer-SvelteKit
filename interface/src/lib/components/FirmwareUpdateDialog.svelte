<script lang="ts">
	import { modals, onBeforeClose } from 'svelte-modals';
	import { focusTrap } from 'svelte-focus-trap';
	import { fly } from 'svelte/transition';
	import { telemetry } from '$lib/stores/telemetry';
	import Cancel from '~icons/tabler/x';
	import Check from '~icons/tabler/check';
	import AlertCircle from '~icons/tabler/alert-circle';
	import Refresh from '~icons/tabler/refresh';
	import Loader from '~icons/tabler/loader-2';

	interface Props {
		isOpen: boolean;
		title?: string;
		/** Release tag the trainer should report after it restarts; omit for manual uploads. */
		targetVersion?: string;
	}

	let { isOpen, title = 'Updating Firmware', targetVersion }: Props = $props();

	let currentStatus = $derived($telemetry.ota_status.status);
	let currentProgress = $derived($telemetry.ota_status.progress);
	let currentError = $derived($telemetry.ota_status.error);

	let updating = $derived(
		currentStatus === 'preparing' || currentStatus === 'progress' || currentStatus === 'none'
	);

	type Phase = 'idle' | 'restarting' | 'done' | 'timeout';
	let phase = $state<Phase>('idle');
	let verifyStarted = false;

	const RELOAD_COUNTDOWN_SECONDS = 10;
	const RETURN_TIMEOUT_MS = 90_000;

	let timerId: ReturnType<typeof setInterval> | undefined = $state();
	let countdown: number = $state(RELOAD_COUNTDOWN_SECONDS);

	let busy = $derived(updating || phase === 'restarting');

	let displayMessage = $derived.by(() => {
		if (phase === 'done') {
			return targetVersion ? `Updated to ${targetVersion}.` : 'Update finished successfully.';
		}
		if (phase === 'timeout') return 'The trainer has not answered with the new version yet.';
		if (currentStatus === 'error') return currentError || 'Update failed.';
		if (phase === 'restarting') return 'Restarting trainer…';
		if (currentStatus === 'progress') return 'Downloading and installing…';
		if (currentStatus === 'preparing') return 'Preparing update…';
		return 'Starting update…';
	});

	function hardReload() {
		// Hard reload with cache bust to load new firmware UI
		window.location.href = window.location.href.split('?')[0] + '?t=' + Date.now();
	}

	async function verifyRestart() {
		phase = 'restarting';
		const want = (targetVersion ?? '').replace(/^v/, '');
		const deadline = Date.now() + RETURN_TIMEOUT_MS;
		while (Date.now() < deadline) {
			try {
				const response = await fetch('/rest/features?t=' + Date.now(), { cache: 'no-store' });
				if (response.ok) {
					const features = await response.json();
					if (!targetVersion || features.firmware_version === want) {
						phase = 'done';
						return;
					}
				}
			} catch {
				/* the trainer is rebooting */
			}
			await new Promise((resolve) => setTimeout(resolve, 2000));
		}
		phase = 'timeout';
	}

	$effect(() => {
		if (currentStatus !== 'finished' || verifyStarted) return;
		verifyStarted = true;
		if (!targetVersion) {
			phase = 'done';
			return;
		}
		verifyRestart();
	});

	$effect(() => {
		if (phase !== 'done') return;
		countdown = RELOAD_COUNTDOWN_SECONDS;
		timerId = setInterval(() => {
			countdown--;
			if (countdown <= 0) {
				clearInterval(timerId);
				modals.closeAll();
				hardReload();
			}
		}, 1000);
		return () => {
			if (timerId) clearInterval(timerId);
		};
	});

	onBeforeClose(() => {
		if (busy) {
			return false; // Prevent closing during update or restart
		}
		if (currentStatus === 'error') {
			telemetry.setOTAStatus({ status: 'none', progress: 0, error: '' });
		}
		return true;
	});
</script>

{#if isOpen}
	<div
		role="dialog"
		aria-modal="true"
		aria-labelledby="firmware-update-title"
		class="pointer-events-none fixed inset-0 z-50 flex items-center justify-center backdrop-blur-sm"
		transition:fly={{ y: 50, duration: 300 }}
		use:focusTrap
	>
		<div
			class="bg-base-100 shadow-2xl rounded-2xl pointer-events-auto flex max-h-[90dvh] w-full max-w-md flex-col overflow-y-auto border border-base-300"
		>
			<div class="flex items-center justify-between p-6 pb-4">
				<h2 id="firmware-update-title" class="text-base-content text-xl font-bold">{title}</h2>
			</div>

			<div class="flex flex-col items-center justify-center px-6 py-8 space-y-5">
				{#if currentStatus === 'error' && phase !== 'timeout'}
					<div class="flex items-center justify-center w-24 h-24 rounded-full bg-error/10">
						<AlertCircle class="h-16 w-16 text-error" />
					</div>
				{:else if phase === 'done'}
					<div class="flex items-center justify-center w-24 h-24 rounded-full bg-success/10">
						<Check class="h-16 w-16 text-success" />
					</div>
				{:else if phase === 'timeout'}
					<div class="flex items-center justify-center w-24 h-24 rounded-full bg-warning/10">
						<AlertCircle class="h-16 w-16 text-warning" />
					</div>
				{:else if currentStatus === 'progress' && currentProgress > 0}
					<div class="relative">
						<div
							class="radial-progress text-primary"
							style="--value:{currentProgress}; --size:10rem; --thickness: 0.5rem;"
							role="progressbar"
							aria-label="Update progress"
							aria-valuemin="0"
							aria-valuemax="100"
							aria-valuenow={currentProgress}
						>
							<span class="text-3xl font-bold">{currentProgress}%</span>
						</div>
					</div>
				{:else}
					<div class="flex items-center justify-center w-40 h-40">
						<Loader class="text-primary h-16 w-16 animate-spin stroke-2" />
					</div>
				{/if}

				<p
					class="text-center text-lg {currentStatus === 'error' && phase !== 'timeout'
						? 'text-error'
						: phase === 'timeout'
							? 'text-warning'
							: 'text-base-content/80'}"
					aria-live="polite"
				>
					{displayMessage}
				</p>

				{#if phase === 'done'}
					<p class="text-sm text-base-content/60 text-center">
						Page will reload automatically in {countdown}
						{countdown === 1 ? 'second' : 'seconds'}...
					</p>
				{:else if phase === 'timeout'}
					<ol class="text-base-content/70 list-decimal space-y-1.5 pl-5 text-left text-sm">
						<li>Wait a few seconds, then press Check again.</li>
						<li>
							If it still does not answer, switch the trainer off and on again, then press Check
							again.
						</li>
						<li>If it still does not return, connect it by USB and flash the release image.</li>
					</ol>
				{:else if currentStatus === 'error'}
					<p class="text-base-content/60 text-center text-sm">
						The trainer keeps its current firmware.
					</p>
				{:else if busy}
					<p class="text-base-content/60 text-center text-sm">
						Keep the trainer powered until it restarts.
					</p>
				{/if}
			</div>

			<div class="flex justify-end gap-2 p-6 pt-4 border-t border-base-300">
				{#if phase === 'timeout'}
					<button class="btn btn-sm btn-ghost" onclick={() => modals.closeAll()}>
						<Cancel class="h-4 w-4" />
						Close
					</button>
					<button class="btn btn-sm btn-primary" onclick={() => verifyRestart()}>
						<Refresh class="h-4 w-4" />
						Check again
					</button>
				{:else if phase === 'done'}
					<button
						class="btn btn-sm btn-primary"
						onclick={() => {
							modals.closeAll();
							hardReload();
						}}
					>
						<Refresh class="h-4 w-4" />
						Refresh Now
					</button>
				{:else if currentStatus === 'error'}
					<button class="btn btn-sm btn-error" onclick={() => modals.closeAll()}>
						<Cancel class="h-4 w-4" />
						Close
					</button>
				{:else}
					<button class="btn btn-sm btn-ghost" disabled>
						<Loader class="h-4 w-4 animate-spin" />
						{phase === 'restarting' ? 'Restarting' : 'Updating'}
					</button>
				{/if}
			</div>
		</div>
	</div>
{/if}
