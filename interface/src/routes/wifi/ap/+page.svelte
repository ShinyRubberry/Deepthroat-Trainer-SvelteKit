<script lang="ts">
	import type { PageData } from './$types';
	import Accesspoint from './Accesspoint.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="page-stack"
>
	<Accesspoint />
</div>
