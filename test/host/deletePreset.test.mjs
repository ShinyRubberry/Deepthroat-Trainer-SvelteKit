import { strict as assert } from 'node:assert';
import { test } from 'node:test';
import { deletePresetPatch } from '../../interface/src/lib/trainer/presets.ts';

const settings = (count) => ({
	game_preset_count: count,
	game_preset1_name: 'A',
	game_preset1_data: 'a',
	game_preset2_name: 'B',
	game_preset2_data: 'b',
	game_preset3_name: 'C',
	game_preset3_data: 'c',
	game_preset4_name: '',
	game_preset4_data: ''
});

test('deleting a middle preset compacts the remaining slots', () => {
	const patch = deletePresetPatch(settings(3), 1, 4);
	assert.equal(patch.game_preset_count, 2);
	assert.equal(patch.game_preset2_name, 'C');
	assert.equal(patch.game_preset2_data, 'c');
	assert.equal(patch.game_preset3_name, '');
	assert.equal(patch.game_preset3_data, '');
});

test('deleting the last preset clears its slot', () => {
	const patch = deletePresetPatch(settings(2), 1, 4);
	assert.equal(patch.game_preset_count, 1);
	assert.equal(patch.game_preset2_name, '');
	assert.equal(patch.game_preset2_data, '');
	assert.equal(patch.game_preset1_name, undefined);
});

test('an out-of-range slot is ignored', () => {
	assert.deepEqual(deletePresetPatch(settings(2), 2, 4), {});
	assert.deepEqual(deletePresetPatch(settings(0), 0, 4), {});
});
