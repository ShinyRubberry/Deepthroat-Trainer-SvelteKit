<script lang="ts">
	import type { PageData } from '../$types';
	import Setup from './Setup.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div
	class="mx-2 my-2 flex flex-col space-y-4
     sm:mx-8 sm:my-8"
>
	<Setup />
</div>
