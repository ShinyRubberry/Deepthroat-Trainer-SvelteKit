<script lang="ts">
	import type { PageData } from '../$types';
	import Setup from './Setup.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div class="trainer-page">
	<Setup />
</div>
