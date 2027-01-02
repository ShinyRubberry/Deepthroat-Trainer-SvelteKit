<script lang="ts">
	import { onMount } from 'svelte';
	import { page } from '$app/state';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import Github from '~icons/tabler/brand-github';
	import CloudDown from '~icons/tabler/cloud-download';
	import Check from '~icons/tabler/check';
	import AlertCircle from '~icons/tabler/alert-circle';
	import AlertTriangle from '~icons/tabler/alert-triangle';
	import Loader from '~icons/tabler/loader-2';
	import { boardLabel, updateBlockReason, updatePowerWarning } from '$lib/firmwareUpdate';
	import { updates } from '$lib/updateStore.svelte';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { trainer } from '$lib/trainer/client.svelte';

	let newer = $derived(updates.newer);
	let blocked = $derived(updateBlockReason(trainer.state));
	let powerWarning = $derived(updatePowerWarning(trainer.state));

	function formatDate(iso?: string) {
		return iso
			? new Intl.DateTimeFormat('en-GB', { dateStyle: 'medium' }).format(new Date(iso))
			: '';
	}

	onMount(() => {
		updates.start();
		trainer.loadState();
		const unsubscribe = trainer.subscribe();
		return () => {
			unsubscribe();
		};
	});
</script>

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Github class="flex-shrink-0 mr-2 h-6 w-6 self-end rounded-full" />
	{/snippet}
	{#snippet title()}
		<span>Firmware Update</span>
	{/snippet}

	<div class="update-current">
		<div>
			<p class="update-label">Installed</p>
			<p class="update-current-value">
				<span class="update-version">v{page.data.features.firmware_version}</span>
				<span class="update-board">{boardLabel(page.data.features.firmware_built_target)}</span>
			</p>
		</div>
		<span
			class="update-state {updates.status === 'loading' || updates.status === 'idle'
				? 'update-state-checking'
				: updates.status === 'error'
					? 'update-state-error'
					: newer.length > 0
						? 'update-state-available'
						: 'update-state-ok'}"
		>
			{#if updates.status === 'loading' || updates.status === 'idle'}
				<Loader class="animate-spin" />
				Checking GitHub
			{:else if updates.status === 'error'}
				<AlertCircle />
				Check failed
			{:else if newer.length > 0}
				<CloudDown />
				Update available
			{:else}
				<Check />
				Up to date
			{/if}
		</span>
	</div>

	{#if updates.status === 'ready' && newer.length > 0}
		<div class="update-banner">
			<div class="update-banner-icon" aria-hidden="true">
				<CloudDown class="h-6 w-6" />
			</div>
			<div class="update-banner-copy">
				<p class="update-banner-title">Update {newer[0].tag_name} is ready to install</p>
				<p class="update-banner-text">
					{newer[0].name || newer[0].tag_name} · installed v{page.data.features.firmware_version}
				</p>
			</div>
			<button
				class="btn btn-primary update-banner-btn"
				disabled={!!blocked}
				onclick={() => startGithubUpdate(newer[0], trainer.state)}
				aria-label="Install {newer[0].tag_name}"
			>
				<CloudDown class="h-5 w-5" />
				<span>Install update</span>
			</button>
		</div>
	{/if}

	{#if blocked}
		<div class="update-note update-note-warn">
			<AlertTriangle />
			<span>{blocked}</span>
		</div>
	{/if}

	{#if updates.status === 'loading' || updates.status === 'idle'}
		<p class="update-empty">Checking GitHub for releases…</p>
	{:else if updates.status === 'error'}
		<div class="alert alert-error">
			<AlertCircle class="h-6 w-6 shrink-0" />
			<div class="flex flex-col items-start gap-3">
				<span
					>Could not reach GitHub. Connect the trainer to a network with internet access, then
					try again.</span
				>
				<button class="btn" onclick={() => updates.refresh()}>Try again</button>
			</div>
		</div>
	{:else if newer.length === 0}
		<p class="update-empty">You are running the latest stable release.</p>
	{:else}
		{#if powerWarning}
			<div class="update-note">
				<AlertTriangle />
				<span>{powerWarning}</span>
			</div>
		{/if}
		<ul class="update-releases">
			{#each newer as release (release.tag_name)}
				<li class="update-release">
					<div class="min-w-0">
						<a
							href={release.html_url}
							class="update-release-title"
							target="_blank"
							rel="noopener noreferrer">{release.name || release.tag_name}</a
						>
						<p class="update-release-meta">
							<span class="update-version">{release.tag_name}</span>
							{#if release.published_at}
								<span aria-hidden="true">·</span>
								<span>{formatDate(release.published_at)}</span>
							{/if}
						</p>
					</div>
					<button
						class="btn"
						disabled={!!blocked}
						onclick={() => startGithubUpdate(release, trainer.state)}
						aria-label="Install {release.tag_name}"
					>
						<CloudDown class="h-5 w-5" />
						<span>Install</span>
					</button>
				</li>
			{/each}
		</ul>
	{/if}
</SettingsCard>
