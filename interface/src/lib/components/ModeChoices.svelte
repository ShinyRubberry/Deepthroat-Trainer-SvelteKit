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

<div class="grid grid-cols-1 gap-3 sm:grid-cols-3">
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
		<span class="text-sm opacity-80">Stay in the band. Each {holdSeconds.toFixed(1)} s counts as one hold.</span>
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
		<span class="text-sm opacity-80">Hold for {holdSeconds.toFixed(1)} s, then release. {repsTarget > 0 ? repsTarget + ' reps per set.' : 'No set limit.'}</span>
	</button>

	<button
		type="button"
		class="choice-tile"
		class:choice-tile-active={mode === 2}
		aria-pressed={mode === 2}
		onclick={() => onselect(2)}
	>
		<span class="flex w-full items-center justify-between gap-2">
			<span class="text-lg font-bold">AI director</span>
			<span
				class="flex h-6 w-6 shrink-0 items-center justify-center rounded-full border {mode === 2
					? 'border-primary bg-primary text-primary-content'
					: 'border-base-300'}"
				aria-hidden="true"
			>
				{#if mode === 2}<Check class="h-4 w-4" />{/if}
			</span>
		</span>
		<span class="text-sm opacity-80"
			>Sets the level, hold time, deadline and consequences. Adapts as you go.</span
		>
	</button>
</div>
