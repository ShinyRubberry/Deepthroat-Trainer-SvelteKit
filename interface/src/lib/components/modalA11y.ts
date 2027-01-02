const FOCUSABLE =
	'a[href], button:not([disabled]), input:not([disabled]), select:not([disabled]), textarea:not([disabled]), [tabindex]:not([tabindex="-1"])';

function reducedMotion(): boolean {
	return typeof window !== 'undefined' && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
}

export function modalFlyParams(extra: Record<string, unknown> = {}) {
	return reducedMotion() ? { duration: 0, ...extra } : { y: 24, duration: 180, ...extra };
}

/** Focus on open, Tab containment scoped to this dialog, focus restoration on close. */
export function modalFocus(node: HTMLElement) {
	const previous = document.activeElement as HTMLElement | null;
	const panel = (node.querySelector('.dialog-panel') as HTMLElement) ?? node;
	panel.setAttribute('tabindex', '-1');

	const items = () => Array.from(panel.querySelectorAll<HTMLElement>(FOCUSABLE));

	const initial = panel.querySelector<HTMLElement>('[data-autofocus]') ?? items()[0] ?? panel;
	// Focus after mount so initial render settles without scrolling the page behind.
	requestAnimationFrame(() => initial.focus({ preventScroll: true }));

	function onKeydown(event: KeyboardEvent) {
		if (event.key !== 'Tab') return;
		const list = items();
		event.preventDefault();
		if (list.length === 0) {
			panel.focus({ preventScroll: true });
			return;
		}
		const active = document.activeElement as HTMLElement | null;
		const index = active ? list.indexOf(active) : -1;
		let next = event.shiftKey ? index - 1 : index + 1;
		if (index === -1) next = event.shiftKey ? list.length - 1 : 0;
		if (next < 0) next = list.length - 1;
		if (next >= list.length) next = 0;
		list[next].focus({ preventScroll: true });
	}

	panel.addEventListener('keydown', onKeydown);

	return {
		destroy() {
			panel.removeEventListener('keydown', onKeydown);
			if (previous && previous.isConnected) previous.focus({ preventScroll: true });
		}
	};
}
