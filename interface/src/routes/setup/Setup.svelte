<script lang="ts">
	import { onMount } from 'svelte';
	import { notifications } from '$lib/components/toasts/notifications';
	import {
		trainer,
		authHeaders as authHeader,
		type TrainerCommand,
		type TrainerSettings
	} from '$lib/trainer/client.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import NumberStepper from '$lib/components/NumberStepper.svelte';
	import Ruler from '~icons/tabler/ruler-measure';
	import Sparkles from '~icons/tabler/sparkles';
	import Palette from '~icons/tabler/palette';
	import Device from '~icons/tabler/device-desktop-analytics';
	import Sensor from '~icons/tabler/radar-2';
	import { ShockMonitor } from '$lib/shock.svelte';
	import Bolt from '~icons/tabler/bolt';

	/* The panel's palette. The fallbacks are the same values the firmware ships with, so the page
	 * shows the colours actually in use even before anything has been chosen. */
	const colourFields = [
		{ key: 'colour_bg', label: 'Background', fallback: '#000000' },
		{ key: 'colour_track', label: 'Ring track', fallback: '#383838' },
		{ key: 'colour_accent', label: 'Ring value', fallback: '#00ffff' },
		{ key: 'colour_zone', label: 'In the band', fallback: '#00ff00' },
		{ key: 'colour_done', label: 'Hold complete', fallback: '#ffffff' },
		{ key: 'colour_goal', label: 'Goal tick', fallback: '#ffa500' },
		{ key: 'colour_peak', label: 'Peak tick', fallback: '#7b7d7b' },
		{ key: 'colour_text', label: 'Text', fallback: '#ffffff' },
		{ key: 'colour_dim', label: 'Dim text', fallback: '#9c9d9c' },
		{ key: 'colour_warn', label: 'Warning', fallback: '#ff0000' }
	] as const;

	function resetColours() {
		const patch: Record<string, string> = {};
		for (const field of colourFields) {
			patch[field.key] = field.fallback;
		}
		saveSettings(patch as Partial<TrainerSettings>);
	}

	const settings = trainer.settings;
	const trainerState = trainer.state;

	function saveSettings(patch: Partial<TrainerSettings>) {
		return trainer.saveSettings(patch);
	}

	function command(patch: Partial<TrainerCommand>) {
		return trainer.command(patch);
	}

	/* ------------------------------------------------------------ shock output ---
	 * The 433 MHz transmitter on the header. Off unless it is switched on here: the
	 * firmware refuses every command while shock_enabled is false, and every command
	 * ends with a zero-intensity terminator, so one lost packet cannot hold a shock on.
	 */
	const SHOCK_MODELS = ['CaiXianlin', 'Petrainer', 'Petrainer 998DR', 'Wellturn T330', 'D80'];
	/* A test shot needs two clicks within this window. One click only arms the button,
	 * because a shock is a thing that happens to a person. */
	const ARM_MS = 6000;
	let testArmedUntil = $state(0);
	let now = $state(Date.now());
	const testArmed = $derived(now < testArmedUntil);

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

	/* A test shot at the cap or 30 %, whichever is lower, for 300 ms. */
	async function testFire() {
		const clickedAt = Date.now();
		if (!(clickedAt < testArmedUntil)) {
			testArmedUntil = clickedAt + ARM_MS;
			now = clickedAt;
			return;
		}
		testArmedUntil = 0;
		now = clickedAt;
		try {
			const response = await fetch('/rest/shock/fire', {
				method: 'POST',
				headers: authHeader(),
				body: JSON.stringify({
					type: 'shock',
					intensity: Math.min(30, Number(settings.shock_max_intensity)),
					duration_ms: 300
				})
			});
			const body = await response.json();
			if (response.ok) notifications.success('Test shot sent', 2000);
			else notifications.error(body.error ?? 'Refused (' + response.status + ')', 3000);
		} catch (error) {
			console.error('Error:', error);
		}
		loadShock();
	}

	/* Play one of the panel animations now, so it can be seen without doing a rep. */
	function playEffect(kind: number) {
		const patch =
			kind === 2
				? { fx: 2, fx_count: trainerState.rep_count || 5, fx_text: settings.praise }
				: { fx: 1, fx_count: (trainerState.rep_count || 0) + 1 };
		return command(patch);
	}

	onMount(() => {
		trainer.loadSettings();
		trainer.loadState();
		loadShock();
		const unsubscribe = trainer.subscribe();
		const shockTimer = setInterval(loadShock, 2000);
		const clockTimer = setInterval(() => {
			now = Date.now();
		}, 1000);
		return () => {
			unsubscribe();
			clearInterval(shockTimer);
			clearInterval(clockTimer);
		};
	});
</script>

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Ruler class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>Calibration</span>
	{/snippet}

	<div class="grid grid-cols-1 gap-x-8 gap-y-2 md:grid-cols-2">
		<NumberStepper
			id="reference"
			label="Zero reference"
			value={Number(settings.reference_mm)}
			min={20}
			max={240}
			step={1}
			unit="mm"
			onchange={(value) => saveSettings({ reference_mm: value })}
		>
			<div class="label">
				The distance at which the depth counts as 0. Everything closer is depth. Right now:
				{trainerState.depth_raw_mm >= 0
					? trainerState.depth_raw_mm.toFixed(0) + ' mm'
					: '--'} in front of the sensor, depth {trainerState.depth_mm.toFixed(1)} mm.
			</div>
		</NumberStepper>

		<NumberStepper
			id="maxdepth"
			label="Full scale"
			value={Number(settings.max_depth_mm)}
			min={10}
			max={240}
			step={5}
			unit="mm"
			onchange={(value) => saveSettings({ max_depth_mm: value })}
		>
			<div class="label">The ring is full at this depth, and the depth is clamped here.</div>
		</NumberStepper>

		<NumberStepper
			id="calibration"
			label="Calibration"
			value={Number(settings.calibration_mm)}
			min={-60}
			max={60}
			step={0.5}
			unit="mm"
			onchange={(value) => saveSettings({ calibration_mm: value })}
		>
			<div class="label">
				Added to every distance. "Set zero here" on the Play page writes this value so the distance
				in front of the sensor means depth 0.
			</div>
		</NumberStepper>

		<NumberStepper
			id="tau"
			label="Smoothing"
			value={Number(settings.filter_tau_s)}
			min={0}
			max={1}
			step={0.05}
			unit="s"
			onchange={(value) => saveSettings({ filter_tau_s: value })}
		>
			<div class="label">Time constant of the filter. 0 shows the raw sensor, which is noisy.</div>
		</NumberStepper>

		<div class="fieldset">
			<label class="label" for="units">Units</label>
			<select
				id="units"
				class="select select-primary w-full"
				value={settings.units}
				onchange={(event) => saveSettings({ units: Number(event.currentTarget.value) })}
			>
				<option value={0}>millimetres</option>
				<option value={1}>centimetres</option>
				<option value={2}>inches</option>
			</select>
			<div class="label">The panel and the live readout follow this.</div>
		</div>
	</div>
</SettingsCard>

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Sparkles class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>Panel animations</span>
	{/snippet}

	<div class="text-base">
		One rep plays the count with the reminder to come all the way back out. The last rep of a set
		plays the praise animation. Both play on the panel whether or not this page is open.
	</div>

	<div class="flex flex-wrap gap-2 pt-4">
		<button class="btn btn-primary inline-flex items-center" onclick={() => playEffect(1)}>
			<Sparkles class="mr-2 h-5 w-5" /><span>Play the rep animation</span>
		</button>
		<button class="btn inline-flex items-center" onclick={() => playEffect(2)}>
			<Sparkles class="mr-2 h-5 w-5" /><span>Play the praise animation</span>
		</button>
	</div>
	<div class="label">
		The praise animation says "{settings.praise}" and the count of the last set.
	</div>
</SettingsCard>

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Palette class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>Panel colours</span>
	{/snippet}

	<div class="label">
		What the trainer's panel draws with. A change repaints the panel at once, so the picker and the
		panel do not sit out of step.
	</div>

	<div class="grid grid-cols-1 gap-x-8 gap-y-2 md:grid-cols-2">
		{#each colourFields as field (field.key)}
			<label class="label flex cursor-pointer items-center gap-3" for={field.key}>
				<input
					id={field.key}
					type="color"
					class="h-9 w-14 cursor-pointer rounded border border-base-300 bg-transparent p-0"
					value={String(settings[field.key] ?? field.fallback)}
					onchange={(event) =>
						saveSettings({ [field.key]: event.currentTarget.value } as Partial<TrainerSettings>)}
				/>
				<span>{field.label}</span>
			</label>
		{/each}
	</div>

	<div class="mt-3">
		<button class="btn btn-sm" onclick={resetColours}>RESET TO DEFAULTS</button>
	</div>
</SettingsCard>

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Bolt class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>The shock output</span>
	{/snippet}

	<!-- The panic control is first on the page, so a hand finds it without scrolling. It is
	     never disabled: pressing it while the output is already off is harmless, and a button
	     that greys itself out in an emergency is a button nobody trusts. -->
	<div class="rounded-box bg-base-100 flex flex-wrap items-center gap-3 p-3">
		<button class="btn btn-error btn-lg" onclick={disableAllShocks}>DISABLE ALL SHOCKS</button>
		<div class="label">
			{#if shock.enabled}
				Armed: {shock.model}, at most {shock.max_intensity} % for {shock.max_duration_ms} ms, one command
				every {shock.min_gap_ms} ms.
			{:else}
				Off. Nothing is transmitted.
			{/if}
			Data on GPIO {shock.pin}. {shock.frames} frames sent, {shock.rejects} refused{shock.last_reason
				? ' (last: ' + shock.last_reason + ')'
				: ''}.
		</div>
	</div>

	<div class="mt-2 grid grid-cols-1 gap-x-8 gap-y-2 md:grid-cols-2">
		<div class="fieldset">
			<label class="label cursor-pointer justify-start" for="shockenabled">
				<input
					id="shockenabled"
					type="checkbox"
					class="toggle toggle-error mr-3"
					checked={settings.shock_enabled}
					onchange={(event) => setShock({ shock_enabled: event.currentTarget.checked })}
				/>
				<span class="text-base">Shocks are allowed</span>
			</label>
			<div class="label">
				While this is off the firmware refuses every command with 409. On, a game mode or the test
				button can transmit, within the caps below. The switch is stored, so it survives a restart:
				press DISABLE ALL SHOCKS when the session ends.
			</div>
		</div>

		<div class="fieldset">
			<label class="label" for="shockmodel">Shocker model</label>
			<select
				id="shockmodel"
				class="select select-bordered"
				value={settings.shock_model}
				onchange={(event) => setShock({ shock_model: Number(event.currentTarget.value) })}
			>
				{#each SHOCK_MODELS as name, index (name)}
					<option value={index}>{name}</option>
				{/each}
			</select>
			<div class="label">
				The receiver family cannot be heard over the air, so this must match the shocker in the
				room.
			</div>
		</div>

		<div class="fieldset">
			<label class="label" for="shockid">Receiver id ({settings.shock_id})</label>
			<input
				id="shockid"
				type="number"
				min="0"
				max="65535"
				step="1"
				class="input input-bordered"
				bind:value={settings.shock_id}
				onchange={() => setShock({ shock_id: Number(settings.shock_id) })}
			/>
			<div class="label">The pair code of the receiver. Most shockers ship at 1.</div>
		</div>

		<div class="fieldset">
			<label class="label" for="shockchannel">Channel ({settings.shock_channel})</label>
			<select
				id="shockchannel"
				class="select select-bordered"
				value={settings.shock_channel}
				onchange={(event) => setShock({ shock_channel: Number(event.currentTarget.value) })}
			>
				{#each [0, 1, 2, 3] as channel (channel)}
					<option value={channel}>{channel}</option>
				{/each}
			</select>
			<div class="label">Which output of a multi-channel receiver the command goes to.</div>
		</div>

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
				Longer requests are shortened to this. Every command ends with a zero-intensity terminator,
				so one lost packet cannot hold a shock on.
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

	<div class="mt-2 flex flex-wrap items-center gap-2">
		<button
			class="btn btn-sm {testArmed ? 'btn-error' : 'btn-outline'}"
			onclick={testFire}
			disabled={!shock.enabled || !shock.ready}
		>
			{testArmed ? 'CLICK AGAIN TO SEND' : 'Test shot'}
		</button>
		<span class="label">
			One shock of at most 30 % for 300 ms. Two clicks within six seconds. Nothing happens while the
			output is off.
		</span>
	</div>
</SettingsCard>

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Device class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>Display</span>
	{/snippet}

	<div class="grid grid-cols-1 gap-x-8 gap-y-2 md:grid-cols-2">
		<NumberStepper
			id="brightness"
			label="Brightness"
			value={Number(settings.display_brightness)}
			min={1}
			max={100}
			step={1}
			unit="%"
			onchange={(value) => saveSettings({ display_brightness: value })}
		>
			<div class="label">
				Panel: {trainerState.display_present ? 'present' : 'not found'}, {trainerState.display_frames}
				frames drawn
			</div>
		</NumberStepper>

		<NumberStepper
			id="dim"
			label="Idle brightness"
			value={Number(settings.dim_brightness)}
			min={0}
			max={100}
			step={1}
			unit="%"
			onchange={(value) => saveSettings({ dim_brightness: value })}
		/>

		<NumberStepper
			id="timeout"
			label="Dim after"
			value={Number(settings.display_timeout_s)}
			min={0}
			max={600}
			step={10}
			unit="s"
			onchange={(value) => saveSettings({ display_timeout_s: value })}
		>
			<div class="label">0 keeps the panel at full brightness. It never dims during a session.</div>
		</NumberStepper>

		<div class="fieldset">
			<label class="label cursor-pointer justify-start" for="displayon">
				<input
					id="displayon"
					type="checkbox"
					class="toggle toggle-primary mr-3"
					bind:checked={trainerState.display_on}
					onchange={() => command({ display_on: trainerState.display_on })}
				/>
				<span class="text-base">Panel on</span>
			</label>
			<div class="label">
				Touch: {trainerState.touch_present ? 'present' : 'not found'}, {trainerState.touch_presses} presses.
				A tap on the burger button opens the menu: SETTINGS for Wi-Fi, CALIBRATE and SET ZERO; PLAY for MODE, LEVEL and START; CANCEL stops a session. Swipe right goes back. No long press.
			</div>
		</div>
	</div>
</SettingsCard>

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Sensor class="mr-2 h-6 w-6 shrink-0 self-end" />
	{/snippet}
	{#snippet title()}
		<span>Sensor and board</span>
	{/snippet}

	<div class="stats stats-vertical shadow sm:stats-horizontal">
		<div class="stat">
			<div class="stat-title">Sensor</div>
			<div class="stat-value text-xl">{trainerState.sensor_model}</div>
			<div class="stat-desc">
				model id 0x{trainerState.sensor_model_id.toString(16).toUpperCase()}
			</div>
			<div class="stat-desc">{trainerState.sensor_mode}</div>
		</div>
		<div class="stat">
			<div class="stat-title">Samples</div>
			<div class="stat-value text-xl">{trainerState.sensor_good}</div>
			<div class="stat-desc">{trainerState.sensor_bad} rejected</div>
			<div class="stat-desc">{trainerState.sensor_status_text}</div>
		</div>
		<div class="stat">
			<div class="stat-title">Raw depth</div>
			<div class="stat-value text-xl">
				{trainerState.depth_raw_mm >= 0 ? trainerState.depth_raw_mm.toFixed(0) + ' mm' : '--'}
			</div>
			<div class="stat-desc">filtered {trainerState.depth_mm.toFixed(1)} mm</div>
			<div class="stat-desc">reference {trainerState.reference_mm.toFixed(0)} mm</div>
		</div>
		<div class="stat">
			<div class="stat-title">Battery</div>
			<div class="stat-value text-xl">
				{trainerState.battery_known ? trainerState.battery_v.toFixed(2) + ' V' : '--'}
			</div>
			<div class="stat-desc">meaningless while USB is connected</div>
		</div>
	</div>

	<div class="mt-4 text-sm opacity-70">
		The sensor sits on the same I2C bus as the touch controller and the display expander: SDA
		GPIO47, SCL GPIO48, address 0x29, 3.3 V. A second device on that bus at 0x29 is not possible
		without moving the touch controller.
	</div>
</SettingsCard>
