<script lang="ts">
	import { page } from '$app/state';
	import { onMount } from 'svelte';
	import {
		trainer,
		type TrainerCommand,
		type TrainerSettings
	} from '$lib/trainer/client.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import NumberStepper from '$lib/components/NumberStepper.svelte';
	import Check from '~icons/tabler/check';
	import Ladder from '~icons/tabler/list-numbers';
	import Sliders from '~icons/tabler/adjustments-horizontal';
	import Sparkles from '~icons/tabler/sparkles';

	const settings = trainer.settings;
	let progression = $derived(page.url.searchParams.get('section') === 'progression');
	let aiSection = $derived(page.url.searchParams.get('section') === 'ai');
	const trainerState = trainer.state;

	/* Live shock numbers for the AI section: first miss (heat 1) and the top of
	 * the ladder (heat 5), clamped by the stored shock caps. */
	const aiCruelty = $derived(Math.max(1, Math.min(5, Number(settings.ai_cruelty) || 2)));
	const aiIntensityCap = $derived(Math.max(0, Number(settings.shock_max_intensity) || 0));
	const aiDurationCapS = $derived(Math.max(0.05, (Number(settings.shock_max_duration_ms) || 0) / 1000));
	const aiFirstShock = $derived({
		pct: Math.min(aiIntensityCap, 5 + aiCruelty),
		seconds: Math.min(aiDurationCapS, (110 + 30 * (aiCruelty - 1)) / 1000)
	});
	const aiTopShock = $derived({
		pct: Math.min(aiIntensityCap, 13 + aiCruelty),
		seconds: Math.min(aiDurationCapS, (230 + 30 * (aiCruelty - 1)) / 1000)
	});

	function command(patch: Partial<TrainerCommand>) {
		return trainer.command(patch);
	}

	function saveSettings(patch: Partial<TrainerSettings>) {
		return trainer.saveSettings(patch);
	}

	const MAX_LEVELS = 10;
	const PRAISE_PICKS = ['GOOD GIRL', 'GOOD BOY', 'GOOD THING'];
	const COLOURS = [
		'#b31832',
		'#c92f49',
		'#d94a63',
		'#c76178',
		'#a9516e',
		'#8a4b62',
		'#b36b64',
		'#cb8a68',
		'#d6a15f',
		'#b7a06b'
	];

	/* The level list is edited here: how many levels the game has, and where each one sits on
	 * the measuring range. Everything the trainer does with the goals comes from this list. */
	function levelsInUse(): number[] {
		const count = Math.max(1, Math.min(MAX_LEVELS, Number(settings.level_count) || 1));
		return Array.from({ length: count }, (_, i) => i + 1);
	}

	function levelValue(level: number, which: 'mm' | 'max_mm'): number {
		return Number(settings[`level${level}_${which}`] ?? 0);
	}

	/* The band rail: 0 to 240 mm across, so both thumbs share one scale. */
	/* ------------------------------------------------------------ the ladder ---
	 * Levels are bands of one width laid end to end from depth 0. Two settings define
	 * the whole ladder: how many levels, and how wide each band is. Changing either
	 * rebuilds the bands immediately; no separate base depth or count of bands. */
	function travelMm(): number {
		return Number(settings.max_depth_mm ?? 150);
	}
	function ladderWidth(): number {
		return Number(settings.ladder_width ?? 20);
	}
	function maxLadderLevels(width = ladderWidth()): number {
		return Math.min(MAX_LEVELS, Math.max(1, Math.floor(travelMm() / Math.max(1, width))));
	}
	function ladderPreview(): string {
		const count = levelsInUse().length;
		const width = ladderWidth();
		const covered = Math.min(travelMm(), count * width);
		return `${count} levels × ${width} mm · 0–${covered} mm of ${travelMm()} mm travel`;
	}
	function buildLadder(count = levelsInUse().length, width = ladderWidth()) {
		const actual = Math.max(1, Math.min(maxLadderLevels(width), count));
		const patch: Record<string, number> = {
			level_count: actual,
			ladder_width: width,
			ladder_base: 0
		};
		for (let i = 0; i < MAX_LEVELS; i++) {
			const on = i < actual;
			patch[`level${i + 1}_mm`] = on ? i * width : 0;
			patch[`level${i + 1}_max_mm`] = on ? Math.min(travelMm(), (i + 1) * width) : 0;
		}
		saveSettings(patch as Partial<TrainerSettings>);
	}
	function setLevelCount(count: number) {
		buildLadder(Math.max(1, Math.min(MAX_LEVELS, count)));
	}
	function setLadderWidth(width: number) {
		const count = Math.min(levelsInUse().length, maxLadderLevels(width));
		buildLadder(count, width);
	}

	/* The ladder is drawn in the units the panel uses, so what is set here is what the ring
	 * shows. Depth 0 is the reference distance, full scale is max_depth_mm. */
	let span = $derived(Math.max(1, Number(settings.max_depth_mm) || 1));

	function barX(value: number): number {
		const mm = Math.max(0, Math.min(span, value));
		return 48 + (mm / span) * 266;
	}

	function barWidth(low: number, high: number): number {
		return Math.max(2, barX(high) - barX(low));
	}

	onMount(() => {
		trainer.loadSettings();
		trainer.loadState();
		return trainer.subscribe();
	});
</script>

<nav class="step-row mx-auto w-full max-w-5xl" aria-label="Game settings">
	<a href="/game" aria-current={!progression && !aiSection ? 'page' : undefined}>Levels &amp; ladder</a>
	<a href="/game?section=progression" aria-current={progression ? 'page' : undefined}>Progression &amp; ending</a>
	<a href="/game?section=ai" aria-current={aiSection ? 'page' : undefined}>AI director</a>
</nav>

{#if !progression && !aiSection}

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Ladder class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Set the level bands</span>
	{/snippet}

	<div class="ladder-layout">
		<div class="flex flex-col gap-4">
			<NumberStepper
				id="count"
				label="Number of levels"
				value={levelsInUse().length}
				min={1}
				max={maxLadderLevels()}
				step={1}
				onchange={setLevelCount}
			>
				<div class="label">Changing either value rebuilds all bands on the device.</div>
			</NumberStepper>

			<NumberStepper
				id="ladderWidth"
				label="Band width (mm)"
				value={ladderWidth()}
				min={5}
				max={60}
				step={1}
				onchange={(value) => setLadderWidth(value)}
			>
				<div class="label">
					Up to {maxLadderLevels()} levels fit at this width.
				</div>
			</NumberStepper>
		</div>

		<div class="ladder-chart min-w-0">
			<div class="mb-3 text-sm font-bold tabular-nums">{ladderPreview()}</div>
			<svg viewBox="0 0 420 {36 + levelsInUse().length * 30}" class="w-full" role="img" aria-label="Level ladder in millimetres">
				<g class="fill-current" font-size="16" opacity="0.8" text-anchor="middle">
					{#each [0, 0.5, 1] as fraction}
						<text x={barX(span * fraction)} y="17">{(span * fraction).toFixed(0)}</text>
					{/each}
				</g>
				<line x1="48" y1="25" x2="314" y2="25" stroke="currentColor" stroke-opacity="0.3" />
				{#each levelsInUse() as level (level)}
					<g transform="translate(0 {32 + (level - 1) * 30})" class="fill-current" font-size="18">
						<text x="2" y="17">L{level}</text>
						<rect
							x={barX(levelValue(level, 'mm'))}
							width={barWidth(levelValue(level, 'mm'), levelValue(level, 'max_mm'))}
							height="18"
							rx="4"
							fill={COLOURS[(level - 1) % COLOURS.length]}
							opacity={trainerState.goal_level === level ? 1 : 0.65}
						/>
						<text x="418" y="17" text-anchor="end">
							{levelValue(level, 'mm').toFixed(0)}–{levelValue(level, 'max_mm').toFixed(0)}
						</text>
					</g>
				{/each}
				{#if trainerState.depth_mm > 0}
					<line x1={barX(trainerState.depth_mm)} x2={barX(trainerState.depth_mm)}
						y1="25" y2={30 + levelsInUse().length * 30}
						stroke="currentColor" stroke-width="2" stroke-dasharray="4 5" />
				{/if}
			</svg>
			<div class="label">
				{trainerState.goal_level ? 'Target level ' + trainerState.goal_level : 'Free play'}
				· Current depth {trainerState.depth_mm.toFixed(0)} mm
				{trainerState.goal_level ? (trainerState.in_zone ? '· In band' : '· Outside band') : ''}
			</div>
		</div>
	</div>
</SettingsCard>
{:else if progression}
<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Sliders class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>How the game progresses</span>
	{/snippet}

	<p class="text-sm opacity-80">Changes apply directly to the device.</p>
	<div class="grid grid-cols-1 gap-x-8 gap-y-3 md:grid-cols-2">
		<fieldset id="order" class="fieldset md:col-span-2">
			<legend class="label">Level order</legend>
			<div class="grid grid-cols-2 gap-3">
				{#each [false, true] as descending (descending)}
					{@const selected = Boolean(settings.level_count_down) === descending}
					<button type="button" class="choice-tile" class:choice-tile-active={selected}
						aria-pressed={selected} onclick={() => saveSettings({ level_count_down: descending })}>
						<span class="flex w-full items-center justify-between gap-1 text-base font-bold">
							{descending ? 'Count down' : 'Climb'}
							{#if selected}<Check class="h-5 w-5 shrink-0" aria-hidden="true" />{/if}
						</span>
						<span class="text-sm opacity-80">
							{descending ? 'Toward level 1' : 'Toward level ' + levelsInUse().length}
						</span>
					</button>
				{/each}
			</div>
		</fieldset>

		<div class="fieldset">
			<label class="label cursor-pointer justify-start" for="advance">
				<input
					id="advance"
					type="checkbox"
					class="toggle toggle-primary mr-3"
					bind:checked={settings.auto_advance}
					onchange={() => saveSettings({ auto_advance: settings.auto_advance })}
				/>
				<span class="text-base">Advance automatically</span>
			</label>
			<div class="label">
				Move on after each hold or set of reps. Completing the last level ends the game.
			</div>
		</div>

		<NumberStepper
			id="stop"
			label="End a run after no reading"
			value={Number(settings.session_stop_s)}
			min={2}
			max={60}
			step={1}
			unit="s"
			onchange={(value) => saveSettings({ session_stop_s: value })}
		>
			<div class="label">No usable distance for this long ends the run and stores its totals.</div>
		</NumberStepper>

		<div class="fieldset md:col-span-2">
			<label class="label" for="praise">Words when a game is finished</label>
			<input
				id="praise"
				type="text"
				maxlength="20"
				class="input input-bordered w-full uppercase"
				bind:value={settings.praise}
				onchange={() => saveSettings({ praise: String(settings.praise) })}
			/>
			<div class="flex flex-wrap gap-2 pt-2">
				{#each PRAISE_PICKS as pick}
					<button
						class="btn"
						class:btn-primary={settings.praise === pick}
						aria-pressed={settings.praise === pick}
						onclick={() => {
							settings.praise = pick;
							saveSettings({ praise: pick });
						}}>{pick}</button
					>
				{/each}
			</div>
			<div class="label">
				Shown by the animation that ends a run. About twelve characters fit the panel.
			</div>
			<button
				class="btn btn-ghost mt-2 w-full"
				onclick={() => command({ fx: 2, fx_count: 10, fx_text: settings.praise })}
			>
				<Sparkles class="mr-2 h-5 w-5" /> Preview the praise on the panel
			</button>
		</div>
	</div>
	<a class="btn btn-primary w-full" href="/trainer">Return to Play</a>
</SettingsCard>
{:else}
<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Sparkles class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>The AI director</span>
	{/snippet}

	<p class="text-sm opacity-80">
		In AI mode the director sets every goal: a level band, a hold time and a deadline. A run
		climbs one level per hit while you are clean; a miss does not step the level back, it
		enters <strong>push</strong> at that level and repeats the failed goal type until you hit
		it. At the top level it rotates four goal types (Climb, Hold, Quick, Deep). The run only
		ends when you stop it. Hits cool heat and vibrate a reward; misses raise heat and shock.
	</p>

	<div class="grid grid-cols-1 gap-x-8 gap-y-3 md:grid-cols-2">
		<NumberStepper
			id="aicruelty"
			label="Cruelty"
			value={Number(settings.ai_cruelty)}
			min={1}
			max={5}
			step={1}
			onchange={(value) => saveSettings({ ai_cruelty: value })}
		>
			<div class="label">
				1 is mostly doable and gentle; 5 aims near the edge of what you have shown this session,
				with tighter deadlines, shorter warnings and a harder hold. Changes apply live, and lowering
				takes effect at once.
			</div>
		</NumberStepper>

		<NumberStepper
			id="aiholdmax"
			label="Longest AI hold"
			value={Number(settings.ai_hold_max_s)}
			min={2}
			max={12}
			step={1}
			unit="s"
			onchange={(value) => saveSettings({ ai_hold_max_s: value })}
		>
			<div class="label">
				The top of the director's hold range. A goal never holds under 2 s and never gives less
				than 4 s of reaction time on top of the hold, so deadlines stay doable.
			</div>
		</NumberStepper>
	</div>

	<div class="label mt-2">
		At cruelty {aiCruelty} a first miss is
		<strong>{aiFirstShock.pct} % / {aiFirstShock.seconds.toFixed(2)} s</strong>; after five misses
		in a row (heat 5) it is <strong>{aiTopShock.pct} % / {aiTopShock.seconds.toFixed(2)} s</strong>,
		always under your {aiIntensityCap} % / {aiDurationCapS.toFixed(1)} s cap in
		<a class="link" href="/shock">Settings → Shock output</a>. Each miss adds 2 % and 30 ms of heat;
		a hit cools heat. Shocks go to collars assigned Pain in the Play wizard, rewards to Pleasure;
		with the output off the director still runs and skips the radio action with a notice.
		Warnings beep before a shock and show the pending amount.
	</div>
	<a class="btn btn-primary w-full" href="/trainer">Return to Play</a>
</SettingsCard>
{/if}
