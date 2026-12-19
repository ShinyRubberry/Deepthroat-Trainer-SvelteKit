<script lang="ts">
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';
	import Device from '~icons/tabler/device-desktop-analytics';
	import WiFi from '~icons/tabler/wifi';
	import Remote from '~icons/tabler/network';
	import PlugConnected from '~icons/tabler/plug-connected';
	import System from '~icons/tabler/settings';
	import Users from '~icons/tabler/users';
	import Chevron from '~icons/tabler/chevron-right';

	type settingsLink = {
		title: string;
		description: string;
		href: string;
		icon: typeof Device;
	};

	type settingsGroup = {
		heading: string;
		links: settingsLink[];
	};

	let groups = $derived.by((): settingsGroup[] => {
		const features = page.data.features;
		const device: settingsLink[] = [
			{
				title: 'Device',
				description: 'Calibration, display, panel animations and colours, sensor and shock output',
				href: '/setup',
				icon: Device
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
				description: 'Status, metrics, core dump and firmware update',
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

<div class="mx-2 my-2 flex flex-col gap-6 sm:mx-8 sm:my-8">
	<div class="flex w-full max-w-4xl flex-col gap-5 self-center">
		{#each groups as group (group.heading)}
			<section class="flex flex-col gap-2">
				<h2 class="px-1 text-sm font-bold uppercase tracking-wider opacity-60">{group.heading}</h2>
				<div class="flex flex-col gap-3">
					{#each group.links as link (link.href)}
						<a href={link.href} class="settings-link bg-base-200 shadow-lg">
							<span
								class="bg-primary/10 text-primary flex h-12 w-12 shrink-0 items-center justify-center rounded-2xl"
							>
								<link.icon class="h-7 w-7" />
							</span>
							<span class="min-w-0 flex-1">
								<span class="block text-xl font-bold">{link.title}</span>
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
