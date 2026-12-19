<script lang="ts">
	import logo from '$lib/assets/logo.png';
	import Github from '~icons/tabler/brand-github';
	import Discord from '~icons/tabler/brand-discord';
	import Users from '~icons/tabler/users';
	import Settings from '~icons/tabler/settings';
	import Avatar from '~icons/tabler/user-circle';
	import Logout from '~icons/tabler/logout';
	import Copyright from '~icons/tabler/copyright';
	import Engine from '~icons/tabler/player-play';
	import Ladder from '~icons/tabler/list-numbers';
	import Close from '~icons/tabler/x';
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';

	let { closeMenu } = $props();

	const github = { href: 'https://github.com/' + page.data.github, active: true };

	const discord = { href: 'https://discord.gg/MTn9mVUG5n', active: true };

	type menuItem = {
		title: string;
		icon: typeof Engine;
		href: string;
		sections: string[];
		feature: boolean;
	};

	/* Three primary areas: start and manage games, manage game modes, and all
	 * device settings (which include more than the panel's own settings menu). */
	let menuItems = $state([
		{
			title: 'Play',
			icon: Engine,
			href: '/trainer',
			sections: ['/trainer'],
			feature: true
		},
		{
			title: 'Game settings',
			icon: Ladder,
			href: '/game',
			sections: ['/game'],
			feature: true
		},
		{
			title: 'Settings',
			icon: Settings,
			href: '/settings',
			sections: ['/settings', '/setup', '/wifi', '/connections', '/system', '/ethernet', '/user'],
			feature: true
		}
	] as menuItem[]);

	let activeTitle = $derived(
		menuItems.find((item) =>
			item.sections.some(
				(section) => page.url.pathname === section || page.url.pathname.startsWith(section + '/')
			)
		)?.title ?? ''
	);
</script>

<div class="bg-base-200 text-base-content flex h-full w-screen max-w-none flex-col p-4 lg:w-80 lg:max-w-sm">
	<div class="mb-4 flex items-center justify-between gap-3">
		<a href="/" class="rounded-box flex min-w-0 items-center active:scale-[0.98]" onclick={closeMenu}>
			<img src={logo} alt="Logo" class="max-h-12 max-w-12 h-auto w-auto shrink-0 object-contain" />
			<h1 class="truncate px-3 text-2xl font-bold">{page.data.appName}</h1>
		</a>
		<button type="button" class="btn btn-ghost btn-circle h-12 w-12 lg:hidden" aria-label="Close menu" onclick={closeMenu}>
			<Close class="h-7 w-7" />
		</button>
	</div>

	<ul class="menu w-full rounded-box menu-vertical flex-nowrap gap-3 overflow-y-auto p-0 text-base">
		{#each menuItems as menuItem (menuItem.title)}
			{#if menuItem.feature}
				<li>
					<a
						href={menuItem.href}
						class:bg-primary={menuItem.title === activeTitle}
						class:text-primary-content={menuItem.title === activeTitle}
						class="flex min-h-20 items-center gap-4 rounded-2xl px-4 text-2xl font-bold"
						aria-current={menuItem.title === activeTitle ? 'page' : undefined}
						onclick={closeMenu}
					>
						<menuItem.icon class="h-8 w-8 shrink-0" />{menuItem.title}
					</a>
				</li>
			{/if}
		{/each}
	</ul>

	<div class="grow"></div>

	{#if page.data.features.security}
		<div class="flex items-center">
			<Avatar class="h-8 w-8" />
			<span class="grow px-4 text-xl font-bold">{$user.username}</span>
			<button
				type="button"
				class="btn btn-ghost btn-circle h-12 w-12"
				aria-label="Log out"
				onclick={() => {
					user.invalidate();
				}}
			>
				<Logout class="h-7 w-7 rotate-180" />
			</button>
		</div>
	{/if}

	<div class="divider my-0"></div>
	<div class="flex items-center">
		{#if github.active}
			<a href={github.href} class="btn btn-ghost" target="_blank" rel="noopener noreferrer"
				><Github class="h-5 w-5" /></a
			>
		{/if}
		{#if discord.active}
			<a href={discord.href} class="btn btn-ghost" target="_blank" rel="noopener noreferrer"
				><Discord class="h-5 w-5" /></a
			>
		{/if}
		<div class="inline-flex grow items-center justify-end text-sm">
			<Copyright class="h-4 w-4" /><span class="px-2">{page.data.copyright}</span>
		</div>
	</div>
</div>
