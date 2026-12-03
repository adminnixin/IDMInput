import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { readDictionary } from './lexicon/inspect.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const datasetPath = process.argv[2] ?? 'tests/quality/development.jsonl';
const outputPath = process.argv[3] ?? '记录/开发诊断评测-2026-10-11.json';
const dataset = fs.readFileSync(path.resolve(root, datasetPath));
const binary = fs.readFileSync(path.join(root, 'build/dictionary.bin'));
const d = readDictionary(binary), hash = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const cases = dataset.toString('utf8').split(/\r?\n/).filter(Boolean).map(line => JSON.parse(line));
const ids = new Set(), categories = {};
const results = cases.map(c => {
  if (!c.id || ids.has(c.id) || !c.category || typeof c.input !== 'string' || !Array.isArray(c.accepted) || !c.accepted.length || typeof c.requireFull !== 'boolean')
    throw new Error(`Invalid quality case: ${c.id}`);
  ids.add(c.id);
  const candidates = d.search(c.input);
  const rank = candidates.findIndex(x => c.accepted.includes(x.word) && (!c.requireFull || x.consume === c.input.length)) + 1;
  const stats = categories[c.category] ??= { cases: 0, top1: 0, top5: 0 };
  stats.cases++; if (rank === 1) stats.top1++; if (rank > 0 && rank <= 5) stats.top5++;
  return { ...c, rank, top5: candidates.slice(0, 5).map(x => ({ word: x.word, consume: x.consume, complete: x.complete })) };
});
const report = { kind: 'development-diagnostic-not-independent-blind-benchmark', generatedAt: new Date().toISOString(),
  evidence: 'JavaScript packed-index simulation; native results reported separately; cases include known defects and authored additions.',
  datasetPath, datasetSha256: hash(dataset), dictionarySha256: hash(binary), categories, results,
  hostCompatibilityVerified: false, independentBlindEvaluation: false };
fs.writeFileSync(path.resolve(root, outputPath), JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify({ outputPath, categories }, null, 2));
