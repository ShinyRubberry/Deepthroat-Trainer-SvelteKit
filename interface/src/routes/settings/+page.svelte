<script lang="ts">
	import { onMount } from 'svelte';
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';
	import { ShockMonitor } from '$lib/shock.svelte';
	import Device from '~icons/tabler/device-desktop-analytics';
	import Bolt from '~icons/tabler/bolt';
	import WiFi from '~icons/tabler/wifi';
	import Remote from '~icons/tabler/network';
	import PlugConnected from '~icons/tabler/plug-connected';
	import System from '~icons/tabler/settings';
	import Users from '~icons/tabler/users';
	import Chevron from '~icons/tabler/chevron-right';
	import { updates } from '$lib/updateStore.svelte';
	import { boardLabel } from '$lib/firmwareUpdate';
	import CloudDown from '~icons/tabler/cloud-download';

	type settingsLink = {
		title: string;
		description: string;
		href: string;
		icon: typeof Device;
		status?: string;
		statusOn?: boolean;
	};

	type settingsGroup = {
		heading: string;
		links: settingsLink[];
	};

	function systemDescription(features: any): string {
		const parts = ['Status'];
		if (features.analytics) parts.push('metrics');
		if (features.coredump) parts.push('core dump');
		if ((features.upload_firmware || features.download_firmware) && (!features.security || $user.admin)) {
			parts.push('firmware update');
		}
		return parts.length > 1 ? parts.slice(0, -1).join(', ') + ' and ' + parts[parts.length - 1] : parts[0];
	}

	const shockMonitor = new ShockMonitor();
	onMount(() => {
		shockMonitor.load();
		updates.start();
	});

	let available = $derived(!page.data.features.security || $user.admin ? updates.available : undefined);

	let groups = $derived.by((): settingsGroup[] => {
		const features = page.data.features;
		const shockArmed = shockMonitor.state.enabled;
		const device: settingsLink[] = [
			{
				title: 'Device',
				description: 'Calibration, display, panel animations and colours, sensor',
				href: '/setup',
				icon: Device
			},
			{
				title: 'Shock output',
				description: 'Collars, pairing and 433 MHz safety limits',
				href: '/shock',
				icon: Bolt,
				status: shockArmed ? 'Armed' : 'Off',
				statusOn: shockArmed
			}
		];
		const network: settingsLink[] = [
			{
				title: 'WiFi',
				description: 'Station connection and access point',
				href: '/wifi/sta',
				icon: WiFi
			}
		];
		if (features.mqtt || features.ntp) {
			network.push({
				title: 'Connections',
				description: features.mqtt && features.ntp ? 'MQTT and NTP' : features.mqtt ? 'MQTT' : 'NTP',
				href: features.mqtt ? '/connections/mqtt' : '/connections/ntp',
				icon: Remote
			});
		}
		if (features.ethernet) {
			network.push({
				title: 'Ethernet',
				description: 'Wired network connection',
				href: '/ethernet',
				icon: PlugConnected
			});
		}
		const system: settingsLink[] = [
			{
				title: 'System',
				description: systemDescription(features),
				href: '/system/status',
				icon: System
			}
		];
		if (features.security && $user.admin) {
			system.push({
				title: 'Users',
				description: 'Accounts and admin access',
				href: '/user',
				icon: Users
			});
		}
		const all: settingsGroup[] = [
			{ heading: 'Device', links: device },
			{ heading: 'Network', links: network },
			{ heading: 'System', links: system }
		];
		return all.filter((group) => group.links.length > 0);
	});
</script>

<div class="trainer-page">
	{#if available}
		<a href="/system/update" class="settings-update-banner">
			<span class="settings-update-icon" aria-hidden="true">
				<CloudDown class="h-7 w-7" />
			</span>
			<span class="min-w-0 flex-1">
				<span class="settings-update-title">Firmware update {available.tag_name}</span>
				<span class="settings-update-text">
					Installed v{page.data.features.firmware_version} on
					{boardLabel(page.data.features.firmware_built_target)}. Review and install.
				</span>
			</span>
			<Chevron class="settings-update-chevron h-6 w-6 shrink-0" aria-hidden="true" />
		</a>
	{/if}
	<div class="grid w-full max-w-4xl gap-5 self-center md:grid-cols-2">
		{#each groups as group (group.heading)}
			<section class="flex min-w-0 flex-col gap-2 first:md:col-span-2">
				<h2 class="settings-group-title px-1">{group.heading}</h2>
				<div class="flex flex-col gap-3">
					{#each group.links as link (link.href)}
						<a href={link.href} class="settings-link">
							<span
								class="bg-primary/10 text-primary flex h-12 w-12 shrink-0 items-center justify-center rounded-2xl"
							>
								<link.icon class="h-7 w-7" />
							</span>
							<span class="min-w-0 flex-1">
								<span class="settings-link-title-row">
									<span class="text-xl font-bold">{link.title}</span>
									{#if link.status}
										<span
											class="settings-link-status"
											class:settings-link-status-on={link.statusOn}
										>
											<span class="settings-link-status-dot" aria-hidden="true"></span>{link.status}
										</span>
									{/if}
								</span>
								<span class="block text-sm opacity-70">{link.description}</span>
							</span>
							<Chevron class="h-6 w-6 shrink-0 opacity-50" />
						</a>
					{/each}
				</div>
			</section>
		{/each}
	</div>
</div>
