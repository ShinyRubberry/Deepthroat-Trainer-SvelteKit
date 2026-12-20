import type { PageLoad } from './$types';

export const load = (async () => {
	return {
		title: 'Shock output'
	};
}) satisfies PageLoad;
