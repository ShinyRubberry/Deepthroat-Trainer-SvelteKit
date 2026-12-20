<script lang="ts">
	import { slide } from 'svelte/transition';
	import { cubicOut } from 'svelte/easing';
	import Down from '~icons/tabler/chevron-down';
	import Alert from '~icons/tabler/alert-hexagon';

	interface Props {
		open?: boolean;
		collapsible?: boolean;
		icon?: import('svelte').Snippet;
		title?: import('svelte').Snippet;
		children?: import('svelte').Snippet;
		maxwidth?: string;
		isDirty?: boolean;
	}

	let {
		open = $bindable(true),
		collapsible = true,
		icon,
		title,
		children,
		maxwidth = 'max-w-4xl',
		isDirty = false
	}: Props = $props();
</script>

{#if collapsible}
	<div
		class="settings-card bg-base-200 rounded-box relative grid w-full {maxwidth} self-center overflow-hidden shadow-lg"
	>
		{#if isDirty}
			<div class="absolute left-0 top-0 h-full w-1.5 bg-red-300"></div>
		{/if}
		<button
			type="button"
			class="settings-card-head settings-card-head-collapsible flex min-h-16 w-full items-center justify-between gap-3 p-4 text-left text-xl font-medium"
			aria-expanded={open}
			onclick={() => {
				open = !open;
			}}
		>
			<span class="settings-card-title inline-flex items-center">
				<span class="settings-card-icon">{@render icon?.()}</span>
				{@render title?.()}
				{#if isDirty}
					<div data-tip="There are unsaved changes." class="tooltip tooltip-right tooltip-error">
						<Alert class="text-error lex-shrink-0 ml-2 h-6 w-6 self-end cursor-help" />
					</div>
				{/if}
			</span>
			<Down
				class="text-base-content h-auto w-7 shrink-0 transition-transform duration-300 ease-in-out {open
					? 'rotate-180'
					: ''}"
			/>
		</button>
		{#if open}
			<div
				class="settings-card-body flex flex-col gap-4 p-4 pt-0"
				transition:slide|local={{ duration: 300, easing: cubicOut }}
			>
				{@render children?.()}
			</div>
		{/if}
	</div>
{:else}
	<div
		class="settings-card bg-base-200 rounded-box relative grid w-full {maxwidth} self-center overflow-hidden shadow-lg"
	>
		{#if isDirty}
			<div class="absolute left-0 top-0 h-full w-1.5 bg-red-300"></div>
		{/if}
		<div class="settings-card-head min-h-16 w-full p-4 text-xl font-medium">
			<span class="settings-card-title inline-flex items-center">
				<span class="settings-card-icon">{@render icon?.()}</span>
				{@render title?.()}
				{#if isDirty}
					<div data-tip="There are unsaved changes." class="tooltip tooltip-right tooltip-error">
						<Alert class="text-error lex-shrink-0 ml-2 h-6 w-6 self-end cursor-help" />
					</div>
				{/if}
			</span>
		</div>
		<div class="flex flex-col gap-4 p-4 pt-0">
			{@render children?.()}
		</div>
	</div>
{/if}
