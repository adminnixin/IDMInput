import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { compileDictionary } from '../tools/lexicon/compile.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const files = ['data/source/chinese.json', 'data/input/modern.json', 'data/input/reading-overrides.json', 'data/english-demo.json'];
const [rows, modern, overrides, demo] = files.map(file => JSON.parse(fs.readFileSync(path.join(root, file), 'utf8')));
const { binary, report } = compileDictionary([...rows, ...modern.entries], demo.senses, overrides.entries);
fs.mkdirSync(path.join(root, 'build'), { recursive: true });
fs.mkdirSync(path.join(root, '记录'), { recursive: true });
fs.writeFileSync(path.join(root, 'build/dictionary.bin'), binary);
const sha256 = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const manifest = {
  version: '0.1.2-alpha', formatVersion: 2, chinese: report.normalizedRecords,
  indexKeys: report.indexKeys, englishDemo: demo.senses.length, bytes: binary.length, sha256: sha256(binary),
  sources: files.map(file => ({ file, sha256: sha256(fs.readFileSync(path.join(root, file))) })),
  license: 'CC-BY-SA-4.0 (Chinese derivative data and authored modern additions); MIT (jieba frequencies)',
  modifications: ['merge tone-free word/pinyin duplicates while retaining tone/source identities',
    'bounded hot index with complete exact-pinyin overflow', 'Chinese input independent of English gloss',
    'explicit reading frequency overrides; existing frequency scales otherwise retained',
    'stable content-derived lexeme and tonal reading IDs', 'original Alpha English demo senses; not human audited'],
  buildQuality: report, humanSemanticAudit: false
};
fs.writeFileSync(path.join(root, 'data/manifest.json'), JSON.stringify(manifest, null, 2) + '\n');
fs.writeFileSync(path.join(root, '记录/词库构建质量-2026-10-11.json'), JSON.stringify(manifest, null, 2) + '\n');
console.log(JSON.stringify({ entries: report.normalizedRecords, keys: report.indexKeys, bytes: binary.length,
  merged: report.mergedRecords, exactMissing: report.exactMissing, maxBucket: report.maxBucket }));
