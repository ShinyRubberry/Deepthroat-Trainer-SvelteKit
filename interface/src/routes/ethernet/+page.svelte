<script lang="ts">
	import type { PageData } from './$types';
	import Ethernet from './Ethernet.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<Ethernet />
</div>
