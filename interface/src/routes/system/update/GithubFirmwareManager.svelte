<script lang="ts">
	import { onMount } from 'svelte';
	import { page } from '$app/state';
	import { telemetry } from '$lib/stores/telemetry';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import Github from '~icons/tabler/brand-github';
	import CloudDown from '~icons/tabler/cloud-download';
	import Check from '~icons/tabler/check';
	import AlertCircle from '~icons/tabler/alert-circle';
	import AlertTriangle from '~icons/tabler/alert-triangle';
	import Loader from '~icons/tabler/loader-2';
	import Refresh from '~icons/tabler/refresh';
	import External from '~icons/tabler/external-link';
	import { boardLabel, releaseTitle, updateBlockReason, updatePowerWarning } from '$lib/firmwareUpdate';
	import { updates } from '$lib/updateStore.svelte';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { trainer } from '$lib/trainer/client.svelte';

	let installable = $derived(updates.installable);
	let building = $derived(updates.building);
	let topRelease = $derived(installable[0]);
	let otherReleases = $derived(installable.slice(1));
	let blocked = $derived(updateBlockReason(trainer.state));
	let powerWarning = $derived(updatePowerWarning(page.data.features.firmware_built_target));
	let otaLive = $derived(
		$telemetry.ota_status.status === 'preparing' || $telemetry.ota_status.status === 'progress'
	);
	let batteryText = $derived(
		trainer.state.battery_known ? `Battery ${trainer.state.battery_v.toFixed(2)} V` : null
	);

	let statusPill = $derived.by(() => {
		if (updates.status === 'loading' || updates.status === 'idle') return { cls: 'update-state-checking', text: 'Checking' };
		if (updates.status === 'error') return { cls: 'update-state-error', text: 'Check failed' };
		if (installable.length > 0) return { cls: 'update-state-available', text: 'Update available' };
		if (building.length > 0) return { cls: 'update-state-checking', text: 'Release building' };
		return { cls: 'update-state-ok', text: 'Up to date' };
	});

	function formatDate(iso?: string) {
		return iso ? new Intl.DateTimeFormat('en-GB', { dateStyle: 'medium' }).format(new Date(iso)) : '';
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
		<Github />
	{/snippet}
	{#snippet title()}
		<span>Online update</span>
	{/snippet}

	<div class="update-current items-center">
		<div class="min-w-0">
			<p class="update-label">Installed</p>
			<p class="update-current-value">
				<span class="update-version">v{page.data.features.firmware_version}</span>
				<span class="update-board">{boardLabel(page.data.features.firmware_built_target)}</span>
			</p>
		</div>
		<div class="ml-auto flex items-center gap-2">
			<span class="update-state {statusPill.cls}">
				{#if updates.status === 'loading' || updates.status === 'idle'}
					<Loader class="animate-spin" />
				{:else if updates.status === 'error'}
					<AlertCircle />
				{:else if installable.length > 0}
					<CloudDown />
				{:else}
					<Check />
				{/if}
				{statusPill.text}
			</span>
			<button
				type="button"
				class="btn btn-square btn-sm update-check-btn"
				aria-label="Check GitHub for updates now"
				title="Check for updates now"
				disabled={updates.refreshing}
				onclick={() => updates.refresh()}
			>
				<Refresh class="h-4 w-4 {updates.refreshing ? 'animate-spin' : ''}" />
			</button>
		</div>
	</div>

	{#if otaLive}
		<div class="update-note update-note-info" role="status">
			<Loader class="h-4 w-4 animate-spin" />
			<span>
				Update in progress on the trainer ({ $telemetry.ota_status.progress }%). It continues on its
				own — do not start another one.
			</span>
		</div>
	{:else if updates.checkFailed}
		<div class="alert alert-error">
			<AlertCircle class="h-5 w-5 shrink-0" />
			<div class="flex flex-col items-start gap-2 text-sm">
				{#if updates.errorKind === 'rate-limit'}
					<span>
						GitHub's hourly check limit was reached for this network (HTTP 403). Try again later — or
						use “Install from a file” below.
					</span>
				{:else}
					<span>
						This browser or phone could not reach GitHub. Check this device's internet connection,
						VPN or content blocker, then try again. The trainer itself downloads the update once you
						press Install, so it also needs internet access then.
					</span>
				{/if}
			</div>
		</div>
	{/if}

	{#if topRelease}
		<div class="update-hero">
			<div class="flex flex-wrap items-center justify-between gap-3">
				<div class="min-w-0">
					<p class="update-hero-title">Update to {topRelease.tag_name}</p>
					<p class="update-hero-meta">
						{#if releaseTitle(topRelease) !== topRelease.tag_name}
							<span>{releaseTitle(topRelease)} · </span>
						{/if}
						{#if topRelease.published_at}
							<span>{formatDate(topRelease.published_at)}</span>
						{:else}
							<span>Stable release</span>
						{/if}
					</p>
				</div>
				<button
					type="button"
					class="btn btn-primary update-hero-btn"
					disabled={!!blocked || otaLive}
					onclick={() => startGithubUpdate(topRelease)}
				>
					<CloudDown class="h-5 w-5" />
					<span>Install {topRelease.tag_name}</span>
				</button>
			</div>

			<div class="update-readiness">
				{#if blocked}
					<span class="update-readiness-item text-warning">{blocked}</span>
				{:else if !otaLive}
					<span class="update-readiness-item text-success">Idle and ready</span>
					{#if batteryText}
						<span class="update-readiness-sep" aria-hidden="true">·</span>
						<span class="update-readiness-item">{batteryText}</span>
					{/if}
				{/if}
			</div>
		</div>
	{:else if updates.status === 'ready' && building.length > 0 && !otaLive}
		<div class="update-note">
			<Loader class="h-4 w-4 shrink-0" />
			<span>
				Release {building[0].tag_name} is published and its build pipeline is still uploading images.
				Press the refresh button above in a few minutes.
			</span>
		</div>
	{:else if updates.status === 'ready' && installable.length === 0 && !otaLive}
		<p class="update-empty">You are running the latest stable release for {boardLabel(page.data.features.firmware_built_target)}.</p>
	{/if}

	{#if powerWarning && !otaLive}
		<div class="update-note update-note-warn">
			<AlertTriangle />
			<span>{powerWarning}</span>
		</div>
	{/if}

	{#if blocked && topRelease}
		<div class="flex flex-wrap items-center gap-3 text-xs text-base-content/70" role="status">
			{#if trainer.state.session_active}
				<a href="/trainer" class="btn btn-sm">Open Play to stop session</a>
			{/if}
		</div>
	{/if}

	{#if otherReleases.length > 0}
		<details class="update-other">
			<summary class="update-other-summary">Other newer releases ({otherReleases.length})</summary>
			<ul class="update-releases mt-3">
				{#each otherReleases as release (release.tag_name)}
					<li class="update-release">
						<div class="min-w-0">
							<p class="update-release-title">{releaseTitle(release)}</p>
							<p class="update-release-meta">
								{#if releaseTitle(release) !== release.tag_name}
									<span class="update-version">{release.tag_name}</span>
								{/if}
								{#if release.published_at}
									<span>{formatDate(release.published_at)}</span>
								{/if}
								{#if release.html_url}
									<a
										href={release.html_url}
										target="_blank"
										rel="noopener noreferrer"
										class="update-external-link inline-flex items-center gap-1"
									>
										Notes <External class="h-3 w-3" />
									</a>
								{/if}
							</p>
						</div>
						<button
							type="button"
							class="btn"
							disabled={!!blocked || otaLive}
							onclick={() => startGithubUpdate(release)}
							aria-label="Install {release.tag_name}"
						>
							<span>Install {release.tag_name}</span>
						</button>
					</li>
				{/each}
			</ul>
		</details>
	{/if}
</SettingsCard>
