import { test } from 'node:test';
import assert from 'node:assert/strict';

test('node --test funciona', () => {
  assert.equal(1 + 1, 2);
});
