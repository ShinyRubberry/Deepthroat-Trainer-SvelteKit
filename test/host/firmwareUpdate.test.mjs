import { strict as assert } from 'node:assert';
import { test } from 'node:test';
import {
	boardLabel,
	isNewerStableRelease,
	otaAsset,
	updateBlockReason,
	updatePowerWarning
} from '../../interface/src/lib/firmwareUpdate.ts';

const asset = (name) => ({ name, browser_download_url: 'https://example.test/' + name });
const release = (tag_name, assets, extra = {}) => ({ tag_name, assets, ...extra });

test('only newer stable releases are offered', () => {
	assert.equal(isNewerStableRelease(release('v0.59.0', []), '0.58.1'), true);
	assert.equal(isNewerStableRelease(release('0.59.0', []), '0.58.1'), true);
	assert.equal(isNewerStableRelease(release('v0.58.1', []), '0.58.1'), false);
	assert.equal(isNewerStableRelease(release('v0.58.0', []), '0.58.1'), false);
	assert.equal(isNewerStableRelease(release('v0.59.0', [], { prerelease: true }), '0.58.1'), false);
	assert.equal(isNewerStableRelease(release('v0.59.0', [], { draft: true }), '0.58.1'), false);
	assert.equal(isNewerStableRelease(release('v0.59.0', []), '0.59.0'), false);
	assert.equal(isNewerStableRelease(release('not-a-version', []), '0.58.1'), false);
});

test('only the app-only image for the running board is chosen', () => {
	const assets = [
		asset('DTT-Trainer_amoled-132_0-59-0.bin'),
		asset('DTT-Trainer_amoled-132_0-59-0.md5'),
		asset('DTT-Trainer_amoled-132_0-59-0_webflash.bin'),
		asset('DTT-Trainer_amoled-175_0-59-0.bin')
	];
	const r = release('v0.59.0', assets);
	assert.equal(otaAsset(r, 'amoled-132')?.name, 'DTT-Trainer_amoled-132_0-59-0.bin');
	assert.equal(otaAsset(r, 'amoled-175')?.name, 'DTT-Trainer_amoled-175_0-59-0.bin');
	assert.equal(otaAsset(release('v0.59.0', [assets[2]]), 'amoled-132'), undefined);
});

test('a running session or a low known battery blocks the update', () => {
	assert.match(
		updateBlockReason({ session_active: true, battery_known: true, battery_v: 4.0 }) ?? '',
		/Stop the running session/
	);
	assert.match(
		updateBlockReason({ session_active: false, battery_known: true, battery_v: 3.5 }) ?? '',
		/Battery too low \(3\.50 V\)/
	);
	assert.equal(updateBlockReason({ session_active: false, battery_known: true, battery_v: 3.7 }), null);
});

test('board targets read as display names', () => {
	assert.equal(boardLabel('amoled-132'), 'AMOLED 1.32');
	assert.equal(boardLabel('amoled-175'), 'AMOLED 1.75');
	assert.equal(boardLabel('custom'), 'custom');
});

test('an unknown battery only warns, it does not block', () => {
	const state = { session_active: false, battery_known: false, battery_v: 0 };
	assert.equal(updateBlockReason(state), null);
	assert.match(updatePowerWarning(state) ?? '', /USB/);
	assert.equal(updatePowerWarning({ ...state, battery_known: true, battery_v: 3.8 }), null);
});
