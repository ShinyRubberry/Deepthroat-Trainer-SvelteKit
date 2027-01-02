<script lang="ts">
	import type { PageData } from './$types';
	import Wifi from './Wifi.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<Wifi />
</div>
