<script lang="ts">
	import UploadFirmware from './UploadFirmware.svelte';
	import GithubFirmwareManager from './GithubFirmwareManager.svelte';
	import { user } from '$lib/stores/user';
	import { page } from '$app/state';
	import Lock from '~icons/tabler/lock';
</script>

<div class="page-stack">
	{#if page.data.features.security && !$user.admin}
		<div class="settings-card mx-auto flex max-w-2xl items-center gap-3 rounded-box border p-4" role="status">
			<Lock class="h-6 w-6 shrink-0" />
			<p class="text-sm">Firmware updates require an admin account. Sign in as admin to install updates.</p>
		</div>
	{:else}
		{#if page.data.features.download_firmware}
			<GithubFirmwareManager />
		{/if}
		{#if page.data.features.upload_firmware}
			<UploadFirmware />
		{/if}
	{/if}
</div>
