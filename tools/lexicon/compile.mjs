import crypto from 'node:crypto';

const hash = text => crypto.createHash('sha256').update(text).digest('hex');
const compare = (a, b) => a < b ? -1 : a > b ? 1 : 0;
const join = values => [...values].sort(compare).join('\x1f');
const validText = text => typeof text === 'string' && !/[\x00-\x1f\ud800-\udfff]/u.test(text);

// Format 2 keeps the 48-byte header; rows grow from 24 to 40 bytes.
// The first 90 references are the hot list. Remaining references MUST be exact.
export function compileDictionary(sourceRows, senses = [], readingOverrides = []) {
  const identities = new Map();
  const stableId = (kind, text) => {
    const id = kind + ':' + hash(`idm:${kind}:v1\0${text}`).slice(0, 24);
    if (identities.has(id) && identities.get(id) !== text) throw new Error('Stable ID collision');
    identities.set(id, text); return id;
  };
  const groups = new Map(), sourceIds = new Set();
  for (const e of sourceRows) {
    if (!validText(e.id) || !e.id || sourceIds.has(e.id) || !validText(e.w) || !e.w ||
        typeof e.p !== 'string' || !/^[a-z]+(?: [a-z]+)*$/.test(e.p) ||
        !Number.isFinite(e.f) || e.f < 0 || (e.en !== undefined && !validText(e.en)) ||
        (e.tone !== undefined && !validText(e.tone))) throw new Error(`Invalid lexicon row: ${e.id}`);
    sourceIds.add(e.id);
    const key = e.w + '\0' + e.p;
    let g = groups.get(key);
    if (!g) groups.set(key, g = { w: e.w, p: e.p, f: e.f, ids: new Set(), tones: new Set(), glosses: new Set() });
    g.f = Math.max(g.f, e.f); g.ids.add(e.id); g.tones.add(e.tone || e.p);
    if (e.en?.trim()) g.glosses.add(e.en.trim());
  }
  const appliedOverrides = [];
  for (const override of readingOverrides) {
    const g = groups.get(override.word + '\0' + override.pinyin);
    if (!g || !Number.isFinite(override.maxFrequency) || override.maxFrequency < 0 || !override.reason || !override.source)
      throw new Error(`Invalid reading override: ${override.word}/${override.pinyin}`);
    const previous = g.f; g.f = Math.min(g.f, override.maxFrequency);
    appliedOverrides.push({ ...override, previousFrequency: previous, effectiveFrequency: g.f });
  }
  const entries = [...groups.values()].map(e => ({ ...e, full: e.p.replaceAll(' ', ''),
    short: e.p.split(' ').map(s => s[0]).join(''), id: [...e.ids].sort(compare)[0],
    lexemeId: stableId('lexeme', e.w), readingIds: [...e.tones].map(t => stableId('reading', e.w + '\0' + t)) }));
  entries.sort((a, b) => b.f - a.f || a.w.length - b.w.length || compare(a.id, b.id));
  const buckets = new Map(), caps = new Map(), exact = new Map();
  function add(key, id, base) {
    let b = buckets.get(key); if (!b) buckets.set(key, b = new Map());
    const score = base + Math.min(3000, entries[id].f / 4);
    if ((b.get(id) ?? -1) < score) b.set(id, score);
  }
  entries.forEach((e, id) => {
    add(e.full, id, 10000); add(e.short, id, 6500);
    if (!exact.has(e.full)) exact.set(e.full, []); exact.get(e.full).push(id);
    for (const [kind, key, base] of [['f', e.full, 5000], ['s', e.short, 4000]]) {
      for (let n = 1; n <= key.length; n++) {
        const q = key.slice(0, n), k = kind + ':' + q, count = caps.get(k) ?? 0;
        if (count < 160) { add(q, id, base); caps.set(k, count + 1); }
      }
    }
  });
  const pool = [Buffer.from([0])], offsets = new Map([['', 0]]); let poolSize = 1;
  function str(text) {
    if (offsets.has(text)) return offsets.get(text);
    const pos = poolSize, bytes = Buffer.from(text + '\0'); pool.push(bytes);
    poolSize += bytes.length; offsets.set(text, pos); return pos;
  }
  const rowBytes = Buffer.alloc(entries.length * 40);
  entries.forEach((e, i) => [str(e.w), str(e.p), str([...e.glosses].sort(compare).join('; ').slice(0, 600)),
    str(e.full), str(e.short), Math.round(Math.min(e.f, 0xffffffff)), str(e.lexemeId),
    str(join(e.readingIds)), str(join(e.ids)), str(join(e.tones))]
    .forEach((value, j) => rowBytes.writeUInt32LE(value, i * 40 + j * 4)));
  const keys = [...buckets.keys()].sort(compare), refs = [], keyBytes = Buffer.alloc(keys.length * 12);
  let exactMissing = 0, exactOverflow = 0, maxBucket = 0;
  keys.forEach((key, i) => {
    const ranked = [...buckets.get(key)].sort((a, b) => b[1] - a[1] || entries[a[0]].w.length - entries[b[0]].w.length || a[0] - b[0]);
    const ids = ranked.slice(0, 90).map(x => x[0]), kept = new Set(ids);
    for (const id of exact.get(key) ?? []) if (!kept.has(id)) { ids.push(id); kept.add(id); exactOverflow++; }
    for (const id of exact.get(key) ?? []) if (!kept.has(id)) exactMissing++;
    maxBucket = Math.max(maxBucket, ids.length);
    keyBytes.writeUInt32LE(str(key), i * 12); keyBytes.writeUInt32LE(refs.length, i * 12 + 4);
    keyBytes.writeUInt32LE(ids.length, i * 12 + 8); for (const id of ids) refs.push(id);
  });
  const refBytes = Buffer.alloc(refs.length * 4); refs.forEach((id, i) => refBytes.writeUInt32LE(id, i * 4));
  const englishBytes = Buffer.alloc(senses.length * 16);
  senses.forEach((s, i) => {
    if (![s.word, s.pinyin, s.text, s.hint].every(validText)) throw new Error('Invalid English sense');
    [str(s.word), str(s.pinyin), str(s.text), str(s.hint)].forEach((v, j) => englishBytes.writeUInt32LE(v, i * 16 + j * 4));
  });
  const header = Buffer.alloc(48); header.write('IDMDICT2');
  [2, entries.length, keys.length, refs.length, senses.length].forEach((n, i) => header.writeUInt32LE(n, 8 + i * 4));
  const sections = [rowBytes, keyBytes, refBytes, englishBytes, Buffer.concat(pool)]; let offset = 48;
  sections.forEach((s, i) => { header.writeUInt32LE(offset, 28 + i * 4); offset += s.length; });
  if (offset > 128 * 1024 * 1024 || exactMissing) throw new Error('Dictionary budget/coverage failure');
  return { binary: Buffer.concat([header, ...sections]), entries, report: {
    sourceRecords: sourceRows.length, normalizedRecords: entries.length, mergedRecords: sourceRows.length - entries.length,
    uniqueWords: new Set(entries.map(e => e.w)).size, emptyGlossRecords: entries.filter(e => !e.glosses.size).length,
    indexKeys: keys.length, references: refs.length, hotLimit: 90, prefixBuildLimit: 160,
    exactOverflow, exactMissing, maxBucket, appliedOverrides,
    frequencyCalibration: 'Existing scores retained except explicit reading overrides; cross-source calibration pending.'
  } };
}
