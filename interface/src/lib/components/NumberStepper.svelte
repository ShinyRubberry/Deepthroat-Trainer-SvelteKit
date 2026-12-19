<script lang="ts">
	import type { Snippet } from 'svelte';

	interface Props {
		id: string;
		label: string;
		value: number;
		min: number;
		max: number;
		step: number;
		unit?: string;
		disabled?: boolean;
		onchange: (value: number) => void;
		children?: Snippet;
	}

	let {
		id,
		label,
		value,
		min,
		max,
		step,
		unit = '',
		disabled = false,
		onchange,
		children
	}: Props = $props();

	let decimals = $derived(step < 1 ? (String(step).split('.')[1]?.length ?? 1) : 0);
	let text = $derived(Number(value).toFixed(decimals));

	function clamp(next: number): number {
		const rounded = Math.round(next / step) * step;
		return Math.max(min, Math.min(max, rounded));
	}

	let currentValue = $derived(Number(value));

	function apply(next: number) {
		if (disabled || !Number.isFinite(next)) return;
		const clamped = clamp(next);
		if (clamped !== currentValue) onchange(Number(clamped.toFixed(decimals)));
	}
</script>

<div class="fieldset">
	<label class="label" for={id}>{label}</label>
	<div class="number-stepper">
		<button
			type="button"
			class="btn btn-circle stepper-btn"
			aria-label="Decrease {label}"
			disabled={disabled || currentValue <= min}
			onclick={() => apply(currentValue - step)}
		>
			−
		</button>
		<input
			{id}
			type="number"
			inputmode="decimal"
			{min}
			{max}
			{step}
			{disabled}
			value={text}
			onchange={(event) => {
				const next = Number(event.currentTarget.value);
				if (!Number.isFinite(next)) {
					event.currentTarget.value = text;
					return;
				}
				const clamped = clamp(next);
				event.currentTarget.value = clamped.toFixed(decimals);
				if (clamped !== currentValue) onchange(Number(clamped.toFixed(decimals)));
			}}
		/>
		{#if unit}<span class="stepper-unit">{unit}</span>{/if}
		<button
			type="button"
			class="btn btn-circle stepper-btn"
			aria-label="Increase {label}"
			disabled={disabled || currentValue >= max}
			onclick={() => apply(currentValue + step)}
		>
			+
		</button>
	</div>
	{@render children?.()}
</div>
