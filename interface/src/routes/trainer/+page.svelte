<script lang="ts">
	import type { PageData } from '../$types';
	import Trainer from './Trainer.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div class="trainer-page">
	<Trainer />
</div>
