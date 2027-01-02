import { strict as assert } from 'node:assert';
import { test } from 'node:test';
import {
	boardLabel,
	isNewerStableRelease,
	notesToBlocks,
	otaAsset,
	releaseTitle,
	updateBlockReason,
	updatePowerWarning,
	uploadFileError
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
	assert.equal(isNewerStableRelease(release('v0.59.0-rc.1', []), '0.58.1'), false);
	assert.equal(isNewerStableRelease(release('v0.59.0', []), '0.59.0-rc.1'), true);
	assert.equal(isNewerStableRelease(release('not-a-version', []), '0.58.1'), false);
});

test('only the canonical app-only image for the running board is chosen', () => {
	const assets = [
		asset('DTT-Trainer_amoled-132_0-59-0_debug.bin'),
		asset('DTT-Trainer_amoled-132_0-59-0.bin'),
		asset('DTT-Trainer_amoled-132_0-59-0.md5'),
		asset('DTT-Trainer_amoled-132_0-59-0_webflash.bin'),
		asset('DTT-Trainer_amoled-175_0-59-0.bin')
	];
	const r = release('v0.59.0', assets);
	assert.equal(otaAsset(r, 'amoled-132')?.name, 'DTT-Trainer_amoled-132_0-59-0.bin');
	assert.equal(otaAsset(r, 'amoled-175')?.name, 'DTT-Trainer_amoled-175_0-59-0.bin');
	assert.equal(otaAsset(release('v0.59.0', [assets[3]]), 'amoled-132'), undefined);
});

test('a running session or a low known battery blocks the update', () => {
	assert.match(
		updateBlockReason({ session_active: true, battery_known: true, battery_v: 4.0 }) ?? '',
		/A session is running/
	);
	assert.match(
		updateBlockReason({ session_active: false, battery_known: true, battery_v: 3.5 }) ?? '',
		/Battery is low \(3\.50 V\)/
	);
	assert.equal(updateBlockReason({ session_active: false, battery_known: true, battery_v: 3.7 }), null);
});

test('power warning is board-specific: only 1.75 warns about unknown battery', () => {
	assert.equal(updatePowerWarning('amoled-175'), 'Battery level cannot be read on AMOLED 1.75 — keep USB power connected until the update finishes.');
	assert.equal(updatePowerWarning('amoled-132'), null);
});

test('board labels read as display names', () => {
	assert.equal(boardLabel('amoled-132'), 'AMOLED 1.32');
	assert.equal(boardLabel('amoled-175'), 'AMOLED 1.75');
	assert.equal(boardLabel('custom'), 'custom');
});

test('release notes parse to safe text blocks without markdown markers', () => {
	const blocks = notesToBlocks('## Fixes\n\n- Fixed **TLS** bundle in `http`.\n- Second item\n\nPlain summary.');
	assert.deepEqual(blocks, [
		{ type: 'heading', text: 'Fixes' },
		{ type: 'list', items: ['Fixed TLS bundle in http.', 'Second item'] },
		{ type: 'text', text: 'Plain summary.' }
	]);
	assert.deepEqual(notesToBlocks(''), []);
});

test('releaseTitle hides duplicate tag names', () => {
	assert.equal(releaseTitle(release('v0.59.1', [], { name: 'v0.59.1' })), 'v0.59.1');
	assert.equal(releaseTitle(release('v0.59.1', [], { name: 'Stability fixes' })), 'Stability fixes');
});

test('manual upload rejects webflash and wrong-board images with clear copy', () => {
	assert.equal(uploadFileError('DTT-Trainer_amoled-132_0-59-1.bin', 'amoled-132'), null);
	assert.match(uploadFileError('DTT-Trainer_amoled-132_0-59-1_webflash.bin', 'amoled-132') ?? '', /_webflash\.bin/);
	assert.match(uploadFileError('DTT-Trainer_amoled-175_0-59-1.bin', 'amoled-132') ?? '', /AMOLED 1\.32/);
	assert.match(uploadFileError('firmware', 'amoled-132') ?? '', /\.bin/);
});
