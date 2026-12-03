import { TextDecoder } from 'node:util';

// Independent reader used for build coverage and corrupted-package checks.
export function readDictionary(bin) {
  if (bin.length < 48 || bin.length > 128 * 1024 * 1024) throw new Error('Invalid dictionary size');
  const u32 = at => bin.readUInt32LE(at), version = u32(8), stride = version === 2 ? 40 : 24;
  if (![1, 2].includes(version) || bin.subarray(0, 8).toString() !== `IDMDICT${version}`) throw new Error('Unsupported dictionary');
  const count = u32(12), keyCount = u32(16), refCount = u32(20), senseCount = u32(24);
  const rowAt = u32(28), keyAt = u32(32), refAt = u32(36), senseAt = u32(40), poolAt = u32(44);
  if (rowAt !== 48 || rowAt + count * stride !== keyAt || keyAt + keyCount * 12 !== refAt ||
      refAt + refCount * 4 !== senseAt || senseAt + senseCount * 16 !== poolAt || poolAt >= bin.length)
    throw new Error('Invalid section boundaries');
  const decoder = new TextDecoder('utf-8', { fatal: true }), strings = new Map();
  const str = off => {
    if (strings.has(off)) return strings.get(off);
    const start = poolAt + off, end = bin.indexOf(0, start);
    if (start >= bin.length || end < start) throw new Error('Invalid string offset');
    const value = decoder.decode(bin.subarray(start, end)); strings.set(off, value); return value;
  };
  const list = text => text ? text.split('\x1f') : [];
  const rows = Array.from({ length: count }, (_, i) => {
    const at = rowAt + i * stride;
    return { word: str(u32(at)), pinyin: str(u32(at + 4)), gloss: str(u32(at + 8)),
      full: str(u32(at + 12)), short: str(u32(at + 16)), frequency: u32(at + 20),
      ...(version === 2 ? { lexemeId: str(u32(at + 24)), readingIds: list(str(u32(at + 28))),
        sourceIds: list(str(u32(at + 32))), toneReadings: list(str(u32(at + 36))) } : {}) };
  });
  const refs = Array.from({ length: refCount }, (_, i) => u32(refAt + i * 4));
  if (refs.some(id => id >= count)) throw new Error('Invalid row reference');
  const keys = new Map(); let previous;
  for (let i = 0; i < keyCount; i++) {
    const at = keyAt + i * 12, key = str(u32(at)), start = u32(at + 4), length = u32(at + 8);
    if (start + length > refCount || length > count || (version === 1 && length > 90) ||
        (previous !== undefined && previous >= key)) throw new Error('Invalid index');
    const ids = refs.slice(start, start + length);
    if (ids.slice(90).some(id => rows[id].full !== key) || new Set(ids).size !== ids.length) throw new Error('Invalid overflow');
    keys.set(key, ids); previous = key;
  }
  for (let i = 0; i < senseCount; i++) for (let j = 0; j < 4; j++) str(u32(senseAt + i * 16 + j * 4));
  function lookup(q, raw, exactOnly = false) {
    const out = [], displayed = new Map();
    for (const id of keys.get(q) ?? []) {
      const e = rows[id]; if (exactOnly && e.full !== q) continue;
      if (raw.includes("'")) {
        const parts = raw.split("'"), syllables = e.pinyin.split(' ');
        if (!parts.every((p, i) => i === parts.length - 1 ? syllables[i]?.startsWith(p) : p === syllables[i])) continue;
      }
      const prior = displayed.get(e.word);
      if (prior) {
        for (const field of ['readingIds', 'sourceIds', 'toneReadings'])
          if (e[field]) prior[field] = [...new Set([...prior[field], ...e[field]])];
      } else {
        const candidate = { ...e, consume: raw.length, complete: e.full === q };
        out.push(candidate); displayed.set(e.word, candidate);
      }
    }
    return out;
  }
  function search(input) {
    const raw = input.toLowerCase(), q = raw.replaceAll("'", '');
    if (!/^[a-z']*$/.test(raw) || q.length > 128) return [];
    let out = lookup(q, raw);
    if (!out.length && !raw.includes("'")) for (let n = q.length - 1; n > 0; n--) {
      out = lookup(q.slice(0, n), q.slice(0, n), true);
      if (out.length) return out.map(e => ({ ...e, consume: n, complete: false }));
    }
    return out;
  }
  return { version, rows, keys, search };
}
