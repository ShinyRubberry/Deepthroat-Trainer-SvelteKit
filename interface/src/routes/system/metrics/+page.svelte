<script lang="ts">
	import type { PageData } from './$types';
	import SystemMetrics from './SystemMetrics.svelte';
	import BatteryMetrics from './BatteryMetrics.svelte';
	import { user } from '$lib/stores/user';
	import { page } from '$app/state';
	import { goto } from '$app/navigation';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();

	if (!page.data.features.analytics && !page.data.features.battery) {
		goto('/');
	}
</script>

<div
	class="page-stack"
>
	{#if page.data.features.analytics}
		<SystemMetrics />
	{/if}
	{#if page.data.features.battery}
		<BatteryMetrics />
	{/if}
</div>
