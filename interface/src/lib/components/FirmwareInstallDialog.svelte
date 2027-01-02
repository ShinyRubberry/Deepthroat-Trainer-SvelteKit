<script lang="ts">
	import { modals } from 'svelte-modals';
	import { focusTrap } from 'svelte-focus-trap';
	import { fly } from 'svelte/transition';
	import { page } from '$app/state';
	import { boardLabel } from '$lib/firmwareUpdate';
	import type { Release } from '$lib/firmwareUpdate';
	import Cancel from '~icons/tabler/x';
	import CloudDown from '~icons/tabler/cloud-download';
	import AlertTriangle from '~icons/tabler/alert-triangle';

	interface Props {
		isOpen?: boolean;
		release: Release;
		warning?: string | null;
		onConfirm: () => void | Promise<void>;
	}

	let { isOpen, release, warning = null, onConfirm }: Props = $props();

	function install() {
		modals.close();
		onConfirm();
	}
</script>

{#if isOpen}
	<div
		role="dialog"
		aria-modal="true"
		aria-labelledby="firmware-install-title"
		class="pointer-events-none fixed inset-0 z-50 flex items-center justify-center p-4"
		transition:fly={{ y: 50 }}
		use:focusTrap
	>
		<div
			class="rounded-box bg-base-100 shadow-secondary/30 pointer-events-auto flex max-h-[90dvh] w-full max-w-md flex-col overflow-hidden p-5"
		>
			<h2 id="firmware-install-title" class="text-base-content text-2xl font-bold break-words">
				Install {release.tag_name}?
			</h2>
			<p class="update-board mt-1">
				{boardLabel(page.data.features.firmware_built_target)} · was
				v{page.data.features.firmware_version}
			</p>
			<div class="divider my-2"></div>
			<p class="text-base-content/80 text-sm">
				The trainer downloads the update from GitHub, installs it and restarts. Keep it powered
				until the update finishes.
			</p>
			{#if release.body}
				<div class="update-notes mt-3">
					<p class="update-label">What changes</p>
					<p class="update-notes-body">{release.body}</p>
				</div>
			{/if}
			{#if warning}
				<div class="update-note update-note-warn mt-3">
					<AlertTriangle />
					<span>{warning}</span>
				</div>
			{/if}
			<div class="divider my-2"></div>
			<div class="flex flex-wrap justify-end gap-2">
				<button class="btn btn-ghost" onclick={() => modals.close()}>
					<Cancel class="h-5 w-5" />
					<span>Cancel</span>
				</button>
				<button class="btn btn-primary" onclick={install}>
					<CloudDown class="h-5 w-5" />
					<span>Install</span>
				</button>
			</div>
		</div>
	</div>
{/if}
