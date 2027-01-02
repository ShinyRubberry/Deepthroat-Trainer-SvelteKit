<script lang="ts">
	import type { PageData } from './$types';
	import SystemStatus from './SystemStatus.svelte';
	import { user } from '$lib/stores/user';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<SystemStatus />
</div>
