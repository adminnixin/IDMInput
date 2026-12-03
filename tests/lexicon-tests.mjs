import assert from 'node:assert/strict';
import { test } from 'node:test';
import { compileDictionary } from '../tools/lexicon/compile.mjs';
import { readDictionary } from '../tools/lexicon/inspect.mjs';

const row = (id, w, p, f = 25, extra = {}) => ({ id, w, p, f, ...extra });
test('Chinese without English is reachable; tonal senses merge without losing IDs', () => {
  const { binary, report } = compileDictionary([
    row('a', '好吃', 'hao chi', 100, { tone: 'hao3 chi1', en: 'tasty' }),
    row('b', '好吃', 'hao chi', 100, { tone: 'hao4 chi1', en: 'fond of eating' }),
    row('c', '小程序', 'xiao cheng xu')
  ]);
  const d = readDictionary(binary), c = d.search('hc')[0];
  assert.equal(report.mergedRecords, 1); assert.equal(c.word, '好吃');
  assert.deepEqual(c.sourceIds, ['a', 'b']); assert.equal(c.readingIds.length, 2);
  assert.equal(d.search('xiaochengxu')[0].gloss, '');
});
test('every exact row is reachable beyond 90; hot completion remains bounded', () => {
  const source = Array.from({ length: 130 }, (_, i) => row(`s:${i}`, `词${i}`, 'shi', 200 - i));
  for (let i = 0; i < 200; i++) source.push(row(`t:${i}`, `长词${i}`, 'shi jie', 100));
  const { binary } = compileDictionary(source), d = readDictionary(binary);
  assert.equal(d.search('shi').filter(c => c.complete).length, 130);
  assert.equal(d.search('s').length, 90);
  assert(d.search('shi').some(c => c.word === '词129'));
  assert(d.search('shix').some(c => c.word === '词129' && c.consume === 3));
});
test('identity and binary are deterministic under source reorder; different readings stay distinct', () => {
  const source = [row('a', '见', 'jian', 100), row('b', '见', 'xian', 25), row('c', '见', 'jian', 10)];
  const a = compileDictionary(source), b = compileDictionary([...source].reverse());
  assert.deepEqual(a.binary, b.binary);
  const d = readDictionary(a.binary), j = d.search('jian')[0], x = d.search('xian')[0];
  assert.equal(j.lexemeId, x.lexemeId); assert.notEqual(j.readingIds[0], x.readingIds[0]);
});
test('apostrophe honors syllable boundaries and fallback retains the raw consumption range', () => {
  const d = readDictionary(compileDictionary([row('a', '西安', 'xi an'), row('b', '先', 'xian')]).binary);
  assert.deepEqual(d.search("xi'an").map(c => c.word), ['西安']);
  assert(d.search("xi'an").every(c => c.consume === 5));
  assert.deepEqual(d.search('xian123'), []);
});
test('reading overrides keep rare pronunciation reachable without inheriting dominant frequency', () => {
  const source = [row('a', '见', 'xian', 10000), row('b', '先', 'xian', 5000)];
  const { binary } = compileDictionary(source, [], [{ word: '见', pinyin: 'xian', maxFrequency: 25, reason: 'rare', source: 'review' }]);
  const candidates = readDictionary(binary).search('xian');
  assert.equal(candidates[0].word, '先'); assert(candidates.some(c => c.word === '见'));
});
test('invalid source identities, controls and frequencies fail the build', () => {
  for (const source of [[row('a', '字', 'zi', NaN)], [row('a', '字', 'zi'), row('a', '词', 'ci')],
    [row('a', '字\0坏', 'zi')], [row('a', '字', 'zi1')]]) assert.throws(() => compileDictionary(source));
});
test('corrupt reference, version, bounds and non-exact overflow are rejected', () => {
  const source = Array.from({ length: 100 }, (_, i) => row(`s:${i}`, `词${i}`, 'shi'));
  source.push(row('z', '界', 'jie'));
  const { binary } = compileDictionary(source);
  for (const mutate of [b => b.writeUInt32LE(99, 8), b => b.writeUInt32LE(0xffffffff, 44),
    b => b.writeUInt32LE(10000, b.readUInt32LE(36))]) {
    const bad = Buffer.from(binary); mutate(bad); assert.throws(() => readDictionary(bad));
  }
  const bad = Buffer.from(binary), d = readDictionary(binary), other = d.rows.findIndex(e => e.word === '界');
  const keyAt = bad.readUInt32LE(32), refAt = bad.readUInt32LE(36), poolAt = bad.readUInt32LE(44);
  for (let i = 0; i < bad.readUInt32LE(16); i++) {
    const at = keyAt + i * 12, start = poolAt + bad.readUInt32LE(at);
    if (bad.toString('utf8', start, bad.indexOf(0, start)) === 'shi') {
      bad.writeUInt32LE(other, refAt + (bad.readUInt32LE(at + 4) + 99) * 4); break;
    }
  }
  assert.throws(() => readDictionary(bad));
});
