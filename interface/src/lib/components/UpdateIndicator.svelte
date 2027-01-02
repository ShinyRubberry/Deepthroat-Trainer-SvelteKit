<script lang="ts">
	import Firmware from '~icons/tabler/refresh-alert';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { trainer } from '$lib/trainer/client.svelte';
	import { availableRelease, ensureUpdateCheck } from '$lib/stores/update';
	import { onMount } from 'svelte';

	let release = $derived($availableRelease);

	function install() {
		if (release) startGithubUpdate(release, trainer.state);
	}

	onMount(() => {
		trainer.loadState();
		const unsubscribe = trainer.subscribe();
		ensureUpdateCheck();
		return () => unsubscribe();
	});
</script>

{#if release}
	<button
		class="update-pill"
		onclick={install}
		aria-label="Install firmware update {release.tag_name}"
		title="Firmware update {release.tag_name} is available"
	>
		<Firmware class="h-5 w-5" />
		<span>Update</span>
		<span class="update-pill-tag">{release.tag_name}</span>
	</button>
{/if}
