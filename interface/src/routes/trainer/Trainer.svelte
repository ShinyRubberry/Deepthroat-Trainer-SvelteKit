<script lang="ts">
	import { onMount } from 'svelte';
	import { trainer, type TrainerCommand, type TrainerSettings } from '$lib/trainer/client.svelte';
	import {
		buildPreset,
		decodePreset,
		encodePreset,
		presetSettingsPatch,
		presetSummary
	} from '$lib/trainer/presets';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import ModeChoices from '$lib/components/ModeChoices.svelte';
	import PacingSettings from '$lib/components/PacingSettings.svelte';
	import Target from '~icons/tabler/target-arrow';
	import Play from '~icons/tabler/player-play';
	import Stop from '~icons/tabler/player-stop';
	import Flag from '~icons/tabler/flag';
	import Sliders from '~icons/tabler/adjustments-horizontal';
	import Crosshair from '~icons/tabler/crosshair';
	import BackIcon from '~icons/tabler/arrow-left';
	import NextIcon from '~icons/tabler/arrow-right';

	const trainerState = trainer.state;
	const settings = trainer.settings;

	function command(patch: Partial<TrainerCommand>) {
		return trainer.command(patch);
	}

	function saveSettings(patch: Partial<TrainerSettings>) {
		return trainer.saveSettings(patch);
	}

	const UNIT_NAMES = ['mm', 'cm', 'in'];
	const PRESET_SLOTS = 4;

	function levelNumbers(): number[] {
		const count = Math.max(1, Math.min(10, Number(settings.level_count) || 1));
		return Array.from({ length: count }, (_, i) => i + 1);
	}

	function levelValue(level: number, which: 'mm' | 'max_mm'): number {
		return Number(settings[`level${level}_${which}`] ?? 0);
	}

	let goalLevel = $derived(
		trainerState.goal_level >= 1 && trainerState.goal_level <= levelNumbers().length
			? trainerState.goal_level
			: 0
	);
	let playingReps = $derived(Number(settings.play_mode) === 1);

	function chooseLevel(level: number) {
		command({ goal_level: level });
	}

	/* --------------------------------------------------------------- presets ---
	 * A preset is the whole game recipe, stored on the device in two settings
	 * fields (name + compact JSON). One tap restores settings and starting level. */
	let savingPreset = $state(false);
	let presetNameField = $state('');
	let step = $state(0); /* 0 style, 1 level, 2 start */

	function presetCount(): number {
		return Math.max(0, Math.min(PRESET_SLOTS, Number(settings.game_preset_count) || 0));
	}

	function presetName(slot: number): string {
		return String(settings[`game_preset${slot + 1}_name`] ?? '') || `Preset ${slot + 1}`;
	}

	function presetData(slot: number) {
		return decodePreset(String(settings[`game_preset${slot + 1}_data`] ?? ''));
	}

	function presetSummaryAt(slot: number): string {
		const preset = presetData(slot);
		return preset ? presetSummary(preset) : '';
	}

	function savePreset() {
		const slot = presetCount() < PRESET_SLOTS ? presetCount() : PRESET_SLOTS - 1;
		const name = presetNameField.trim().slice(0, 19) || `Preset ${slot + 1}`;
		const patch: Record<string, string | number> = {
			[`game_preset${slot + 1}_name`]: name,
			[`game_preset${slot + 1}_data`]: encodePreset(buildPreset(settings, trainerState))
		};
		if (presetCount() < PRESET_SLOTS) patch.game_preset_count = slot + 1;
		saveSettings(patch as Partial<TrainerSettings>);
		presetNameField = '';
		savingPreset = false;
	}

	async function loadPreset(slot: number) {
		const preset = presetData(slot);
		if (!preset) return;
		await saveSettings(presetSettingsPatch(preset));
		await command({ goal_level: preset.gl });
		step = 2;
	}

	function stopGame() {
		command({ session_stop: true });
		step = 0;
	}

	/* The ring: 270 degrees of a circle, drawn with a dash pattern. */
	const RING_RADIUS = 90;
	const RING_CIRCUMFERENCE = 2 * Math.PI * RING_RADIUS;
	const RING_ARC = RING_CIRCUMFERENCE * 0.75;

	let ringValue = $derived(Math.max(0, Math.min(1, trainerState.gauge)) * RING_ARC);
	/* -135 puts the start of the dash pattern at the lower left, and the arc then
	 * runs clockwise over the top, the same way the panel draws it. */
	function angleFor(mm: number) {
		return 135 + 270 * (settings.max_depth_mm > 0 ? mm / settings.max_depth_mm : 0);
	}
	let peakAngle = $derived(angleFor(trainerState.peak_mm));
	let goalAngle = $derived(angleFor(trainerState.goal_mm));
	let limitAngle = $derived(angleFor(trainerState.goal_limit_mm));
	let displayDepth = $derived(
		trainerState.units === 1
			? trainerState.depth_mm / 10
			: trainerState.units === 2
				? trainerState.depth_mm / 25.4
				: trainerState.depth_mm
	);
	let displayDepthText = $derived(
		trainerState.units === 0 ? displayDepth.toFixed(0) : displayDepth.toFixed(1)
	);

	function formatSeconds(value: number) {
		const total = Math.max(0, Math.round(value));
		const minutes = Math.floor(total / 60);
		const seconds = total % 60;
		return minutes + ':' + String(seconds).padStart(2, '0');
	}

	onMount(() => {
		trainer.loadState();
		trainer.loadSettings();
		return trainer.subscribe();
	});
</script>

{#if trainerState.session_active}
<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Target class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Play</span>
	{/snippet}

	<div class="live-grid">
		<div class="live-gauge-wrap">
		<!-- The same ring the panel draws: 270 degrees, peak and goal marked. -->
		<svg viewBox="0 0 220 220" class="live-gauge" role="img" aria-label="Live depth gauge">
			<circle cx="110" cy="110" r="74" fill="#0c1519" stroke="currentColor" stroke-opacity="0.1" />
			<g transform="rotate(135 110 110)">
				<circle
					cx="110"
					cy="110"
					r={RING_RADIUS}
					fill="none"
					stroke="currentColor"
					stroke-opacity="0.15"
					stroke-width="16"
					stroke-linecap="round"
					stroke-dasharray="{RING_ARC} {RING_CIRCUMFERENCE}"
				/>
				<circle
					cx="110"
					cy="110"
					r={RING_RADIUS}
					fill="none"
					stroke={trainerState.in_zone ? 'var(--color-success)' : 'var(--color-primary)'}
					stroke-width="16"
					stroke-linecap="round"
					stroke-dasharray="{ringValue} {RING_CIRCUMFERENCE}"
				/>
			</g>
			{#if trainerState.goal_mm > 0}
				<line
					x1="110"
					y1="8"
					x2="110"
					y2="24"
					stroke="var(--color-warning)"
					stroke-width="4"
					transform="rotate({goalAngle} 110 110)"
				/>
			{/if}
			{#if trainerState.goal_limit_mm > 0}
				<!-- The top of the goal's band: past this the depth is no longer the goal. -->
				<line
					x1="110"
					y1="6"
					x2="110"
					y2="20"
					stroke="currentColor"
					stroke-opacity="0.6"
					stroke-width="2"
					transform="rotate({limitAngle} 110 110)"
				/>
			{/if}
			{#if trainerState.peak_mm > 0}
				<line
					x1="110"
					y1="2"
					x2="110"
					y2="14"
					stroke="currentColor"
					stroke-width="3"
					transform="rotate({peakAngle} 110 110)"
				/>
			{/if}
			<text x="110" y="104" text-anchor="middle" class="fill-current text-6xl font-bold">
				{displayDepthText}
			</text>
			<text x="110" y="130" text-anchor="middle" class="fill-current text-xl">
				{UNIT_NAMES[trainerState.units]}
			</text>
			<text x="110" y="154" text-anchor="middle" class="fill-current text-sm opacity-70">
				{trainerState.level_name}
			</text>
		</svg>

		<div class="live-stop">
			<div class="live-stop-label">Game running · {trainerState.level_name}</div>
			<button type="button" class="btn btn-error min-h-16 w-full text-lg" onclick={stopGame}>
				<Stop class="h-6 w-6" /><span>Stop game</span>
			</button>
		</div>
		</div>

		<div class="w-full space-y-3">
			<div class="stats stats-vertical stats-stack">
				<div class="stat">
					<div class="stat-title">Distance</div>
					<div class="stat-value text-2xl">
						{trainerState.range_mm >= 0 ? trainerState.range_mm.toFixed(0) + ' mm' : '--'}
					</div>
					<div class="stat-desc">
						{trainerState.sensor_model}{trainerState.sensor_model_id > 0
							? ' (0x' + trainerState.sensor_model_id.toString(16).toUpperCase() + ')'
							: ''}
						&middot; {trainerState.sensor_mode}
					</div>
					<div class="stat-desc">
						{trainerState.sensor_status_text} ({trainerState.sensor_status})
					</div>
				</div>
				<div class="stat">
					<div class="stat-title">Peak</div>
					<div class="stat-value text-2xl">{trainerState.peak_mm.toFixed(0)} mm</div>
					<div class="stat-desc">session holds: {trainerState.session_holds}</div>
				</div>
				<div class="stat">
					<div class="stat-title">{trainerState.session_active ? 'Session' : 'Last session'}</div>
					<div class="stat-value text-2xl">
						{formatSeconds(
							trainerState.session_active
								? trainerState.session_seconds
								: trainerState.last_session_seconds
						)}
					</div>
					<div class="stat-desc">
						avg {(trainerState.session_active
							? trainerState.session_avg_mm
							: trainerState.last_session_avg_mm
						).toFixed(0)} mm &middot; peak
						{(trainerState.session_active
							? trainerState.peak_mm
							: trainerState.last_session_peak_mm
						).toFixed(0)} mm
					</div>
					<div class="stat-desc">
						{trainerState.session_active ? 'live' : trainerState.last_session_holds + ' holds'}
					</div>
				</div>
				<div class="stat">
					<div class="stat-title">Reps</div>
					<div class="stat-value text-2xl">
						{trainerState.rep_target > 0 ? trainerState.reps_left : trainerState.rep_count}
					</div>
					<div class="stat-desc">
						{trainerState.rep_target > 0
							? trainerState.rep_target + ' in the set, ' + trainerState.reps_left + ' left'
							: 'counting up, ' + trainerState.rep_count + ' done'}
					</div>
					<div class="stat-desc">
						{trainerState.play_mode === 1
							? trainerState.rep_armed
								? 'back at the start, ready'
								: 'release to count the next one'
							: 'hold mode: pick Reps in the settings'}
					</div>
				</div>
			</div>

			<div class="live-tools">
				<button type="button" class="btn btn-sm" onclick={() => command({ reset_peak: true })}>
					<Flag class="h-4 w-4" /> Reset peak
				</button>
				<span class="label">Clears the deepest depth reached in this game. The game keeps running.</span>
			</div>

			{#if trainerState.notice}
				<div class="alert alert-info report-banner shadow">{trainerState.notice}</div>
			{/if}
			{#if !trainerState.sensor_present}
				<div class="alert alert-error py-3 shadow">
					No distance sensor on the I2C bus (SDA 47, SCL 48, address 0x29). Check the wiring.
				</div>
			{/if}

			<div class="divider">Goal</div>
			<div>
				<div class="label">
					Hold {trainerState.hold_seconds_needed.toFixed(1)} s between {trainerState.goal_mm.toFixed(0)} and
					{trainerState.goal_limit_mm.toFixed(0)} mm: {(trainerState.hold_progress * 100).toFixed(0)} %
				</div>
				<progress
					class="progress progress-primary w-full"
					value={trainerState.hold_progress * 100}
					max="100"
				></progress>
				<div class="label">
					{trainerState.hold_complete
						? 'Hold complete'
						: trainerState.in_zone
							? trainerState.hold_seconds_held.toFixed(1) + ' s in the goal'
							: trainerState.goal_level > 0
								? 'Reach the goal, and stay under its upper limit'
								: 'Pick free play or a level below, or save a preset'}
				</div>
			</div>
		</div>
	</div>
</SettingsCard>

{/if}

{#if !trainerState.session_active}
<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Play class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Start a game</span>
	{/snippet}

	<div class="sensor-panel">
		<div class="flex flex-col gap-3 sm:flex-row sm:items-center sm:justify-between">
			<div class="flex items-center gap-3">
				<span
					class="h-3 w-3 shrink-0 rounded-full {trainerState.sensor_present
						? 'bg-success'
						: 'bg-error'}"
				></span>
				<div>
					<div class="font-bold">
						{trainerState.sensor_present ? 'Sensor ready' : 'No sensor detected'}
					</div>
					<div class="text-sm opacity-70">
						{#if trainerState.sensor_present}
							{trainerState.range_mm >= 0
								? trainerState.range_mm.toFixed(0) + ' mm range'
								: '-- range'} ·
							{trainerState.depth_mm.toFixed(0)} mm depth
						{:else}
							Check the sensor connection
						{/if}
					</div>
				</div>
			</div>
			{#if trainerState.session_active}
				<button class="btn btn-ghost" onclick={() => command({ reset_peak: true })}>
					<Flag class="h-5 w-5" /> Reset peak
				</button>
			{:else}
				<button class="btn" onclick={() => command({ zero: true })}>
					<Crosshair class="h-5 w-5" /> Set zero here
				</button>
			{/if}
		</div>

		<div class="sensor-explain rounded-box bg-base-200 flex items-start gap-3 p-3 text-sm">
			<span class="bg-base-300 mt-0.5 flex h-7 w-7 shrink-0 items-center justify-center rounded-full">
				{#if trainerState.session_active}
					<Flag class="h-4 w-4" />
				{:else}
					<Crosshair class="h-4 w-4" />
				{/if}
			</span>
			<div class="min-w-0">
				{#if trainerState.session_active}
					<div class="font-semibold">Reset peak</div>
					<p class="mt-0.5 opacity-70">
						Clears the deepest depth reached in this game. The game keeps running.
					</p>
				{:else}
					<div class="font-semibold">What Set zero here does</div>
					<p class="mt-0.5 opacity-70">
						Makes the current position depth 0 mm. Put the trainer where a game starts, then press it.
						Level bands stay unchanged.
					</p>
				{/if}
			</div>
		</div>
	</div>

	{#if trainerState.notice}
		<div class="alert alert-info report-banner shadow">{trainerState.notice}</div>
	{/if}
	{#if !trainerState.sensor_present}
		<div class="alert alert-error py-3 shadow">
			No distance sensor on the I2C bus (SDA 47, SCL 48, address 0x29). Check the wiring.
		</div>
	{/if}


	{#if trainerState.session_active}
		<div class="rounded-box bg-base-100 p-4 text-center">
			<div class="text-xl font-bold">Game running · {trainerState.level_name}</div>
			<div class="label">
				{formatSeconds(trainerState.session_seconds)} elapsed ·
				{playingReps ? 'Reps' : 'Hold'}
			</div>
		</div>
		<button type="button" class="btn btn-error min-h-20 w-full text-xl" onclick={stopGame}>
			<Stop class="h-7 w-7" /><span>Stop game</span>
		</button>
	{:else}
		{#if presetCount() > 0}
			<div class="flex flex-col gap-2">
				<span class="label">Start from a preset</span>
				<div class="grid grid-cols-1 gap-2 sm:grid-cols-2">
					{#each Array(PRESET_SLOTS).fill(0).map((_, i) => i) as slot (slot)}
						{#if slot < presetCount()}
							<button
								type="button"
								class="choice-tile"
								onclick={() => loadPreset(slot)}
							>
								<span class="text-base font-bold">{presetName(slot)}</span>
								<span class="text-sm opacity-70">{presetSummaryAt(slot)}</span>
							</button>
						{/if}
					{/each}
				</div>
			</div>
		{/if}

		<div class="step-row" aria-label="Game setup steps">
			{#each ['Mode', 'Level', 'Start'] as label, index (label)}
				<span
					class="step-pill"
					class:step-pill-active={index === step}
					class:step-pill-done={index < step}
					aria-current={index === step ? 'step' : undefined}
				>
					{index + 1}. {label}
				</span>
			{/each}
		</div>

		{#if step === 0}
			<div class="fieldset">
				<span class="label">Choose how progress is counted inside the level band.</span>
				<ModeChoices
					mode={playingReps ? 1 : 0}
					holdSeconds={Number(settings.hold_seconds)}
					repsTarget={Number(settings.reps_target)}
					onselect={(mode) => saveSettings({ play_mode: mode })}
				/>
			</div>
			<button type="button" class="btn btn-primary min-h-16 w-full text-lg" onclick={() => (step = 1)}>
				Next <NextIcon class="h-5 w-5" />
			</button>
		{:else if step === 1}
			<div class="fieldset">
				<span class="label">Where should the game start?</span>
				<div class="grid grid-cols-2 gap-3 sm:grid-cols-3">
					<button
						type="button"
						class="choice-tile"
						class:choice-tile-active={goalLevel === 0}
						aria-pressed={goalLevel === 0}
						onclick={() => chooseLevel(0)}
					>
						<span class="text-base font-bold">Free play</span>
						<span class="text-sm opacity-70">No goal band</span>
					</button>
					{#each levelNumbers() as level (level)}
						<button
							type="button"
							class="choice-tile"
							class:choice-tile-active={goalLevel === level}
							aria-pressed={goalLevel === level}
							onclick={() => chooseLevel(level)}
						>
							<span class="text-base font-bold">Level {level}</span>
							<span class="text-sm opacity-70">
								{levelValue(level, 'mm').toFixed(0)}–{levelValue(level, 'max_mm').toFixed(0)} mm
							</span>
						</button>
					{/each}
				</div>
			</div>
			<div class="flex gap-3">
				<button type="button" class="btn btn-ghost min-h-16 flex-1" onclick={() => (step = 0)}>
					<BackIcon class="h-5 w-5" /> Back
				</button>
				<button type="button" class="btn btn-primary min-h-16 flex-1" onclick={() => (step = 2)}>
					Next <NextIcon class="h-5 w-5" />
				</button>
			</div>
		{:else}
			<div class="rounded-box bg-base-100 flex flex-col divide-y divide-base-300 p-4">
				<div class="flex items-start justify-between gap-3 py-2">
					<span class="opacity-70">Mode</span>
					<span class="text-right font-bold">
						{playingReps ? 'Reps' : 'Hold'}
					</span>
				</div>
				<div class="flex items-start justify-between gap-3 py-2">
					<span class="opacity-70">Starting level</span>
					<span class="text-right font-bold">
						{goalLevel === 0
							? 'Free play'
							: `Level ${goalLevel} · ${levelValue(goalLevel, 'mm').toFixed(0)}–${levelValue(goalLevel, 'max_mm').toFixed(0)} mm`}
					</span>
				</div>
				<div class="flex items-start justify-between gap-3 py-2">
					<span class="opacity-70">Pace</span>
					<span class="text-right font-bold">
						{playingReps
							? Number(settings.reps_target) > 0
								? Number(settings.reps_target) + ' reps per set'
								: 'Count up'
							: `Hold ${Number(settings.hold_seconds).toFixed(1)} s`}
					</span>
				</div>
			</div>
			<button
				type="button"
				class="btn btn-primary min-h-20 w-full text-xl"
				disabled={!trainerState.sensor_present}
				onclick={() => command({ session_start: true })}
			>
				<Play class="h-7 w-7" /><span>Start game</span>
			</button>
			<div class="flex gap-3">
				<button type="button" class="btn btn-ghost min-h-14 flex-1" onclick={() => (step = 1)}>
					<BackIcon class="h-5 w-5" /> Back
				</button>
				<button
					type="button"
					class="btn btn-ghost min-h-14 flex-1"
					onclick={() => (savingPreset = !savingPreset)}
				>
					{savingPreset ? 'Cancel' : 'Save this setup as preset'}
				</button>
			</div>
			{#if savingPreset}
				<div class="flex flex-col gap-2 sm:flex-row">
					<input
						id="presetName"
						class="input input-bordered w-full"
						maxlength="19"
						placeholder="Preset name, e.g. Warm-up"
						bind:value={presetNameField}
					/>
					<button class="btn btn-primary" onclick={savePreset}>Save preset</button>
				</div>
			{/if}
		{/if}
	{/if}

	<a href="/game" class="btn btn-ghost w-full">Game settings: levels, ladder, progression, praise</a>
</SettingsCard>
{/if}

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Sliders class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Advanced settings</span>
	{/snippet}

	<div class="label">
		Pacing: hold time, reps in a set, rest between reps and how far out counts as rest.
	</div>
	<PacingSettings />
</SettingsCard>
