<script lang="ts">
	import Firmware from '~icons/tabler/refresh-alert';
	import { startGithubUpdate } from '$lib/components/startGithubUpdate';
	import { updates } from '$lib/updateStore.svelte';
	import { trainer } from '$lib/trainer/client.svelte';
	import { onMount } from 'svelte';

	let release = $derived(updates.available);

	function install() {
		if (release) startGithubUpdate(release, trainer.state);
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

{#if release}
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
