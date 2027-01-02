<script lang="ts">
	import type { PageData } from '../$types';
	import NTP from './NTP.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<NTP />
</div>
