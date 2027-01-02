<script lang="ts">
	import type { PageData } from './$types';
	import UploadFirmware from './UploadFirmware.svelte';
	import GithubFirmwareManager from './GithubFirmwareManager.svelte';
	import { user } from '$lib/stores/user';
	import { page } from '$app/state';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	{#if page.data.features.download_firmware && (!page.data.features.security || $user.admin)}
		<GithubFirmwareManager />
	{/if}

	{#if page.data.features.upload_firmware && (!page.data.features.security || $user.admin)}
		<UploadFirmware />
	{/if}
</div>
