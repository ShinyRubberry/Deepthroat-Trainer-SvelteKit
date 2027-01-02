<script lang="ts">
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';
	import Firmware from '~icons/tabler/refresh-alert';
	import { isNewerStableRelease, otaAsset, type Release } from '$lib/firmwareUpdate';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { trainer } from '$lib/trainer/client.svelte';
	import { onMount } from 'svelte';

	interface Props {
		update?: boolean;
	}

	let { update = $bindable(false) }: Props = $props();

	let release: Release | undefined = $state();

	async function getGithubAPI() {
		try {
			const response = await fetch(
				`https://api.github.com/repos/${page.data.github}/releases/latest`,
				{
					method: 'GET',
					headers: {
						accept: 'application/vnd.github+json',
						'X-GitHub-Api-Version': '2022-11-28'
					}
				}
			);
			// 404: the repository has no releases yet.
			if (response.status === 404) {
				update = false;
				release = undefined;
				return;
			}
			if (!response.ok) return;
			const results: Release = await response.json();
			if (
				isNewerStableRelease(results, page.data.features.firmware_version) &&
				otaAsset(results, page.data.features.firmware_built_target)
			) {
				update = true;
				release = results;
			} else {
				update = false;
				release = undefined;
			}
		} catch (error) {
			console.warn(error);
		}
	}

	function install() {
		if (release) startGithubUpdate(release, trainer.state);
	}

	onMount(() => {
		if (page.data.features.download_firmware && (!page.data.features.security || $user.admin)) {
			trainer.loadState();
			const unsubscribe = trainer.subscribe();
			getGithubAPI();
			const interval = setInterval(getGithubAPI, 60 * 60 * 1000);
			return () => {
				clearInterval(interval);
				unsubscribe();
			};
		}
	});
</script>

{#if update && release}
	<button
		class="btn btn-square btn-ghost h-9 w-9"
		onclick={install}
		aria-label="Install firmware update {release.tag_name}"
		title="Firmware update {release.tag_name} is available"
	>
		<span
			class="indicator-item indicator-top indicator-center badge badge-info badge-xs top-2 scale-75 lg:top-1"
			aria-hidden="true">{release.tag_name}</span
		>
		<Firmware class="h-7 w-7" />
	</button>
{/if}
