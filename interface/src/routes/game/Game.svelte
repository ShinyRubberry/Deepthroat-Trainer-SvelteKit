<script lang="ts">
	import { onMount } from 'svelte';
	import {
		trainer,
		type TrainerCommand,
		type TrainerSettings
	} from '$lib/trainer/client.svelte';
	import SettingsCard from '$lib/components/SettingsCard.svelte';
	import NumberStepper from '$lib/components/NumberStepper.svelte';
	import Ladder from '~icons/tabler/list-numbers';
	import Sliders from '~icons/tabler/adjustments-horizontal';
	import Sparkles from '~icons/tabler/sparkles';
	import Minus from '~icons/tabler/minus';
	import Plus from '~icons/tabler/plus';

	const settings = trainer.settings;
	const trainerState = trainer.state;

	function command(patch: Partial<TrainerCommand>) {
		return trainer.command(patch);
	}

	function saveSettings(patch: Partial<TrainerSettings>) {
		return trainer.saveSettings(patch);
	}

	const MAX_LEVELS = 10;
	const PRAISE_PICKS = ['GOOD GIRL', 'GOOD BOY', 'GOOD THING'];
	const COLOURS = [
		'#e23b4e',
		'#f0526a',
		'#d46a8a',
		'#b05f86',
		'#8f5f6a',
		'#c79a6b',
		'#e6b36a',
		'#d9a05b',
		'#b9816a',
		'#9c6b7a'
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
		return 40 + (mm / span) * 540;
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

<SettingsCard collapsible={false}>
	{#snippet icon()}
		<Ladder class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Levels &amp; ladder</span>
	{/snippet}

	<div class="ladder-layout">
	<div class="ladder-controls rounded-box bg-base-100 flex flex-col gap-4 p-4">
		<div class="flex flex-col gap-3 sm:flex-row sm:items-center sm:justify-between">
			<div class="min-w-0">
				<div class="text-lg font-bold">Number of levels</div>
				<div class="label">Each level is one depth band. Changing this rebuilds the ladder.</div>
			</div>
			<div class="flex shrink-0 items-center gap-2">
				<button
					type="button"
					class="btn btn-circle btn-lg"
					aria-label="Fewer levels"
					disabled={levelsInUse().length <= 1}
					onclick={() => setLevelCount(levelsInUse().length - 1)}
				>
					<Minus class="h-6 w-6" />
				</button>
				<span id="count" class="w-10 text-center text-3xl font-bold">{levelsInUse().length}</span>
				<button
					type="button"
					class="btn btn-circle btn-lg"
					aria-label="More levels"
					disabled={levelsInUse().length >= maxLadderLevels()}
					onclick={() => setLevelCount(levelsInUse().length + 1)}
				>
					<Plus class="h-6 w-6" />
				</button>
			</div>
		</div>

		<NumberStepper
			id="ladderWidth"
			label="Band width"
			value={ladderWidth()}
			min={5}
			max={60}
			step={1}
			unit="mm"
			onchange={(value) => setLadderWidth(value)}
		>
			<div class="label">
				{ladderPreview()} · up to {maxLadderLevels()} levels fit at this width.
			</div>
		</NumberStepper>
	</div>

	<div class="ladder-chart rounded-box bg-base-100">
		<svg viewBox="0 0 620 {26 + levelsInUse().length * 24}" class="w-full" role="img" aria-label="Level ladder">
			<line x1="40" y1="14" x2="580" y2="14" stroke="currentColor" stroke-opacity="0.3" />
			{#each [0, 0.25, 0.5, 0.75, 1] as f}
				<line
					x1={40 + f * 540}
					y1="10"
					x2={40 + f * 540}
					y2="18"
					stroke="currentColor"
					stroke-opacity="0.3"
				/>
				<text
					x={40 + f * 540}
					y="8"
					text-anchor="middle"
					class="fill-current"
					style="font-size:9px;opacity:0.7">{(span * f).toFixed(0)}</text
				>
			{/each}
			{#if trainerState.depth_mm > 0}
				<line
					x1={barX(trainerState.depth_mm)}
					y1="12"
					x2={barX(trainerState.depth_mm)}
					y2={20 + levelsInUse().length * 24 - 14}
					stroke="var(--color-primary)"
					stroke-width="1"
					stroke-dasharray="3 5"
					stroke-opacity="0.55"
				/>
			{/if}
			{#each levelsInUse() as level (level)}
				<text x="4" y={34 + (level - 1) * 24} class="fill-current" style="font-size:11px">
					L{level}
				</text>
				<rect
					x={barX(levelValue(level, 'mm'))}
					y={22 + (level - 1) * 24}
					width={barWidth(levelValue(level, 'mm'), levelValue(level, 'max_mm'))}
					height="14"
					rx="4"
					fill={COLOURS[(level - 1) % COLOURS.length]}
					opacity={trainerState.goal_level === level ? 1 : 0.5}
				/>
				<text
					x={barX(levelValue(level, 'max_mm')) + 6}
					y={33 + (level - 1) * 24}
					class="fill-current"
					style="font-size:10px;opacity:0.8"
				>
					{levelValue(level, 'mm').toFixed(0)}-{levelValue(level, 'max_mm').toFixed(0)}
				</text>
			{/each}
		</svg>
		<div class="label">
			Millimetres of depth, the same scale as the ring. The bright bar is the level the trainer is
			holding now ({trainerState.goal_level === 0
				? 'none: free play'
				: 'level ' + trainerState.goal_level}). Depth {trainerState.depth_mm.toFixed(0)} mm, at
			{trainerState.level_name}. In band: {trainerState.in_zone ? 'yes' : 'no'}.
		</div>
	</div>
	</div>
</SettingsCard>

<SettingsCard collapsible={true} open={false}>
	{#snippet icon()}
		<Sliders class="mr-2 h-6 w-6 shrink-0" />
	{/snippet}
	{#snippet title()}
		<span>Progression &amp; ending</span>
	{/snippet}

	<div class="grid grid-cols-1 gap-x-8 gap-y-3 md:grid-cols-2">
		<div class="fieldset">
			<label class="label" for="order">Level order</label>
			<select
				id="order"
				class="select select-bordered"
				value={settings.level_count_down ? 1 : 0}
				onchange={(event) =>
					saveSettings({ level_count_down: Number(event.currentTarget.value) === 1 })}
			>
				<option value={0}>Climb: level 1 up to level {levelsInUse().length}</option>
				<option value={1}>Count down: level {levelsInUse().length} back to level 1</option>
			</select>
			<div class="label">
				Which way a run walks through the levels. Counting down starts at the deepest level and
				works back to the easiest, and in rep mode with free play the run starts there too.
			</div>
		</div>

		<div class="fieldset">
			<label class="label cursor-pointer justify-start" for="advance">
				<input
					id="advance"
					type="checkbox"
					class="toggle toggle-primary mr-3"
					bind:checked={settings.auto_advance}
					onchange={() => saveSettings({ auto_advance: settings.auto_advance })}
				/>
				<span class="text-base">Move to the next level by itself</span>
			</label>
			<div class="label">
				Holding: after every completed hold. Reps: after every finished set, so a run is one set per
				level. The last level of the walk ends the run with the praise.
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
</SettingsCard>
