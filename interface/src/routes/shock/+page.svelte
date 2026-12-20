<script lang="ts">
	import type { PageData } from '../$types';
	import Shock from './Shock.svelte';

	interface Props {
		data: PageData;
	}

	let { data }: Props = $props();
</script>

<div class="trainer-page">
	<Shock />
</div>
