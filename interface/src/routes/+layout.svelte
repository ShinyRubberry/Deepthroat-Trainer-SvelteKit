<script lang="ts">
	import type { LayoutData } from './$types';
	import { onDestroy, onMount } from 'svelte';
	import { user } from '$lib/stores/user';
	import { telemetry } from '$lib/stores/telemetry';
	import { analytics } from '$lib/stores/analytics';
	import { batteryHistory } from '$lib/stores/battery';
	import { socket } from '$lib/stores/socket';
	import type { userProfile } from '$lib/stores/user';
	import { page } from '$app/state';
	import { Modals, modals } from 'svelte-modals';
	import Toast from '$lib/components/toasts/Toast.svelte';
	import { notifications } from '$lib/components/toasts/notifications';
	import { fade } from 'svelte/transition';
	import { updates } from '$lib/updateStore.svelte';
	import '../app.css';
	import Menu from './menu.svelte';
	import Statusbar from './statusbar.svelte';
	import Login from './login.svelte';
	import type { Analytics } from '$lib/types/models';
	import type { RSSI } from '$lib/types/models';
	import type { Battery } from '$lib/types/models';
	import type { OTAStatus } from '$lib/types/models';
	import type { Ethernet } from '$lib/types/models';

	interface Props {
		data: LayoutData;
		children?: import('svelte').Snippet;
	}

	let { data, children }: Props = $props();

	onMount(async () => {
		if ($user.bearer_token !== '') {
			await validateUser($user);
		}
		if (!(page.data.features.security && $user.bearer_token === '')) {
			initSocket();
		}
	});

	const initSocket = () => {
		const ws_token = page.data.features.security ? '?access_token=' + $user.bearer_token : '';
		const ws_protocol = window.location.protocol === 'https:' ? 'wss' : 'ws';
		socket.init(
			`${ws_protocol}://${window.location.host}/ws/events${ws_token}`,
			page.data.features.event_use_json
		);
		addEventListeners();
	};

	onDestroy(() => {
		removeEventListeners();
	});

	const addEventListeners = () => {
		socket.on('open', handleOpen);
		socket.on('close', handleClose);
		socket.on('error', handleError);
		socket.on('rssi', handleNetworkStatus);
		socket.on('notification', handleNotification);
		if (page.data.features.analytics) socket.on('analytics', handleAnalytics);
		if (page.data.features.battery) socket.on('battery', handleBattery);
		if (page.data.features.download_firmware || page.data.features.upload_firmware) socket.on('otastatus', handleOTA);
		if (page.data.features.ethernet) socket.on('ethernet', handleEthernet);
	};

	const removeEventListeners = () => {
		socket.off('analytics', handleAnalytics);
		socket.off('open', handleOpen);
		socket.off('close', handleClose);
		socket.off('rssi', handleNetworkStatus);
		socket.off('notification', handleNotification);
		socket.off('battery', handleBattery);
		socket.off('otastatus', handleOTA);
		socket.off('ethernet', handleEthernet);
	};

	async function validateUser(userdata: userProfile) {
		try {
			const response = await fetch('/rest/verifyAuthorization', {
				method: 'GET',
				headers: {
					Authorization: 'Bearer ' + userdata.bearer_token,
					'Content-Type': 'application/json'
				}
			});
			if (response.status !== 200) {
				user.invalidate();
			}
		} catch (error) {
			console.error('Error:', error);
		}
	}

	let connectionLost = false;
	const handleOpen = () => {
		if (!connectionLost) return;
		connectionLost = false;
		if (!updates.restarting) notifications.success('Connection to device established', 5000);
	};

	const handleClose = () => {
		connectionLost = true;
		// A reboot after an update is expected — don't alarm the owner with red toasts.
		if (updates.restarting) return;
		notifications.error('Connection to device lost', 5000);
		telemetry.setRSSI({ rssi: 0, ssid: '' });
	};

	const handleWindowKeydown = (event: KeyboardEvent) => {
		if (event.key !== 'Escape' || modals.stack.length === 0) return;
		event.preventDefault();
		modals.close();
	};

	const handleError = (data: any) => console.error(data);

	const handleNotification = (data: any) => {
		switch (data.type) {
			case 'info':
				notifications.info(data.message, 5000);
				break;
			case 'warning':
				notifications.warning(data.message, 5000);
				break;
			case 'error':
				notifications.error(data.message, 5000);
				break;
			case 'success':
				notifications.success(data.message, 5000);
				break;
			default:
				break;
		}
	};

	const handleAnalytics = (data: Analytics) => analytics.addData(data);

	const handleNetworkStatus = (data: RSSI) => telemetry.setRSSI(data);

	const handleBattery = (data: Battery) => {
		telemetry.setBattery(data);
		batteryHistory.addData(data);
	};

	const handleOTA = (data: OTAStatus) => {
		telemetry.setOTAStatus(data);
	};

	const handleEthernet = (data: Ethernet) => {
		telemetry.setEthernet(data);
	};

</script>

<svelte:head>
	<title>{page.data.title}</title>
</svelte:head>

{#if page.data.features.security && $user.bearer_token === ''}
	<Login signIn={initSocket} />
{:else}
	<a class="skip-link" href="#main-content">Skip to content</a>
	<div class="app-shell">
		<main id="main-content" tabindex="-1" class="flex min-w-0 flex-col">
			<Statusbar />
			{@render children?.()}
		</main>
		<Menu />
	</div>
{/if}

<svelte:window onkeydown={handleWindowKeydown} />

<Modals>
	{#snippet backdrop({ close })}
		<div
			class="fixed inset-0 z-40 max-h-full max-w-full bg-black/40 backdrop-blur-sm"
			transition:fade|global={{ duration: 150 }}
			onclick={() => close()}
			aria-hidden="true"
		></div>
	{/snippet}
</Modals>

<Toast />
