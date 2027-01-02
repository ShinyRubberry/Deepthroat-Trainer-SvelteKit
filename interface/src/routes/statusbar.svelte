<script lang="ts">
	import { openModal } from '$lib/components/openModal';
	import { page } from '$app/state';
	import { telemetry } from '$lib/stores/telemetry';
	import { modals } from 'svelte-modals';
	import { user } from '$lib/stores/user';
	import ConfirmDialog from '$lib/components/ConfirmDialog.svelte';
	import WiFiOff from '~icons/tabler/wifi-off';
	import Power from '~icons/tabler/power';
	import Cancel from '~icons/tabler/x';
	import RssiIndicator from '$lib/components/RSSIIndicator.svelte';
	import BatteryIndicator from '$lib/components/BatteryIndicator.svelte';
	import UpdateIndicator from '$lib/components/UpdateIndicator.svelte';
	import { updates } from '$lib/updateStore.svelte';
	import PlugConnected from '~icons/tabler/plug-connected';
	import PlugConnectedX from '~icons/tabler/plug-connected-x';

	type sectionTab = { title: string; href: string };

	/* Subpages of a section are tabs under the page title. Hidden when a section has
	 * only one available tab, so the bar does not repeat the title. */
	let sectionTabs = $derived.by((): sectionTab[] => {
		const path = page.url.pathname;
		const features = page.data.features;
		let tabs: sectionTab[] = [];
		if (path.startsWith('/wifi')) {
			tabs = [
				{ title: 'Station', href: '/wifi/sta' },
				{ title: 'Access Point', href: '/wifi/ap' }
			];
		} else if (path.startsWith('/connections')) {
			if (features.mqtt) tabs.push({ title: 'MQTT', href: '/connections/mqtt' });
			if (features.ntp) tabs.push({ title: 'NTP', href: '/connections/ntp' });
		} else if (path.startsWith('/system')) {
			tabs.push({ title: 'Status', href: '/system/status' });
			if (features.analytics) tabs.push({ title: 'Metrics', href: '/system/metrics' });
			if (features.coredump) tabs.push({ title: 'Core Dump', href: '/system/coredump' });
			if (
				(features.ota || features.upload_firmware || features.download_firmware) &&
				(!features.security || $user.admin)
			) {
				tabs.push({ title: 'Update', href: '/system/update' });
			}
		}
		return tabs;
	});

	async function postSleep() {
		const response = await fetch('/rest/sleep', {
			method: 'POST',
			headers: {
				Authorization: page.data.features.security ? 'Bearer ' + $user.bearer_token : 'Basic'
			}
		});
	}

	function confirmSleep() {
		openModal(ConfirmDialog, {
			title: 'Confirm Power Down',
			message: 'Are you sure you want to switch off the device?',
			labels: {
				cancel: { label: 'Abort', icon: Cancel },
				confirm: { label: 'Switch Off', icon: Power }
			},
			onConfirm: () => {
				modals.close();
				postSleep();
			}
		});
	}
</script>

<div class="sticky top-0 z-20 border-b border-[var(--dtt-line)] bg-[var(--dtt-bg)]">
	<div class="navbar h-14 min-h-fit lg:h-16">
	<div class="flex-1 flex items-center justify-left">
		<h1 class="px-2 text-xl font-bold lg:text-2xl">{page.data.title}</h1>
	</div>
	<div class="flex-none">
		<UpdateIndicator />
	</div>
	<div class="flex-none">
		{#if page.data.features.ethernet}
			{#if $telemetry.ethernet.connected}
				<PlugConnected class="inline-block h-7 w-7" />
			{:else}
				<PlugConnectedX class="inline-block h-7 w-7" />
			{/if}
		{/if}
		{#if $telemetry.rssi.disconnected}
			<WiFiOff class="inline-block h-7 w-7" />
		{:else}
			<RssiIndicator
				showDBm={false}
				rssi_dbm={$telemetry.rssi.rssi}
				ssid={$telemetry.rssi.ssid}
				class="inline-block h-7 w-7"
			/>
		{/if}
	</div>

	{#if page.data.features.battery}
		<div class="flex-none">
			<BatteryIndicator
				charging={$telemetry.battery.charging}
				soc={$telemetry.battery.soc}
				class="inline-block h-7 w-7"
			/>
		</div>
	{/if}

	{#if page.data.features.sleep}
		<div class="flex-none">
			<button class="btn btn-square btn-ghost h-12 w-12" aria-label="Power down" onclick={confirmSleep}>
				<Power class="text-error h-8 w-8" />
			</button>
		</div>
	{/if}
	</div>
	{#if sectionTabs.length > 1}
		<nav class="section-tabs" aria-label="Section">
			{#each sectionTabs as tab (tab.href)}
				<a
					href={tab.href}
					class="section-tab"
					class:section-tab-active={page.url.pathname === tab.href}
					aria-current={page.url.pathname === tab.href ? 'page' : undefined}
				>
					{tab.title}
					{#if tab.href === '/system/update' && updates.available}
						<span class="section-tab-dot" aria-hidden="true"></span>
						<span class="sr-only">Update available</span>
					{/if}
				</a>
			{/each}
		</nav>
	{/if}
</div>
