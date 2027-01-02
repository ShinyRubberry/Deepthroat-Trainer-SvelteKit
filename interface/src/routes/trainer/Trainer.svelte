<script lang="ts">
	import { onMount, tick } from 'svelte';
	import { notifications } from '$lib/components/toasts/notifications';
	import {
		trainer,
		authHeaders as authHeader,
		type TrainerCommand,
		type TrainerSettings
	} from '$lib/trainer/client.svelte';
	import { ShockMonitor } from '$lib/shock.svelte';
	import {
		buildPreset,
		decodePreset,
		deletePresetPatch,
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
	import Check from '~icons/tabler/check';
	import NextIcon from '~icons/tabler/arrow-right';
	import Delete from '~icons/tabler/trash';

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

	let wasSessionActive = false;
	$effect(() => {
		const active = trainerState.session_active;
		if (active && !wasSessionActive) window.scrollTo(0, 0);
		wasSessionActive = active;
	});

	let goalLevel = $derived(
		trainerState.goal_level >= 1 && trainerState.goal_level <= levelNumbers().length
			? trainerState.goal_level
			: 0
	);
	let playingReps = $derived(Number(settings.play_mode) === 1);
	let playingAI = $derived(Number(settings.play_mode) === 2);

	function chooseLevel(level: number) {
		command({ goal_level: level });
	}

	function firstWalkLevel(): number {
		const levels = levelNumbers();
		return settings.level_count_down ? levels[levels.length - 1] : levels[0];
	}

	function selectMode(mode: number) {
		saveSettings({ play_mode: mode });
		/* Free play is Hold-only; Reps always needs a level band. */
		if (mode === 1 && goalLevel === 0) {
			chooseLevel(firstWalkLevel());
		}
	}

	/* --------------------------------------------------------------- presets ---
	 * A preset is the whole game recipe, stored on the device in two settings
	 * fields (name + compact JSON). One tap restores settings and starting level. */
	let savingPreset = $state(false);
	let presetNameField = $state('');
	let step = $state(0);
	let stepNav = $state<HTMLDivElement>();

	async function showStep(index: number) {
		step = index;
		savingPreset = false;
		if (index >= 1 && playingReps && goalLevel === 0) {
			chooseLevel(firstWalkLevel());
		}
		await tick();
		stepNav?.querySelector<HTMLButtonElement>('[aria-current]')?.focus();
	}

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

	function deletePreset(slot: number) {
		const patch = deletePresetPatch(settings, slot, PRESET_SLOTS);
		if (Object.keys(patch).length > 0) saveSettings(patch);
	}

	async function loadPreset(slot: number) {
		const preset = presetData(slot);
		if (!preset) return;
		await saveSettings(presetSettingsPatch(preset));
		const goal =
			preset.m === 1 && preset.gl === 0
				? preset.d
					? Math.max(1, Math.min(10, preset.lc))
					: 1
				: preset.gl;
		await command({ goal_level: goal });
		showStep(3);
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

	const AI_GOAL_KINDS: Record<string, string> = {
		climb: 'Climb',
		hold: 'Hold',
		quick: 'Quick',
		deep: 'Deep'
	};
	const AI_PHASES: Record<string, string> = { climb: 'Climb', push: 'Push', top: 'Top' };

	function aiGoalKindLabel(kind: string) {
		return AI_GOAL_KINDS[kind] ?? kind;
	}

	function aiPhaseLabel(phase: string) {
		return AI_PHASES[phase] ?? phase;
	}

	function formatSeconds(value: number) {
		const total = Math.max(0, Math.round(value));
		const minutes = Math.floor(total / 60);
		const seconds = total % 60;
		return minutes + ':' + String(seconds).padStart(2, '0');
	}

	/* --------------------------------------------------- Pain & Pleasure ---
	 * Roles belong to the game setup, not to the collar config. They are keyed by
	 * transmitter address (remote_id << 2 | channel) so collars can be reorganised in
	 * Shock output without moving a saved role. */
	const GAME_ROLE_OPTIONS = [
		{ value: 0, label: 'Off' },
		{ value: 1, label: 'Pain' },
		{ value: 2, label: 'Pleasure' },
		{ value: 3, label: 'Both' }
	];
	const MAX_GAME_ROLES = 16;

	interface GameCollar {
		index: number;
		key: number;
		label: string;
		remoteId: number;
		channel: number;
	}

	function hex4(value: number) {
		return value.toString(16).toUpperCase().padStart(4, '0');
	}

	function verifiedCollarList(source: TrainerSettings): GameCollar[] {
		const list: GameCollar[] = [];
		const count = Math.max(0, Math.min(8, Number(source.shock_collar_count) || 0));
		for (let i = 1; i <= count; i++) {
			if (!source[`shock_collar${i}_verified`]) continue;
			const remoteId = Number(source[`shock_collar${i}_remote_id`] ?? 0);
			const channel = Number(source[`shock_collar${i}_channel`] ?? 0);
			list.push({
				index: i,
				key: remoteId * 4 + channel,
				label: String(source[`shock_collar${i}_label`] ?? ''),
				remoteId,
				channel
			});
		}
		return list;
	}

	function buildGameRoles(source: TrainerSettings) {
		const map = new Map<number, number>();
		const count = Math.max(0, Math.min(MAX_GAME_ROLES, Number(source.game_shock_role_count) || 0));
		for (let i = 1; i <= count; i++) {
			const role = Number(source[`game_shock_role${i}_role`] ?? 0);
			const key = Number(source[`game_shock_role${i}_key`] ?? 0);
			if (role >= 1 && role <= 3) map.set(key, role);
		}
		return map;
	}

	const verifiedCollars = $derived(verifiedCollarList(settings));
	const gameRoles = $derived(buildGameRoles(settings));

	function roleFor(collar: GameCollar) {
		return gameRoles.get(collar.key) ?? 0;
	}

	function roleLabel(role: number) {
		return GAME_ROLE_OPTIONS.find((option) => option.value === role)?.label ?? 'Off';
	}

	function roleSummary() {
		const assigned = verifiedCollars
			.map((collar) => ({ collar, role: roleFor(collar) }))
			.filter((entry) => entry.role > 0);
		if (assigned.length === 0) return 'All off';
		return assigned
			.map((entry) => `${entry.collar.label || 'Collar ' + entry.collar.index}: ${roleLabel(entry.role)}`)
			.join(' · ');
	}

	const shockMonitor = new ShockMonitor();
	const shock = shockMonitor.state;
	let identifying = $state(0);

	async function identifyCollar(collar: GameCollar) {
		if (identifying !== 0 || !shock.enabled || !shock.ready) return;
		identifying = collar.index;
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
			if (response.ok) notifications.success('Identify beep sent', 1500);
			else notifications.error(body.error ?? 'Refused (' + response.status + ')', 3000);
		} catch (error) {
			console.error('Identify beep:', error);
			notifications.error('Identify did not get through', 3000);
		}
		identifying = 0;
		shockMonitor.load();
	}

	const shockCap = $derived(Math.max(0, Math.min(100, Number(settings.shock_max_intensity) || 0)));
	let punishmentLevel = $state<number | null>(null);
	const manualIntensity = $derived.by(() => {
		const base =
			punishmentLevel !== null
				? punishmentLevel
				: Number(settings.shock_manual_intensity) < 0
					? shockCap
					: Number(settings.shock_manual_intensity);
		return Math.max(0, Math.min(shockCap, base));
	});
	const painActionCollars = $derived(
		verifiedCollars.filter((collar) => {
			const role = roleFor(collar);
			return role === 1 || role === 3;
		})
	);
	const pleasureActionCollars = $derived(
		verifiedCollars.filter((collar) => {
			const role = roleFor(collar);
			return role === 2 || role === 3;
		})
	);
	let actionBusy = $state('');
	let coolingDown = $state(false);
	let cooldownTimer: ReturnType<typeof setTimeout> | undefined;

	const manualActionsLocked = $derived(
		!shock.enabled || !shock.ready || actionBusy !== '' || coolingDown
	);
	const shockActionDisabled = $derived(manualActionsLocked || painActionCollars.length === 0);
	const pleasureActionDisabled = $derived(
		manualActionsLocked || pleasureActionCollars.length === 0
	);
	const manualActionHint = $derived.by(() => {
		if (!shock.enabled || !shock.ready) return '';
		const missing: string[] = [];
		if (painActionCollars.length === 0) missing.push('Pain');
		if (pleasureActionCollars.length === 0) missing.push('Pleasure');
		if (missing.length === 0) return '';
		if (missing.length === 2) {
			return 'No verified collars have a Pain or Pleasure role. Assign roles in Pain & Pleasure before starting.';
		}
		return `No verified collar has the ${missing[0]} role; assign it in Pain & Pleasure before starting.`;
	});

	function setManualIntensity(value: number) {
		const clamped = Math.max(0, Math.min(shockCap, Math.round(value)));
		punishmentLevel = clamped;
		return saveSettings({ shock_manual_intensity: clamped }).then(() => {
			if (punishmentLevel === clamped) punishmentLevel = null;
		});
	}

	async function disableAllShocks() {
		settings.shock_enabled = false;
		await shockMonitor.stop();
		await trainer.loadSettings();
	}

	async function runManualAction(kind: 'shock' | 'warning' | 'pleasure') {
		if (manualActionsLocked) return;
		if (kind === 'pleasure' && pleasureActionCollars.length === 0) return;
		if (kind !== 'pleasure' && painActionCollars.length === 0) return;
		actionBusy = kind;
		const payload =
			kind === 'shock'
				? { role: 'pain', type: 'shock', intensity: manualIntensity, duration_ms: 1000 }
				: kind === 'warning'
					? { role: 'pain', type: 'sound', intensity: 0, duration_ms: 300 }
					: { role: 'pleasure', type: 'vibrate', intensity: shockCap, duration_ms: 1000 };
		try {
			const response = await fetch('/rest/shock/fire', {
				method: 'POST',
				headers: authHeader(),
				body: JSON.stringify(payload)
			});
			const body = await response.json().catch(() => ({}));
			if (response.ok) {
				notifications.success(
					kind === 'shock' ? 'Shock sent' : kind === 'warning' ? 'Warning beep sent' : 'Pleasure sent',
					2000
				);
				coolingDown = true;
				if (cooldownTimer) clearTimeout(cooldownTimer);
				const gap = Math.max(0, Number(shock.min_gap_ms) || 0);
				cooldownTimer = setTimeout(() => (coolingDown = false), gap + 50);
				shockMonitor.load();
			} else {
				notifications.error(body.error ?? 'Refused (' + response.status + ')', 3000);
			}
		} catch (error) {
			console.error('Manual action:', error);
			notifications.error('The command did not get through', 3000);
		}
		actionBusy = '';
	}

	function setCollarRole(collar: GameCollar, role: number) {
		const map = new Map(buildGameRoles(settings));
		if (role === 0) map.delete(collar.key);
		else map.set(collar.key, role);
		const entries = [...map.entries()].slice(0, MAX_GAME_ROLES);
		const patch: Record<string, number> = { game_shock_role_count: entries.length };
		for (let i = 0; i < MAX_GAME_ROLES; i++) {
			patch[`game_shock_role${i + 1}_key`] = entries[i]?.[0] ?? 0;
			patch[`game_shock_role${i + 1}_role`] = entries[i]?.[1] ?? 0;
		}
		return saveSettings(patch as Partial<TrainerSettings>);
	}

	onMount(() => {
		trainer.loadState();
		trainer.loadSettings();
		shockMonitor.load();
		const shockTimer = setInterval(() => shockMonitor.load(), 1000);
		const unsubscribe = trainer.subscribe();
		return () => {
			unsubscribe();
			clearInterval(shockTimer);
			if (cooldownTimer) clearTimeout(cooldownTimer);
		};
	});
</script>

{#if trainerState.session_active && shock.enabled}
<div class="mx-auto mb-4 w-full max-w-5xl">
	<button type="button" class="btn btn-error min-h-16 w-full text-lg" onclick={disableAllShocks}>
		DISABLE ALL SHOCKS
	</button>
</div>
{/if}

{#if trainerState.session_active}
<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Target class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Live session</span>
	{/snippet}

	<div class="live-action-strip" aria-label="Manual collar actions">
		<div class="live-action-buttons" role="group" aria-label="Send a collar command">
			<button
				type="button"
				class="btn live-action live-action-shock"
				onclick={() => runManualAction('shock')}
				disabled={shockActionDisabled}
			>
				<span class="live-action-name">Shock</span>
				<span class="live-action-sub">{manualIntensity} %</span>
			</button>
			<button
				type="button"
				class="btn live-action live-action-warning"
				onclick={() => runManualAction('warning')}
				disabled={shockActionDisabled}
			>
				<span class="live-action-name">Warning</span>
				<span class="live-action-sub">beep</span>
			</button>
			<button
				type="button"
				class="btn live-action live-action-pleasure"
				onclick={() => runManualAction('pleasure')}
				disabled={pleasureActionDisabled}
			>
				<span class="live-action-name">Pleasure</span>
				<span class="live-action-sub">max {shockCap} %</span>
			</button>
		</div>
		<div class="live-punish">
			<div class="live-punish-head">
				<span class="live-punish-label">Punishment level</span>
				<output id="shockmanualintensity" class="live-punish-value">{manualIntensity} %</output>
			</div>
			<div class="live-punish-steps" role="group" aria-label="Adjust punishment level">
				{#each [-10, -5, 5, 10] as delta (delta)}
					<button
						type="button"
						class="btn btn-sm live-punish-step"
						aria-label="{delta > 0 ? 'Raise' : 'Lower'} punishment level by {Math.abs(delta)} %"
						disabled={!shock.enabled ||
							!shock.ready ||
							(delta > 0 && manualIntensity >= shockCap) ||
							(delta < 0 && manualIntensity <= 0)}
						onclick={() => setManualIntensity(manualIntensity + delta)}
					>
						{delta > 0 ? '+' : '−'}{Math.abs(delta)}
					</button>
				{/each}
			</div>
		</div>
		{#if !shock.enabled}
			<p class="label live-action-hint">
				Shock output is off. Turn it on in <a href="/shock">Settings → Shock output</a>.
			</p>
		{:else if !shock.ready}
			<p class="label live-action-hint">Shock radio not ready.</p>
		{:else if manualActionHint}
			<p class="label live-action-hint">{manualActionHint}</p>
		{/if}
	</div>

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
			{#if trainerState.notice}
				<div role="status" class="alert alert-info report-banner shadow">{trainerState.notice}</div>
			{/if}
			{#if !trainerState.sensor_present}
				<div class="alert alert-error py-3 shadow">
					No distance sensor on the I2C bus (SDA 47, SCL 48, address 0x29). Check the wiring.
				</div>
			{/if}

			{#if trainerState.play_mode === 2}
				<div class="rounded-box bg-base-100 flex flex-col gap-1 p-4 text-sm">
					<div class="flex flex-wrap items-center justify-between gap-2">
						<strong>AI director</strong>
						{#if trainerState.ai_phase}
							<span class="badge badge-outline">{aiPhaseLabel(trainerState.ai_phase)}</span>
						{/if}
					</div>
					{#if trainerState.goal_level > 0}
						<div class="text-base font-semibold">
							{aiGoalKindLabel(trainerState.ai_goal_kind)} · Level {trainerState.goal_level}{#if trainerState.goal_mm > 0}
								· {trainerState.goal_mm.toFixed(0)}–{trainerState.goal_limit_mm.toFixed(0)} mm{/if}
						</div>
						<div class="tabular-nums">
							Hold {trainerState.ai_hold_s.toFixed(1)} s ·
							{trainerState.ai_deadline_s >= 0
								? trainerState.ai_deadline_s.toFixed(1) + ' s left'
								: 'waiting for a reading'}
						</div>
					{:else}
						<div class="opacity-75">Starting · waiting for a reading</div>
					{/if}
					<div class:text-warning={trainerState.ai_warning}>
						{trainerState.ai_warning ? 'Warning · ' : ''}Miss → shock {trainerState.ai_pending_intensity}%,
						{(trainerState.ai_pending_duration_ms / 1000).toFixed(2)} s · Hit → vibrate reward
					</div>
					<div class="opacity-80">
						Heat {trainerState.ai_heat}/5 · mistakes {trainerState.ai_mistakes}
					</div>
					{#if trainerState.ai_last_outcome}
						<div class="opacity-80">Last: {trainerState.ai_last_outcome}</div>
					{/if}
					{#if trainerState.ai_history}
						<details class="opacity-70">
							<summary>History</summary>
							<div class="break-words">{trainerState.ai_history}</div>
						</details>
					{/if}
				</div>
			{/if}

			<div>
				<div class="label">
					Hold {trainerState.hold_seconds_needed.toFixed(1)} s between {trainerState.goal_mm.toFixed(0)} and
					{trainerState.goal_limit_mm.toFixed(0)} mm: {(trainerState.hold_progress * 100).toFixed(0)} %
				</div>
				<progress aria-label="Hold progress"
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
								: 'Free play'}
				</div>
			</div>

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
					<div class="stat-title">Session</div>
					<div class="stat-value text-2xl">{formatSeconds(trainerState.session_seconds)}</div>
					<div class="stat-desc">live · avg {trainerState.session_avg_mm.toFixed(0)} mm</div>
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

	{#if trainerState.notice}
		<div role="status" class="alert alert-info report-banner shadow">{trainerState.notice}</div>
	{/if}
	{#if !trainerState.sensor_present}
		<div class="alert alert-error py-3 shadow">
			No distance sensor on the I2C bus (SDA 47, SCL 48, address 0x29). Check the wiring.
		</div>
	{/if}

	<div class="setup-grid">
		{#if trainerState.sensor_present}
			<div class="sensor-panel">
					<div class="flex flex-wrap items-baseline gap-x-3 gap-y-1 text-sm">
						<strong class="text-success">Sensor ready</strong>
						<span class="tabular-nums">{trainerState.depth_mm.toFixed(0)} mm depth</span>
					</div>
					<details>
						<summary class="flex min-h-11 cursor-pointer items-center gap-2 text-sm font-semibold">
							<Crosshair class="h-4 w-4" aria-hidden="true" /> Calibrate sensor
						</summary>
						<div class="flex flex-col items-start gap-2 pb-2 text-sm">
							<span class="tabular-nums">
								{trainerState.range_mm >= 0 ? trainerState.range_mm.toFixed(0) + ' mm range' : '-- range'}
							</span>
							<p class="opacity-75">Makes the current position depth 0 mm. Level bands stay unchanged.</p>
							<button type="button" class="btn" onclick={() => command({ zero: true })}>
								Set zero here
							</button>
						</div>
					</details>
			</div>
		{/if}

		<div class="setup-steps flex min-w-0 flex-col gap-4">
			<div bind:this={stepNav} class="step-row" role="group" aria-label="Game setup steps">
				{#each ['Mode', 'Level', 'Pain & Pleasure', 'Review'] as label, index (label)}
					<button type="button" aria-current={index === step ? 'step' : undefined}
						onclick={() => showStep(index)}>
						{index + 1}. {label}
					</button>
				{/each}
			</div>

			{#if step === 0}
				<div class="fieldset">
					<span class="label">Choose how to count progress.</span>
					<ModeChoices
						mode={playingAI ? 2 : playingReps ? 1 : 0}
						holdSeconds={Number(settings.hold_seconds)}
						repsTarget={Number(settings.reps_target)}
						onselect={selectMode}
					/>
				</div>
				<button type="button" class="btn btn-primary min-h-16 w-full text-lg" onclick={() => showStep(1)}>
					{playingAI ? 'AI setup' : 'Choose level'} <NextIcon class="h-5 w-5" />
				</button>
			{:else if step === 1}
				{#if playingAI}
					<div class="fieldset">
						<span class="label">AI director · Ready for any level</span>
						<ul class="rounded-box bg-base-100 list-disc space-y-1 p-4 pl-8 text-sm opacity-80">
							<li>
								Climbs one level per hit until you struggle, then pushes at that level until you
								hit the goal; at the top it rotates Climb, Hold, Quick and Deep goals.
							</li>
							<li>
								A miss shocks up to {Math.min(
									Number(settings.shock_max_intensity),
									13 + Number(settings.ai_cruelty)
								)} % for {(
									Math.min(
										Number(settings.shock_max_duration_ms),
										230 + 30 * (Number(settings.ai_cruelty) - 1)
									) / 1000
								).toFixed(2)} s at heat 5; a hit vibrates a reward.
							</li>
							<li>
								Cruelty {Number(settings.ai_cruelty)}/5 sets deadline tightness, warning lead and
								pressure; holds run 2–{Number(settings.ai_hold_max_s).toFixed(0)} s with at least 4 s
								of reaction time.
								<a class="link ml-1" href="/game?section=ai">Change AI settings</a>
							</li>
						</ul>
					</div>
				{:else}
					<div class="fieldset">
						<span class="label">{playingReps ? 'Reps' : 'Hold'} · Where should the game start?</span>
						<div class="grid grid-cols-2 gap-3 sm:grid-cols-3">
							{#if !playingReps}
								<button
									type="button"
									class="choice-tile"
									class:choice-tile-active={goalLevel === 0}
									aria-pressed={goalLevel === 0}
									onclick={() => chooseLevel(0)}
								>
									<span class="flex w-full items-center justify-between text-base font-bold">Free play{#if goalLevel === 0}<Check class="h-5 w-5 shrink-0" aria-hidden="true" />{/if}</span>
									<span class="text-sm opacity-70">No goal band</span>
								</button>
							{/if}
							{#each levelNumbers() as level (level)}
								<button
									type="button"
									class="choice-tile"
									class:choice-tile-active={goalLevel === level}
									aria-pressed={goalLevel === level}
									onclick={() => chooseLevel(level)}
								>
									<span class="flex w-full items-center justify-between text-base font-bold">Level {level}{#if goalLevel === level}<Check class="h-5 w-5 shrink-0" aria-hidden="true" />{/if}</span>
									<span class="text-sm opacity-70">
										{levelValue(level, 'mm').toFixed(0)}–{levelValue(level, 'max_mm').toFixed(0)} mm
									</span>
								</button>
							{/each}
						</div>
						{#if playingReps}
							<p class="label">Reps need a target level. Free play is available in Hold mode.</p>
						{/if}
					</div>
				{/if}
				<div class="flex gap-3">
					<button type="button" class="btn btn-ghost min-h-16 flex-1" onclick={() => showStep(0)}>
						<BackIcon class="h-5 w-5" /> Back
					</button>
					<button type="button" class="btn btn-primary min-h-16 flex-1" onclick={() => showStep(2)}>
						Pain &amp; Pleasure <NextIcon class="h-5 w-5" />
					</button>
				</div>
			{:else if step === 2}
				<div class="fieldset">
					<span class="label">
						Which verified collars react as Pain (shock) or Pleasure (vibrate) in this game?
					</span>
					{#if verifiedCollars.length === 0}
						<div class="rounded-box bg-base-100 flex flex-col items-start gap-3 p-4">
							<p class="m-0 text-base font-semibold">No verified collars yet.</p>
							<p class="label m-0">
								Add and verify a collar in Settings → Shock output first, or continue with all roles
								off.
							</p>
							<a href="/shock" class="btn btn-sm">Settings → Shock output</a>
						</div>
					{:else}
						<p class="label">
							Pain sends shock, Pleasure sends vibrate, Both answers either, Off does nothing in
							this game.
						</p>
						{#if !shock.enabled}
							<p class="label">
								Shock output is off. Turn it on in <a href="/shock">Settings → Shock output</a> to
								identify a collar by its beep.
							</p>
						{/if}
						<div class="flex flex-col gap-3">
							{#each verifiedCollars as collar (collar.key)}
								<div class="rounded-box bg-base-100 flex flex-col gap-3 p-3">
									<div class="flex flex-wrap items-center justify-between gap-2">
										<span class="text-base font-bold">
											{collar.label || 'Collar ' + collar.index}
										</span>
										<div class="flex flex-wrap items-center gap-2">
											<span class="label">CH{collar.channel + 1} · 0x{hex4(collar.remoteId)}</span>
											<button
												type="button"
												class="btn btn-sm role-identify"
												aria-label="Identify {collar.label || 'Collar ' + collar.index} with a beep"
												disabled={!shock.enabled ||
													!shock.ready ||
													identifying === collar.index}
												onclick={() => identifyCollar(collar)}
											>
												{identifying === collar.index ? 'Beeping…' : 'Identify'}
											</button>
										</div>
									</div>
									<div
										class="role-row"
										role="group"
										aria-label="Role for {collar.label || 'Collar ' + collar.index}"
									>
										{#each GAME_ROLE_OPTIONS as option (option.value)}
											<button
												type="button"
												class="btn btn-sm role-choice"
												class:role-choice-active={roleFor(collar) === option.value}
												aria-pressed={roleFor(collar) === option.value}
												onclick={() => setCollarRole(collar, option.value)}
											>
												{#if roleFor(collar) === option.value}
													<Check class="h-4 w-4 shrink-0" aria-hidden="true" />
												{/if}
												{option.label}
											</button>
										{/each}
									</div>
								</div>
							{/each}
						</div>
					{/if}
				</div>
				<div class="flex gap-3">
					<button type="button" class="btn btn-ghost min-h-16 flex-1" onclick={() => showStep(1)}>
						<BackIcon class="h-5 w-5" /> Back
					</button>
					<button type="button" class="btn btn-primary min-h-16 flex-1" onclick={() => showStep(3)}>
						Review <NextIcon class="h-5 w-5" />
					</button>
				</div>
			{:else}
				<div class="rounded-box bg-base-100 flex flex-col divide-y divide-base-300 p-4">
					<div class="flex items-start justify-between gap-3 py-2">
						<span class="opacity-70">Mode</span>
						<span class="text-right font-bold">
							{playingAI ? 'AI director' : playingReps ? 'Reps' : 'Hold'}
						</span>
					</div>
					<div class="flex items-start justify-between gap-3 py-2">
						<span class="opacity-70">{playingAI ? 'Goal' : 'Starting level'}</span>
						<span class="text-right font-bold">
							{#if playingAI}
								Set by the AI director
							{:else if goalLevel === 0}
								Free play
							{:else}
								Level {goalLevel} · {levelValue(goalLevel, 'mm').toFixed(0)}–{levelValue(goalLevel, 'max_mm').toFixed(0)} mm
							{/if}
						</span>
					</div>
					<div class="flex items-start justify-between gap-3 py-2">
						<span class="opacity-70">Pace</span>
						<span class="text-right font-bold">
							{#if playingAI}
								Hold 2–{Number(settings.ai_hold_max_s).toFixed(0)} s · deadline set per goal
							{:else}
								Hold {Number(settings.hold_seconds).toFixed(1)} s
								{#if playingReps}
									· {Number(settings.reps_target) > 0 ? settings.reps_target + ' reps per set' : 'Count up'}
								{/if}
							{/if}
						</span>
					</div>
					<div class="flex items-start justify-between gap-3 py-2">
						<span class="opacity-70">Progression</span>
						<span class="text-right font-bold">
							{playingAI
								? `AI director · cruelty ${Number(settings.ai_cruelty)}/5`
								: settings.auto_advance
									? settings.level_count_down
										? 'Count down'
										: 'Climb'
									: 'Manual'}
						</span>
					</div>
					<div class="flex items-start justify-between gap-3 py-2">
						<span class="opacity-70">Pain &amp; Pleasure</span>
						<span class="text-right font-bold">{roleSummary()}</span>
					</div>
				</div>
				{#if !trainerState.sensor_present}
					<p class="text-error">Connect the sensor to start.</p>
				{/if}
				<button
					type="button"
					class="btn btn-primary min-h-20 w-full text-xl"
					disabled={!trainerState.sensor_present}
					onclick={() => command({ session_start: true })}
				>
					<Play class="h-7 w-7" /><span>Start game</span>
				</button>
				<div class="flex gap-3">
					<button type="button" class="btn btn-ghost min-h-14 flex-1" onclick={() => showStep(2)}>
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
					{#if presetCount() === PRESET_SLOTS}
						<p class="text-warning">All slots are full. Saving replaces “{presetName(PRESET_SLOTS - 1)}”.</p>
					{/if}
					<div class="flex flex-col gap-2 sm:flex-row">
						<input
							id="presetName"
							aria-label="Preset name"
							class="input input-bordered w-full"
							maxlength="19"
							placeholder="Preset name, e.g. Warm-up"
							bind:value={presetNameField}
						/>
						<button class="btn" onclick={savePreset}>
							{presetCount() === PRESET_SLOTS ? 'Replace preset' : 'Save preset'}
						</button>
					</div>
				{/if}
			{/if}
		</div>

		{#if presetCount() > 0}
			<div class="flex min-w-0 flex-col gap-2">
				<span class="label">Apply a saved setup</span>
				{#each Array(presetCount()) as _, slot (slot)}
					<div class="flex min-w-0 items-stretch gap-2">
						<button
							type="button"
							class="choice-tile min-w-0 flex-1"
							onclick={() => loadPreset(slot)}
						>
							<span class="text-base font-bold">{presetName(slot)}</span>
							<span class="text-sm opacity-70">{presetSummaryAt(slot)}</span>
						</button>
						<button
							type="button"
							class="btn btn-ghost btn-square h-auto min-h-20 w-12 shrink-0 text-error"
							aria-label="Delete preset {presetName(slot)}"
							title="Delete preset"
							onclick={() => deletePreset(slot)}
						>
							<Delete class="h-5 w-5" aria-hidden="true" />
						</button>
					</div>
				{/each}
			</div>
		{/if}
	</div>
</SettingsCard>
{/if}

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Sliders class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Pacing settings</span>
	{/snippet}

	<div class="label">
		Set hold duration, reps per set and rest between reps.
	</div>
	<PacingSettings />
</SettingsCard>
