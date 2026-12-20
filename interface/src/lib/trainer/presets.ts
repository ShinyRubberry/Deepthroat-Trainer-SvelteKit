/* Whole-game presets as saved in the device's trainer settings.
 *
 * The device stores each preset as one compact JSON string plus a name, so one
 * settings write saves everything and choosing a preset restores the complete
 * game recipe (style, pace, levels, progression, praise and starting level). */

import type { TrainerSettings, TrainerState } from './types.generated';

export type GamePreset = {
	v: 1;
	m: number; /* play_mode: 0 hold, 1 reps */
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
};

export function buildPreset(settings: TrainerSettings, state: TrainerState): GamePreset {
	const levels: [number, number][] = [];
	for (let i = 1; i <= 10; i++) {
		levels.push([
			Number(settings[`level${i}_mm`] ?? 0),
			Number(settings[`level${i}_max_mm`] ?? 0)
		]);
	}
	return {
		v: 1,
		m: Number(settings.play_mode) === 1 ? 1 : 0,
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
		gl: Math.max(0, Math.min(10, Number(state.goal_level) || 0))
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
		return {
			v: 1,
			m: Number(parsed.m) === 1 ? 1 : 0,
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
			gl: Math.max(0, Math.min(10, Number(parsed.gl) || 0))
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
	return patch as Partial<TrainerSettings>;
}

export function presetSummary(preset: GamePreset): string {
	const mode = preset.m === 1 ? 'Reps' : 'Hold';
	const level = preset.gl > 0 ? `Level ${preset.gl}` : 'Free play';
	const detail =
		preset.m === 1
			? `${preset.rt === 0 ? 'count up' : preset.rt + ' reps'} · rest ${preset.bs === 0 ? 'off' : preset.bs + ' s'}`
			: `hold ${preset.h.toFixed(1)} s`;
	return `${mode} · ${level} · ${detail}${preset.a ? ' · climbs' : ''}`;
}
