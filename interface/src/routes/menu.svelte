<script lang="ts">
	import logo from '$lib/assets/logo.png';
	import Github from '~icons/tabler/brand-github';
	import Discord from '~icons/tabler/brand-discord';
	import Settings from '~icons/tabler/settings';
	import Avatar from '~icons/tabler/user-circle';
	import Logout from '~icons/tabler/logout';
	import Engine from '~icons/tabler/player-play';
	import Ladder from '~icons/tabler/list-numbers';
	import { page } from '$app/state';
	import { user } from '$lib/stores/user';

	const areas = [
		{ title: 'Play', icon: Engine, href: '/trainer' },
		{ title: 'Game settings', icon: Ladder, href: '/game' },
		{ title: 'Settings', icon: Settings, href: '/settings' }
	];
	let active = $derived(
		areas.find((area) => page.url.pathname === area.href || page.url.pathname.startsWith(area.href + '/'))
			?.href ?? '/settings'
	);
</script>

<aside class="app-menu">
	<a href="/" class="mb-6 hidden items-center gap-3 text-xl font-bold lg:flex">
		<img src={logo} alt="" class="h-9 w-9 object-contain opacity-75" />
		{page.data.appName}
	</a>
	<nav class="primary-nav" aria-label="Main">
		{#each areas as area (area.href)}
			<a href={area.href} aria-current={area.href === active ? 'page' : undefined}>
				<area.icon class="h-5 w-5 shrink-0" aria-hidden="true" />
				{area.title}
			</a>
		{/each}
	</nav>
	<div class="mt-auto px-4 lg:block lg:px-0" class:hidden={page.url.pathname !== '/settings'}>
		{#if page.data.features.security}
			<div class="app-menu-account flex items-center gap-3">
				<Avatar class="h-6 w-6" aria-hidden="true" />
				<span class="grow truncate">{$user.username}</span>
				<button type="button" class="btn btn-ghost" onclick={() => user.invalidate()}>
					<Logout class="h-5 w-5 rotate-180" /> Log out
				</button>
			</div>
		{/if}
		<div class="flex flex-wrap items-center border-t border-base-300 py-2">
			<a href={'https://github.com/' + page.data.github} aria-label="GitHub" class="btn btn-ghost" target="_blank" rel="noopener noreferrer">
				<Github class="h-5 w-5" />
			</a>
			<a href="https://discord.gg/MTn9mVUG5n" aria-label="Discord" class="btn btn-ghost" target="_blank" rel="noopener noreferrer">
				<Discord class="h-5 w-5" />
			</a>
			<span class="ml-auto text-sm opacity-75">© {page.data.copyright}</span>
		</div>
	</div>
</aside>
