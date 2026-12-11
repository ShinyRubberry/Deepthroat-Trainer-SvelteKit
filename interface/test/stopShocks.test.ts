import { strict as assert } from 'node:assert';
import { test } from 'node:test';
import { stopShocks } from '../src/lib/stopShocks.ts';

test('rejects an HTTP error instead of reporting a stop', async () => {
	const request = async () => new Response(null, { status: 401 });
	await assert.rejects(stopShocks({}, request as typeof fetch), /401/);
});

test('sends a stop request and accepts success', async () => {
	const request = async (url: string | URL | Request, options?: RequestInit) => {
		assert.equal(url, '/rest/shock/stop');
		assert.equal(options?.method, 'POST');
		return new Response(null, { status: 200 });
	};
	await stopShocks({}, request as typeof fetch);
});
