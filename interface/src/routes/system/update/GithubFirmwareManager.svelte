<script lang="ts">
	import { onMount } from 'svelte';
	import { page } from '$app/state';
	import { slide } from 'svelte/transition';
	import { cubicOut } from 'svelte/easing';
	import Spinner from '$lib/components/Spinner.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import Github from '~icons/tabler/brand-github';
	import CloudDown from '~icons/tabler/cloud-download';
	import ErrorIcon from '~icons/tabler/circle-x';
	import { isNewerStableRelease, type Release } from '$lib/firmwareUpdate';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { trainer } from '$lib/trainer/client.svelte';

	onMount(() => {
		trainer.loadState();
		const unsubscribe = trainer.subscribe();
		return () => {
			unsubscribe();
		};
	});

	async function getGithubAPI() {
		const githubResponse = await fetch(
			'https://api.github.com/repos/' + page.data.github + '/releases',
			{
				method: 'GET',
				headers: {
					accept: 'application/vnd.github+json',
					'X-GitHub-Api-Version': '2022-11-28'
				}
			}
		);
		if (!githubResponse.ok) {
			throw new Error(`Failed to fetch releases from GitHub (${githubResponse.status})`);
		}
		return githubResponse.json();
	}
</script>

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Github class="lex-shrink-0 mr-2 h-6 w-6 self-end rounded-full" />
	{/snippet}
	{#snippet title()}
		<span>Github Firmware Manager</span>
	{/snippet}
	{#await getGithubAPI()}
		<Spinner />
	{:then githubReleases}
		<div class="alert alert-info">
			<div>
				<span class="font-bold">Current Firmware Version:</span>
				v{page.data.features.firmware_version}
			</div>
		</div>
		{@const newer = githubReleases.filter((release: Release) =>
			isNewerStableRelease(release, page.data.features.firmware_version)
		)}
		{#if newer.length === 0}
			<div class="alert">
				<span>No newer stable release is available.</span>
			</div>
		{:else}
			<div class="relative w-full overflow-visible">
				<div class="overflow-x-auto" transition:slide|local={{ duration: 300, easing: cubicOut }}>
					<table class="table w-full table-auto">
						<thead>
							<tr class="font-bold">
								<th align="left">Release</th>
								<th align="center" class="hidden sm:block">Release Date</th>
								<th align="center">Install</th>
							</tr>
						</thead>
						<tbody>
							{#each newer as release (release.tag_name)}
								<tr class="bg-base-100 h-14">
									<td align="left" class="text-base font-semibold">
										<a
											href={release.html_url}
											class="link link-hover"
											target="_blank"
											rel="noopener noreferrer">{release.name || release.tag_name}</a
										>
									</td>
									<td align="center" class="hidden min-h-full align-middle sm:block">
										<div class="my-2">
											{new Intl.DateTimeFormat('en-GB', {
												dateStyle: 'medium'
											}).format(new Date(release.published_at))}
										</div>
									</td>
									<td align="center">
										<button
											class="btn btn-ghost btn-circle btn-sm"
											onclick={() => startGithubUpdate(release, trainer.state)}
										>
											<CloudDown class="text-secondary h-6 w-6" />
										</button>
									</td>
								</tr>
							{/each}
						</tbody>
					</table>
				</div>
			</div>
		{/if}
	{:catch}
		<div class="alert alert-error shadow-lg">
			<ErrorIcon class="h-6 w-6 shrink-0" />
			<span>Please connect to a network with internet access to perform a firmware update.</span>
		</div>
	{/await}
</SettingsCard>
