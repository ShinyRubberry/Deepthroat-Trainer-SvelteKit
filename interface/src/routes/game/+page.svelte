<script lang="ts">
	import type { PageData } from '../$types';
	import Game from './Game.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div class="trainer-page">
	<Game />
</div>
