<script>
	import { flip } from 'svelte/animate';
	import { fly } from 'svelte/transition';
	import { notifications } from '$lib/components/toasts/notifications';
	import error from '~icons/tabler/circle-x';
	import success from '~icons/tabler/circle-check';
	import warning from '~icons/tabler/alert-triangle';
	import info from '~icons/tabler/info-circle';

	let {
		theme = {
			error: 'alert-error',
			success: 'alert-success',
			warning: 'alert-warning',
			info: 'alert-info'
		},
		icon = {
			error: error,
			success: success,
			warning: warning,
			info: info
		}
	} = $props();
</script>

<div class="toast toast-end z-[100] mr-4">
	{#each $notifications as notification (notification.id)}
		{@const SvelteComponent = icon[notification.type]}
		<div
			animate:flip={{ duration: 200 }}
			class="alert animate-none {theme[notification.type]}"
			role={notification.type === 'error' ? 'alert' : 'status'}
			in:fly={{ y: 24, duration: 200 }}
			out:fly={{ y: 12, duration: 150 }}
		>
			<SvelteComponent class="h-5 w-5 shrink-0" />
			<span class="break-words">{notification.message}</span>
		</div>
	{/each}
</div>
