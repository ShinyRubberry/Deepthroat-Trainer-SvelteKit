/* Whole-game presets as saved in the device's trainer settings.
 *
 * The device stores each preset as one compact JSON string plus a name, so one
 * settings write saves everything and choosing a preset restores the complete
 * game recipe (style, pace, levels, progression, praise and starting level). */

import type { TrainerSettings, TrainerState } from './types.generated';

export type GamePreset = {
	v: 1;
	m: number; /* play_mode: 0 hold, 1 reps, 2 AI director */
	h: number; /* hold_seconds */
	a: boolean; /* auto_advance */
	d: boolean; /* level_count_down */
	rt: number; /* reps_target */
	bs: number; /* break_seconds */
	bd: number; /* break_depth_mm */
	ss: number; /* session_stop_s */
	p: string; /* praise */
	lc: number; /* level_count */
	l: [number, number][]; /* [level_mm, level_max_mm] for all 10 slots */
	gl: number; /* starting goal_level, 0 = free play */
	r: [number, number][]; /* Pain & Pleasure roles: [remote<<2|channel, role] */
};

export function buildPreset(settings: TrainerSettings, state: TrainerState): GamePreset {
	const levels: [number, number][] = [];
	for (let i = 1; i <= 10; i++) {
		levels.push([
			Number(settings[`level${i}_mm`] ?? 0),
			Number(settings[`level${i}_max_mm`] ?? 0)
		]);
	}
	const roles: [number, number][] = [];
	const roleCount = Math.max(0, Math.min(16, Number(settings.game_shock_role_count) || 0));
	for (let i = 1; i <= roleCount; i++) {
		roles.push([
			Number(settings[`game_shock_role${i}_key`] ?? 0),
			Number(settings[`game_shock_role${i}_role`] ?? 0)
		]);
	}
	return {
		v: 1,
		m: Number(settings.play_mode) === 1 ? 1 : Number(settings.play_mode) === 2 ? 2 : 0,
		h: Number(settings.hold_seconds),
		a: !!settings.auto_advance,
		d: !!settings.level_count_down,
		rt: Number(settings.reps_target),
		bs: Number(settings.break_seconds),
		bd: Number(settings.break_depth_mm),
		ss: Number(settings.session_stop_s),
		p: String(settings.praise ?? ''),
		lc: Math.max(1, Math.min(10, Number(settings.level_count) || 1)),
		l: levels,
		gl: Math.max(0, Math.min(10, Number(state.goal_level) || 0)),
		r: roles
	};
}

export function encodePreset(preset: GamePreset): string {
	return JSON.stringify(preset);
}

export function decodePreset(raw: string): GamePreset | null {
	if (!raw) return null;
	try {
		const parsed = JSON.parse(raw) as Partial<GamePreset>;
		if (!parsed || typeof parsed !== 'object' || !Array.isArray(parsed.l) || parsed.l.length !== 10) {
			return null;
		}
		const levels: [number, number][] = parsed.l.map((pair) => [
			Number(Array.isArray(pair) ? pair[0] : 0) || 0,
			Number(Array.isArray(pair) ? pair[1] : 0) || 0
		]);
		const rawRoles = Array.isArray(parsed.r) ? parsed.r : [];
		const roles: [number, number][] = rawRoles
			.filter((pair) => Array.isArray(pair))
			.map((pair) => [
				Math.max(0, Math.min(262143, Number(pair[0]) || 0)),
				Math.max(0, Math.min(3, Number(pair[1]) || 0))
			] as [number, number])
			.filter((pair) => pair[1] > 0)
			.slice(0, 16);
		return {
			v: 1,
			m: Number(parsed.m) === 1 ? 1 : Number(parsed.m) === 2 ? 2 : 0,
			h: Number(parsed.h) || 3,
			a: !!parsed.a,
			d: !!parsed.d,
			rt: Number(parsed.rt) || 0,
			bs: Number(parsed.bs) || 0,
			bd: Number(parsed.bd) || 0,
			ss: Number(parsed.ss) || 8,
			p: String(parsed.p ?? ''),
			lc: Math.max(1, Math.min(10, Number(parsed.lc) || 1)),
			l: levels,
			gl: Math.max(0, Math.min(10, Number(parsed.gl) || 0)),
			r: roles
		};
	} catch {
		return null;
	}
}

export function presetSettingsPatch(preset: GamePreset): Partial<TrainerSettings> {
	const patch: Record<string, number | boolean | string> = {
		play_mode: preset.m,
		hold_seconds: preset.h,
		auto_advance: preset.a,
		level_count_down: preset.d,
		reps_target: preset.rt,
		break_seconds: preset.bs,
		break_depth_mm: preset.bd,
		session_stop_s: preset.ss,
		praise: preset.p,
		level_count: preset.lc
	};
	for (let i = 0; i < 10; i++) {
		patch[`level${i + 1}_mm`] = preset.l[i][0];
		patch[`level${i + 1}_max_mm`] = preset.l[i][1];
	}
	const roles = Array.isArray(preset.r) ? preset.r.slice(0, 16) : [];
	patch.game_shock_role_count = roles.length;
	for (let i = 0; i < 16; i++) {
		patch[`game_shock_role${i + 1}_key`] = roles[i]?.[0] ?? 0;
		patch[`game_shock_role${i + 1}_role`] = roles[i]?.[1] ?? 0;
	}
	return patch as Partial<TrainerSettings>;
}

export function presetSummary(preset: GamePreset): string {
	const mode = preset.m === 2 ? 'AI director' : preset.m === 1 ? 'Reps' : 'Hold';
	const level = preset.m === 2 ? 'auto level' : preset.gl > 0 ? `Level ${preset.gl}` : 'Free play';
	const detail =
		preset.m === 2
			? 'AI goals and deadlines'
			: preset.m === 1
				? `${preset.rt === 0 ? 'count up' : preset.rt + ' reps'} · rest ${preset.bs === 0 ? 'off' : preset.bs + ' s'}`
				: `hold ${preset.h.toFixed(1)} s`;
	return `${mode} · ${level} · ${detail}${preset.a && preset.m !== 2 ? ' · climbs' : ''}`;
}

/* Remove one saved game preset and compact the slots above it, so the count and
 * the slot list stay contiguous. */
export function deletePresetPatch(
	settings: TrainerSettings,
	slot: number,
	slots: number
): Partial<TrainerSettings> {
	const count = Math.max(0, Math.min(slots, Number(settings.game_preset_count) || 0));
	if (slot < 0 || slot >= count) return {};
	const patch: Record<string, string | number> = {};
	for (let i = slot; i < count - 1; i++) {
		patch[`game_preset${i + 1}_name`] = String(settings[`game_preset${i + 2}_name`] ?? '');
		patch[`game_preset${i + 1}_data`] = String(settings[`game_preset${i + 2}_data`] ?? '');
	}
	patch[`game_preset${count}_name`] = '';
	patch[`game_preset${count}_data`] = '';
	patch.game_preset_count = count - 1;
	return patch as Partial<TrainerSettings>;
}
