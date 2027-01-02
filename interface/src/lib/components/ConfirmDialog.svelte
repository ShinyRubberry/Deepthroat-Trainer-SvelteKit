<script lang="ts">
	import { modals } from 'svelte-modals';
	import { fly } from 'svelte/transition';
	import Cancel from '~icons/tabler/x';
	import Check from '~icons/tabler/check';
	import { modalFlyParams, modalFocus } from './modalA11y';

	interface Props {
		isOpen?: boolean;
		title: string;
		message: string;
		onConfirm: any;
		labels?: any;
	}

	let {
		isOpen,
		title,
		message,
		onConfirm,
		labels = {
			cancel: { label: 'Cancel', icon: Cancel },
			confirm: { label: 'OK', icon: Check }
		}
	}: Props = $props();

	const titleId = $props.id();

	function cancelLabel(label?: string) {
		return label === 'Abort' ? 'Cancel' : label || 'Cancel';
	}
</script>

{#if isOpen}
	{@const ConfirmIcon = labels?.confirm?.icon}
	<div
		role="dialog"
		aria-modal="true"
		aria-labelledby="{titleId}-title"
		aria-describedby="{titleId}-desc"
		class="pointer-events-none fixed inset-0 z-50 flex items-center justify-center p-4"
		transition:fly={modalFlyParams()}
		use:modalFocus
	>
		<div
			class="dialog-panel rounded-box bg-base-100 pointer-events-auto flex max-h-[90dvh] w-full max-w-md flex-col overflow-hidden"
		>
			<div class="dialog-head">
				<h2 id="{titleId}-title" class="dialog-title">{title}</h2>
			</div>
			<div class="dialog-body">
				<p id="{titleId}-desc" class="text-base-content/85 whitespace-pre-line text-sm leading-relaxed break-words">{message}</p>
			</div>
			<div class="dialog-foot">
				<button class="btn btn-ghost inline-flex items-center gap-2" onclick={() => modals.close()}>
					<labels.cancel.icon class="h-5 w-5" />
					<span>{cancelLabel(labels?.cancel?.label)}</span>
				</button>
				<button class="btn btn-primary inline-flex items-center gap-2" onclick={onConfirm}>
					{#if ConfirmIcon}
						<ConfirmIcon class="h-5 w-5" />
					{/if}
					<span>{labels?.confirm?.label ?? 'OK'}</span>
				</button>
			</div>
		</div>
	</div>
{/if}
