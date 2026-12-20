<script lang="ts">
	import { trainer } from '$lib/trainer/client.svelte';
	import NumberStepper from './NumberStepper.svelte';

	const settings = trainer.settings;
	const trainerState = trainer.state;

	function saveSettings(patch: Record<string, number | boolean | string>) {
		return trainer.saveSettings(patch);
	}
</script>

<div class="grid grid-cols-1 gap-x-8 gap-y-3 md:grid-cols-2">
	{#if Number(settings.play_mode) === 2}
		<div class="rounded-box bg-base-100 flex items-center p-4 md:col-span-2">
			<div class="label">
				In AI mode the director chooses each goal's hold time between 2 s and {Number(
					settings.ai_hold_max_s
				).toFixed(0)} s, plus the deadline. Speed, hold and cruelty live in Game settings → AI director.
			</div>
		</div>
	{:else}
	<NumberStepper
		id="hold"
		label="Hold time"
		value={Number(settings.hold_seconds)}
		min={0.5}
		max={30}
		step={0.5}
		unit="s"
		onchange={(value) => saveSettings({ hold_seconds: value })}
	>
		<div class="label">
			How long the goal must be held before it counts. In rep mode the same time applies to every
			rep.
		</div>
	</NumberStepper>

	{#if Number(settings.play_mode) === 1}
		<NumberStepper
			id="repstarget"
			label="Reps in a set"
			value={Number(settings.reps_target)}
			min={0}
			max={50}
			step={1}
			onchange={(value) => saveSettings({ reps_target: value })}
		>
			<div class="label">
				{Number(settings.reps_target) === 0
					? '0 counts up without a target.'
					: Number(settings.reps_target) + ' counts down to the end of the set.'}
				A set ends when it is done.
				{trainerState.session_active
					? ' Running: ' + trainerState.rep_count + ' done, ' + trainerState.reps_left + ' to go.'
					: ''}
			</div>
		</NumberStepper>

		<NumberStepper
			id="breakseconds"
			label="Rest between reps"
			value={Number(settings.break_seconds)}
			min={0}
			max={120}
			step={5}
			unit="s"
			onchange={(value) => saveSettings({ break_seconds: value })}
		>
			<div class="label">
				The rest counts down on the panel where the depth number sits, and the depth drops to the
				line below it for the duration. The countdown running out only stops the clock; the reps
				decide when the set is over. 0 turns the break off.
			</div>
		</NumberStepper>

		<NumberStepper
			id="breakdepth"
			label="Out enough to rest"
			value={Number(settings.break_depth_mm)}
			min={0}
			max={60}
			step={1}
			unit="mm"
			onchange={(value) => saveSettings({ break_depth_mm: value })}
		>
			<div class="label">
				A rest begins when the depth comes back to this or shallower, so a break does not have to be
				a full return - useful when the cage does not have the room for one. The next rep can start
				from anywhere past it.
			</div>
		</NumberStepper>
	{:else}
		<div class="rounded-box bg-base-100 flex items-center p-4">
			<div class="label">
				Hold counts every {Number(settings.hold_seconds).toFixed(1)} s spent in the band. Switch to
				Reps to set a rep target, a rest between reps and how far out counts as a rest.
			</div>
		</div>
	{/if}
	{/if}
</div>
