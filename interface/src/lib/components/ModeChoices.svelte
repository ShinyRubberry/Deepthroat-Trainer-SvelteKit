<script lang="ts">
	import Check from '~icons/tabler/check';

	interface Props {
		mode: number;
		holdSeconds: number;
		repsTarget: number;
		onselect: (mode: number) => void;
	}

	let { mode, holdSeconds, repsTarget, onselect }: Props = $props();
</script>

<div class="grid grid-cols-1 gap-3 sm:grid-cols-2">
	<button
		type="button"
		class="choice-tile"
		class:choice-tile-active={mode === 0}
		aria-pressed={mode === 0}
		onclick={() => onselect(0)}
	>
		<span class="flex w-full items-center justify-between gap-2">
			<span class="text-lg font-bold">Hold</span>
			<span
				class="flex h-6 w-6 shrink-0 items-center justify-center rounded-full border {mode === 0
					? 'border-primary bg-primary text-primary-content'
					: 'border-base-300'}"
				aria-hidden="true"
			>
				{#if mode === 0}<Check class="h-4 w-4" />{/if}
			</span>
		</span>
		<span class="text-sm font-medium">Counts time in the band</span>
		<ul class="mt-1 list-disc space-y-1 pl-4 text-sm opacity-70">
			<li>+1 hold every {holdSeconds.toFixed(1)} s inside the band</li>
			<li>Stay there and keep counting — no need to come out</li>
		</ul>
	</button>

	<button
		type="button"
		class="choice-tile"
		class:choice-tile-active={mode === 1}
		aria-pressed={mode === 1}
		onclick={() => onselect(1)}
	>
		<span class="flex w-full items-center justify-between gap-2">
			<span class="text-lg font-bold">Reps</span>
			<span
				class="flex h-6 w-6 shrink-0 items-center justify-center rounded-full border {mode === 1
					? 'border-primary bg-primary text-primary-content'
					: 'border-base-300'}"
				aria-hidden="true"
			>
				{#if mode === 1}<Check class="h-4 w-4" />{/if}
			</span>
		</span>
		<span class="text-sm font-medium">Counts in-and-out repetitions</span>
		<ul class="mt-1 list-disc space-y-1 pl-4 text-sm opacity-70">
			<li>Hold {holdSeconds.toFixed(1)} s, come out = 1 rep</li>
			<li>
				Finished set: {repsTarget > 0 ? repsTarget + ' per set' : 'counts up'} — advances or ends the
				game
			</li>
		</ul>
	</button>
</div>
