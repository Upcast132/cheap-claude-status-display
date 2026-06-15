import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mdnsAnswerFor } from '../src/mdns.js';

test('responde A para el nombre exacto', () => {
  const a = mdnsAnswerFor({ name: 'claude-bridge.local', type: 'A' }, 'claude-bridge.local', '192.168.1.50');
  assert.deepEqual(a, { name: 'claude-bridge.local', type: 'A', ttl: 120, data: '192.168.1.50' });
});

test('ignora otros nombres', () => {
  assert.equal(mdnsAnswerFor({ name: 'otra.local', type: 'A' }, 'claude-bridge.local', '192.168.1.50'), null);
});
