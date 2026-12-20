<script lang="ts">
	import { onMount } from 'svelte';
	import { notifications } from '$lib/components/toasts/notifications';
	import {
		trainer,
		authHeaders as authHeader,
		type TrainerSettings
	} from '$lib/trainer/client.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import NumberStepper from '$lib/components/NumberStepper.svelte';
	import { ShockMonitor } from '$lib/shock.svelte';
	import Bolt from '~icons/tabler/bolt';
	import Copy from '~icons/tabler/copy';
	import ChevronDown from '~icons/tabler/chevron-down';

	/* ------------------------------------------------------------ shock output ---
	 * The 433 MHz transmitter on the header. Off unless it is switched on here: the
	 * firmware refuses every command while shock_enabled is false, and every command
	 * ends with a zero-intensity terminator, so one lost packet cannot hold a shock on.
	 */
	const settings = trainer.settings;

	function saveSettings(patch: Partial<TrainerSettings>) {
		return trainer.saveSettings(patch);
	}

	const SHOCK_MODELS = ['CaiXianlin', 'Petrainer', 'Petrainer 998DR', 'Wellturn T330', 'D80'];
	const SHOCK_CHANNELS = ['CH1', 'CH2', 'CH3'];
	const MAX_COLLARS = 8;
	let pairingCollar = $state(0);

	interface CollarView {
		index: number;
		label: string;
		remoteId: number;
		pairable: boolean;
		channel: number;
		verified: boolean;
	}

	function buildCollars(source: TrainerSettings): CollarView[] {
		const list: CollarView[] = [];
		const count = Math.max(0, Math.min(MAX_COLLARS, Number(source.shock_collar_count) || 0));
		for (let i = 1; i <= count; i++) {
			list.push({
				index: i,
				label: String(source[`shock_collar${i}_label`] ?? ''),
				remoteId: Number(source[`shock_collar${i}_remote_id`] ?? 0),
				pairable: Boolean(source[`shock_collar${i}_pairable`]),
				channel: Number(source[`shock_collar${i}_channel`] ?? 0),
				verified: Boolean(source[`shock_collar${i}_verified`])
			});
		}
		return list;
	}

	const collars = $derived(buildCollars(settings));
	const remoteGroups = $derived(buildRemoteGroups(collars));
	let addingRemote = $state(false);
	let newRemoteId = $state('');

	function buildRemoteGroups(list: CollarView[]) {
		const groups = new Map<number, CollarView[]>();
		for (const collar of list) {
			const members = groups.get(collar.remoteId) ?? [];
			members.push(collar);
			groups.set(collar.remoteId, members);
		}
		return [...groups.entries()].map(([remoteId, members]) => ({ remoteId, collars: members }));
	}

	function nextFreeChannel(list: CollarView[], remoteId: number): number {
		const used = new Set(
			list.filter((collar) => collar.remoteId === remoteId).map((collar) => collar.channel)
		);
		for (let channel = 0; channel < SHOCK_CHANNELS.length; channel++) {
			if (!used.has(channel)) return channel;
		}
		return -1;
	}

	function clampRemoteId(value: number) {
		return Math.max(0, Math.min(65535, Math.round(Number(value) || 0)));
	}

	function nextCollar(list: CollarView[], remoteId: number, pairable: boolean): CollarView | null {
		if (list.length >= MAX_COLLARS) {
			notifications.error('At most ' + MAX_COLLARS + ' collars', 3000);
			return null;
		}
		const channel = nextFreeChannel(list, remoteId);
		if (channel < 0) {
			notifications.error('All three channels are in use for this remote', 3000);
			return null;
		}
		const index = list.length + 1;
		return {
			index,
			label: 'Collar ' + index,
			remoteId,
			pairable,
			channel,
			verified: false
		};
	}

	function groupIsPaired(remoteId: number) {
		return buildCollars(settings).some(
			(collar) => collar.remoteId === remoteId && collar.verified
		);
	}

	function addChannel(remoteId: number) {
		const list = buildCollars(settings);
		const pairable = list.find((collar) => collar.remoteId === remoteId)?.pairable ?? false;
		const collar = nextCollar(list, remoteId, pairable);
		if (!collar) return;
		list.push(collar);
		if (pairable && !groupIsPaired(remoteId)) pairingCollar = collar.index;
		return saveCollars(list);
	}

	function addCopiedRemote() {
		if (newRemoteId.trim() === '') {
			notifications.error('Enter an existing transmitter ID', 3000);
			return;
		}
		const remoteId = clampRemoteId(Number(newRemoteId));
		const list = buildCollars(settings);
		const collar = nextCollar(list, remoteId, false);
		if (!collar) return;
		list.push(collar);
		newRemoteId = '';
		addingRemote = false;
		pairingCollar = 0;
		return saveCollars(list);
	}

	function addBoardRemote() {
		const list = buildCollars(settings);
		const remoteId = randomRemoteId();
		const collar = nextCollar(list, remoteId, true);
		if (!collar) return;
		list.push(collar);
		addingRemote = false;
		pairingCollar = collar.index;
		return saveCollars(list);
	}

	function hex4(value: number) {
		return value.toString(16).toUpperCase().padStart(4, '0');
	}

	const shockMonitor = new ShockMonitor();
	const shock = shockMonitor.state;

	function loadShock() {
		return shockMonitor.load();
	}

	/* One shocker setting, written to the device and read back from /rest/shock. */
	function setShock(patch: Record<string, number | boolean>) {
		Object.assign(settings, patch);
		saveSettings(patch as Partial<TrainerSettings>).then(loadShock);
	}

	async function disableAllShocks() {
		settings.shock_enabled = false;
		saveSettings({ shock_enabled: false });
		await shockMonitor.stop();
	}

	function collarPatch(list: CollarView[]): Partial<TrainerSettings> {
		const patch: Record<string, number | boolean | string> = { shock_collar_count: list.length };
		list.forEach((collar, index) => {
			const n = index + 1;
			patch[`shock_collar${n}_label`] = collar.label;
			patch[`shock_collar${n}_remote_id`] = collar.remoteId;
			patch[`shock_collar${n}_pairable`] = collar.pairable;
			patch[`shock_collar${n}_channel`] = collar.channel;
			patch[`shock_collar${n}_verified`] = collar.verified;
		});
		return patch as Partial<TrainerSettings>;
	}

	function saveCollars(list: CollarView[]) {
		return saveSettings(collarPatch(list)).then(() => loadShock());
	}

	function updateCollar(index: number, patch: Partial<CollarView>) {
		const list = buildCollars(settings).map((collar) =>
			collar.index === index ? { ...collar, ...patch } : collar
		);
		return saveCollars(list);
	}

	function deleteCollar(index: number) {
		const list = buildCollars(settings)
			.filter((collar) => collar.index !== index)
			.map((collar, position) => ({ ...collar, index: position + 1 }));
		return saveCollars(list);
	}

	function randomRemoteId(): number {
		const used = new Set(buildCollars(settings).map((collar) => collar.remoteId));
		const buffer = new Uint16Array(1);
		for (let attempt = 0; attempt < 20; attempt++) {
			crypto.getRandomValues(buffer);
			const value = buffer[0] === 0 ? 1 : buffer[0];
			if (!used.has(value)) return value;
		}
		return 1 + Math.floor(Math.random() * 65534);
	}

	/* Sends the stored collar's transmitter ID for 1 s while the collar listens in its
	 * pairing mode. It does not verify the collar; the test shot does. */
	async function sendPairingSignal(collar: CollarView) {
		pairingCollar = collar.index;
		try {
			const response = await fetch('/rest/shock/pair', {
				method: 'POST',
				headers: authHeader(),
				body: JSON.stringify({ collar: collar.index })
			});
			const body = await response.json();
			if (response.ok) notifications.success('Pairing signal sent', 2000);
			else notifications.error(body.error ?? 'Refused (' + response.status + ')', 3000);
		} catch (error) {
			console.error('Error:', error);
		}
		await loadShock();
	}

	/* A test sound (beep) for 300 ms; a successful beep marks the collar verified and
	 * locks pairing for that remote. */
	async function testFireCollar(collar: CollarView) {
		try {
			const response = await fetch('/rest/shock/fire', {
				method: 'POST',
				headers: authHeader(),
				body: JSON.stringify({
					collar: collar.index,
					type: 'sound',
					intensity: 0,
					duration_ms: 300
				})
			});
			const body = await response.json();
			if (response.ok) {
				notifications.success('Test sound sent', 2000);
				await trainer.loadSettings();
				if (pairingCollar === collar.index) pairingCollar = 0;
			} else notifications.error(body.error ?? 'Refused (' + response.status + ')', 3000);
		} catch (error) {
			console.error('Error:', error);
		}
		loadShock();
	}


	onMount(() => {
		trainer.loadSettings();
		loadShock();
		const shockTimer = setInterval(loadShock, 1000);
		return () => {
			clearInterval(shockTimer);
		};
	});
</script>

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Bolt class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>The shock output</span>
	{/snippet}

	<!-- The panic control is first on the page, so a hand finds it without scrolling. It is
	     never disabled: pressing it while the output is already off is harmless, and a button
	     that greys itself out in an emergency is a button nobody trusts. -->
	<div class="shock-status" class:shock-status-armed={shock.enabled}>
		<div class="shock-status-head">
			<button class="btn btn-error btn-lg shock-panic-btn" onclick={disableAllShocks}>
				DISABLE ALL SHOCKS
			</button>
			<div class="shock-state">
				<span
					class="shock-state-dot"
					class:shock-state-dot-armed={shock.enabled}
					aria-hidden="true"
				></span>
				{shock.enabled ? 'Transmission armed' : 'Transmission off'}
			</div>
		</div>
		<p class="shock-state-line">
			{#if shock.enabled}
				Armed: {shock.model}, at most {shock.max_intensity} % for {shock.max_duration_ms} ms, one
				command every {shock.min_gap_ms} ms.
			{:else}
				Off. Nothing is transmitted.
			{/if}
		</p>
		<p class="shock-state-meta">
			Data on GPIO {shock.pin}, receiver on GPIO {shock.rx_pin}. {shock.frames} frames sent, {shock.rejects}
			refused{shock.last_reason ? ' (last: ' + shock.last_reason + ')' : ''}.
		</p>
	</div>

	<label class="shock-enable" for="shockenabled">
		<input
			id="shockenabled"
			type="checkbox"
			class="toggle toggle-error"
			checked={settings.shock_enabled}
			onchange={(event) => setShock({ shock_enabled: event.currentTarget.checked })}
		/>
		<span class="shock-enable-copy">
			<span class="shock-enable-title">Shocks are allowed</span>
			<span class="shock-enable-text">
				While off, the firmware refuses every command. On, game modes and Test sound can transmit
				within the limits below. Stored across restarts; press DISABLE ALL SHOCKS when a session
				ends.
			</span>
		</span>
	</label>

	<section class="shock-section" aria-labelledby="shock-remotes-heading">
		<div class="shock-section-head">
			<h3 class="shock-section-title" id="shock-remotes-heading">Remotes and collars</h3>
			<button
				type="button"
				class="btn btn-sm btn-outline"
				onclick={() => (addingRemote = !addingRemote)}
				disabled={collars.length >= MAX_COLLARS}
			>
				{addingRemote ? 'Cancel' : 'Add remote'}
			</button>
		</div>
		<p class="shock-section-hint">
			Collars are grouped by transmitter ID. Pairing works only on a board remote with no verified
			collar; copied remotes keep their original pairing. Delete verified collars to pair again.
		</p>

		{#if addingRemote}
			<div class="shock-add-panel">
				<div class="shock-options">
					<button type="button" class="shock-option" onclick={addBoardRemote}>
						<span class="shock-option-head">
							<Bolt aria-hidden="true" />
							<span>Create board remote</span>
						</span>
						<span class="shock-option-desc">
							New group with a random transmitter ID from this board. Pair a collar to it with
							Pairing signal.
						</span>
					</button>

					<div class="shock-option">
						<label class="shock-option-head" for="newremoteid">
							<Copy aria-hidden="true" />
							<span>Copy existing remote</span>
						</label>
						<p class="shock-option-desc">
							Enter the existing remote's 16-bit transmitter ID to control its already paired
							collars; its pairing is left untouched.
						</p>
						<div class="shock-option-form">
							<input
								id="newremoteid"
								type="number"
								min="0"
								max="65535"
								step="1"
								class="input input-sm input-bordered"
								aria-label="Existing remote transmitter ID"
								value={newRemoteId}
								oninput={(event) => (newRemoteId = event.currentTarget.value)}
							/>
							<button
								type="button"
								class="btn btn-sm btn-outline"
								onclick={addCopiedRemote}
								disabled={collars.length >= MAX_COLLARS}
							>
								Copy remote
							</button>
						</div>
					</div>
				</div>
			</div>
		{/if}

		{#if remoteGroups.length === 0 && !addingRemote}
			<div class="shock-empty">
				<span class="shock-empty-title">No remotes yet.</span>
				<span class="shock-empty-copy">
					Add a remote to pair a new collar, or copy an existing remote by its transmitter ID.
				</span>
			</div>
		{/if}

		{#if remoteGroups.length > 0}
			<div class="shock-remotes">
				{#each remoteGroups as group (group.remoteId)}
					{@const groupPaired = group.collars.some((collar) => collar.verified)}
					{@const groupPairable = group.collars.some((collar) => collar.pairable)}
					<article class="shock-remote" class:shock-remote-paired={groupPaired}>
						<header class="shock-remote-head">
							<div class="fieldset shock-remote-field">
								<span class="shock-field-label">
									Remote transmitter ID
									<span class="shock-remote-kind">
										{groupPairable ? 'Board remote' : 'Copied remote'}
									</span>
								</span>
								<span class="shock-remote-id-value">0x{hex4(group.remoteId)}</span>
							</div>
							<button
								type="button"
								class="btn btn-sm btn-outline"
								onclick={() => addChannel(group.remoteId)}
								disabled={group.collars.length >= SHOCK_CHANNELS.length ||
									collars.length >= MAX_COLLARS}
							>
								Add channel
							</button>
						</header>

						<div class="shock-collars">
							{#each group.collars as collar (collar.index)}
								<div class="shock-collar">
									<div class="shock-collar-top">
										<input
											class="input input-sm input-bordered shock-collar-name"
											aria-label="Collar label"
											value={collar.label}
											onchange={(event) =>
												updateCollar(collar.index, { label: event.currentTarget.value })}
										/>
										<span
											class="badge shock-pill {collar.verified
												? 'shock-pill-verified'
												: 'shock-pill-pending'}"
										>
											{collar.verified ? 'verified' : 'unverified'}
										</span>
									</div>

									{#if groupPairable && !groupPaired && pairingCollar === collar.index}
										<div class="shock-pairing-guide">
											<span class="shock-pairing-id">
												Pairing ID 0x{hex4(collar.remoteId)} on {SHOCK_CHANNELS[collar.channel]}
											</span>
											<ol class="shock-pairing-steps">
												<li>Put the collar into its pairing mode.</li>
												<li>
													Click Pairing signal within its pairing window (1 s vibrate at 1 %). This
													replaces the collar's original remote.
												</li>
												<li>Use Test sound to verify.</li>
											</ol>
										</div>
									{/if}

									<div class="shock-collar-grid">
										<div class="fieldset shock-collar-field">
											<label for="collarchannel{collar.index}">Channel</label>
											<select
												id="collarchannel{collar.index}"
												class="select select-sm select-bordered"
												value={collar.channel}
												disabled
											>
												{#each SHOCK_CHANNELS as name, channel (name)}
													<option value={channel}>{name}</option>
												{/each}
											</select>
										</div>
										<div class="shock-collar-actions">
											{#if groupPairable && !groupPaired && !collar.verified}
												<button
													type="button"
													class="btn btn-sm btn-outline"
													onclick={() => sendPairingSignal(collar)}
													disabled={!shock.enabled || !shock.ready}
												>
													Pairing signal
												</button>
											{/if}
											<button
												type="button"
												class="btn btn-sm"
												onclick={() => testFireCollar(collar)}
												disabled={!shock.enabled || !shock.ready}
											>
												Test sound
											</button>
											<button
												type="button"
												class="btn btn-sm btn-ghost shock-delete"
												onclick={() => deleteCollar(collar.index)}
											>
												Delete
											</button>
										</div>
									</div>
								</div>
							{/each}
						</div>
					</article>
				{/each}
			</div>
		{/if}
	</section>

	<section class="shock-limits" aria-labelledby="shock-limits-heading">
		<h3 class="shock-subhead" id="shock-limits-heading">Safety limits</h3>
		<p class="shock-section-hint">Every command is clamped to these, whatever a game or the API asks for.</p>
		<div class="shock-limits-grid">
			<NumberStepper
				id="shockintensity"
				label="Highest intensity"
				value={Number(settings.shock_max_intensity)}
				min={0}
				max={100}
				step={1}
				unit="%"
				onchange={(value) => setShock({ shock_max_intensity: value })}
			>
				<div class="label">
					The firmware clamps every request to this, so a game mode cannot go past the number set
					here.
				</div>
			</NumberStepper>

			<NumberStepper
				id="shockduration"
				label="Longest command"
				value={Number(settings.shock_max_duration_ms)}
				min={50}
				max={5000}
				step={50}
				unit="ms"
				onchange={(value) => setShock({ shock_max_duration_ms: value })}
			>
				<div class="label">
					Longer requests are shortened to this. Every command ends with a zero-intensity
					terminator, so one lost packet cannot hold a shock on.
				</div>
			</NumberStepper>

			<NumberStepper
				id="shockgap"
				label="Shortest pause between commands"
				value={Number(settings.shock_min_gap_ms)}
				min={100}
				max={5000}
				step={50}
				unit="ms"
				onchange={(value) => setShock({ shock_min_gap_ms: value })}
			>
				<div class="label">
					A command that arrives sooner is refused with 429. This keeps a fast game from streaming
					commands at the receiver.
				</div>
			</NumberStepper>
		</div>
	</section>

	<details class="shock-details">
		<summary>
			<span>Radio details</span>
			<ChevronDown class="shock-details-chevron" aria-hidden="true" />
		</summary>
		<div class="shock-details-body">
			<div class="fieldset">
				<label class="label" for="shockmodel">Shocker model</label>
				<select id="shockmodel" class="select select-bordered" value={settings.shock_model} disabled>
					{#each SHOCK_MODELS as name, index (name)}
						<option value={index}>{name}</option>
					{/each}
				</select>
				<div class="label">
					Only CaiXianlin is wired up for now; the selector stays disabled until the other families
					can be tested.
				</div>
			</div>

			<div class="fieldset">
				<label class="label" for="shockrxpin">Receiver pin (temporary)</label>
				<input
					id="shockrxpin"
					type="number"
					min="0"
					max="48"
					step="1"
					class="input input-bordered"
					value={settings.shock_rx_pin}
					onchange={(event) => setShock({ shock_rx_pin: Number(event.currentTarget.value) })}
				/>
				<div class="label">
					The GPIO the 433 MHz receiver is wired to (default GP2; the transmitter uses GP1).
					Temporary until the module's pin is fixed.
				</div>
			</div>
		</div>
	</details>
</SettingsCard>

