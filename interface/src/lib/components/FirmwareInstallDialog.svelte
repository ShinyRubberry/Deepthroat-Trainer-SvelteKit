<script lang="ts">
	import { onDestroy } from 'svelte';
	import { modals } from 'svelte-modals';
	import { fly } from 'svelte/transition';
	import { page } from '$app/state';
	import { trainer } from '$lib/trainer/client.svelte';
	import { boardLabel, notesToBlocks, updateBlockReason, updatePowerWarning } from '$lib/firmwareUpdate';
	import type { Release } from '$lib/firmwareUpdate';
	import type { StartResult } from './startGithubUpdate';
	import { modalFlyParams, modalFocus } from './modalA11y';
	import Cancel from '~icons/tabler/x';
	import CloudDown from '~icons/tabler/cloud-download';
	import AlertTriangle from '~icons/tabler/alert-triangle';
	import AlertCircle from '~icons/tabler/alert-circle';
	import Loader from '~icons/tabler/loader-2';

	interface Props {
		isOpen?: boolean;
		close?: () => void;
		release: Release;
		onConfirm: () => Promise<StartResult>;
		onStarted: () => void;
	}

	let { isOpen, close = () => modals.close(), release, onConfirm, onStarted }: Props = $props();

	const target = page.data.features.firmware_built_target;
	const blocks = $derived(notesToBlocks(release.body));
	let pending = $state(false);
	let errorMessage = $state('');
	let closedByUs = false;

	let blocked = $derived(updateBlockReason(trainer.state));
	let powerWarning = $derived(updatePowerWarning(target));

	async function install() {
		if (pending || blocked) return;
		pending = true;
		errorMessage = '';
		const result = await onConfirm();
		if (closedByUs) return;
		if (result.ok) {
			// Close this sheet by its own handle, then open the progress view.
			close();
			closedByUs = true;
			onStarted();
		} else {
			pending = false;
			errorMessage = result.error;
		}
	}

	onDestroy(() => {
		closedByUs = true;
	});
</script>

{#if isOpen}
	<div
		role="dialog"
		aria-modal="true"
		aria-labelledby="firmware-install-title"
		class="pointer-events-none fixed inset-0 z-50 flex items-center justify-center p-4"
		transition:fly={modalFlyParams()}
		use:modalFocus
	>
		<div
			class="dialog-panel rounded-box bg-base-100 pointer-events-auto flex max-h-[90dvh] w-full max-w-md flex-col overflow-hidden"
		>
			<div class="dialog-head shrink-0">
				<h2 id="firmware-install-title" class="dialog-title">Install {release.tag_name}?</h2>
				<p class="update-board mt-1">
					{boardLabel(target)} · currently v{page.data.features.firmware_version}
				</p>
			</div>

			<div class="dialog-body min-h-0 flex-1 space-y-4 overflow-y-auto">
				<p class="text-base-content/85 text-sm leading-relaxed">
					The trainer downloads this update from GitHub, installs it and restarts. Usually takes
					2–4 minutes. Keep it powered and on Wi-Fi until it comes back.
				</p>

				<div class="update-notes">
					<div class="flex items-center justify-between gap-2">
						<p class="update-label">What changes</p>
						{#if release.html_url}
							<a
								href={release.html_url}
								target="_blank"
								rel="noopener noreferrer"
								class="update-external-link">GitHub ↗</a
							>
						{/if}
					</div>
					{#if blocks.length > 0}
						<!-- svelte-ignore a11y_no_noninteractive_tabindex (scrollable region must be keyboard-focusable) -->
						<div
							class="update-notes-body space-y-2"
							role="region"
							tabindex="0"
							aria-label="Release notes"
						>
							{#each blocks as block, i (i)}
								{#if block.type === 'heading'}
									<h3 class="text-base-content pt-1 text-xs font-bold uppercase tracking-wide">{block.text}</h3>
								{:else if block.type === 'list'}
									<ul class="list-disc space-y-1 pl-4">
										{#each block.items as item, j (j)}
											<li>{item}</li>
										{/each}
									</ul>
								{:else}
									<p>{block.text}</p>
								{/if}
							{/each}
						</div>
					{:else}
						<p class="text-base-content/70 text-xs">
							No release notes were written. Open the GitHub release page above to review changes
							before installing.
						</p>
					{/if}
				</div>

				{#if powerWarning}
					<div class="update-note update-note-warn">
						<AlertTriangle />
						<span>{powerWarning}</span>
					</div>
				{/if}

				{#if blocked}
					<div class="alert alert-warning" role="status">
						<AlertTriangle class="h-5 w-5 shrink-0" />
						<div class="flex flex-col items-start gap-2">
							<span>{blocked}</span>
							{#if trainer.state.session_active}
								<a href="/trainer" class="btn btn-sm" onclick={() => close()}>Open Play</a>
							{/if}
						</div>
					</div>
				{/if}

				{#if errorMessage}
					<div class="alert alert-error" role="alert">
						<AlertCircle class="h-5 w-5 shrink-0" />
						<span>{errorMessage}</span>
					</div>
				{/if}
			</div>

			<div class="dialog-foot shrink-0">
				<button
					class="btn btn-ghost inline-flex items-center gap-2"
					disabled={pending}
					onclick={() => close()}
				>
					<Cancel class="h-5 w-5" />
					<span>Cancel</span>
				</button>
				<button
					class="btn btn-primary inline-flex items-center gap-2"
					disabled={pending || !!blocked}
					onclick={install}
					data-autofocus
				>
					{#if pending}
						<Loader class="h-5 w-5 animate-spin" />
						<span>Starting…</span>
					{:else}
						<CloudDown class="h-5 w-5" />
						<span>Install {release.tag_name}</span>
					{/if}
				</button>
			</div>
		</div>
	</div>
{/if}
