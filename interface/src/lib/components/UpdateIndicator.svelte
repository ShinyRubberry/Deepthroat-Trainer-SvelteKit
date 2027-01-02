<script lang="ts">
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';
	import Firmware from '~icons/tabler/refresh-alert';
	import { updates } from '$lib/updateStore.svelte';
	import { onMount } from 'svelte';

	let release = $derived(updates.available);
	let onUpdatePage = $derived(page.url.pathname === '/system/update');
	let allowed = $derived(!page.data.features.security || $user.admin);

	onMount(() => {
		updates.start();
	});
</script>

{#if release && !onUpdatePage && allowed}
	<a
		href="/system/update"
		class="update-pill"
		aria-label="Firmware update {release.tag_name} available — review"
		title="Firmware update {release.tag_name} is available"
	>
		<Firmware class="h-5 w-5" />
		<span>Update</span>
		<span class="update-pill-tag">{release.tag_name}</span>
	</a>
{/if}
