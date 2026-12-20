import { notifications } from '$lib/components/toasts/notifications';
import { authHeaders } from '$lib/trainer/client.svelte';
import { stopShocks } from '$lib/stopShocks';

export interface ShockStatus {
	enabled: boolean;
	model: string;
	rx_pin: number;
	max_intensity: number;
	max_duration_ms: number;
	min_gap_ms: number;
	pin: number;
	ready: boolean;
	active: boolean;
	frames: number;
	rejects: number;
	last_reason: string;
	learn_active: boolean;
	heard_valid: boolean;
	heard_id: number;
	heard_channel: number;
	heard_mode: number;
	heard_power: number;
}

export class ShockMonitor {
	state = $state<ShockStatus>({
		enabled: false,
		model: 'caixianlin',
		rx_pin: 1,
		max_intensity: 30,
		max_duration_ms: 2000,
		min_gap_ms: 500,
		pin: 2,
		ready: false,
		active: false,
		frames: 0,
		rejects: 0,
		last_reason: '',
		learn_active: false,
		heard_valid: false,
		heard_id: 0,
		heard_channel: 0,
		heard_mode: 0,
		heard_power: 0
	});

	async load(): Promise<void> {
		try {
			const response = await fetch('/rest/shock', { method: 'GET', headers: authHeaders() });
			if (response.ok) Object.assign(this.state, await response.json());
		} catch (error) {
			console.error('Error:', error);
		}
	}

	async stop(): Promise<void> {
		try {
			await stopShocks(authHeaders());
			notifications.success('Stop requested; output disabled', 3000);
		} catch (error) {
			console.error('Error:', error);
			notifications.error('The stop did not get through', 3000);
		}
		await this.load();
	}

	async learn(active: boolean): Promise<void> {
		try {
			const response = await fetch('/rest/shock/learn', {
				method: 'POST',
				headers: authHeaders(),
				body: JSON.stringify({ active })
			});
			if (response.ok) Object.assign(this.state, await response.json());
		} catch (error) {
			console.error('Error:', error);
		}
	}
}
