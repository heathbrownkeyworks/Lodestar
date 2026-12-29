// Paints a paper map over its guide (tools/paper-map/guide.py) with the OpenAI Images API's edit call: the guide
// goes in as the reference picture, so the coast, the water and the hold borders stay where the game has them.
//
//   node tools/paper-map/paint.mjs <guide.png> <out-dir> [--only style,style] [--size 2048x2048] [--quality high]
//                                  [--force] [--dry-run]
//
// tools/paper-map/styles.json holds the brief every style shares and each style's own words. Each picture is
// written to <out-dir>/<style>.png; an existing file is kept unless --force. OPENAI_API_KEY must be set.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const args = process.argv.slice(2);
const flags = new Set(['--only', '--size', '--quality']);
const opt = (name, fallback) => { const i = args.indexOf(name); return i >= 0 ? args[i + 1] : fallback; };
const [guidePath, outDir] = args.filter((a, i) => !a.startsWith('--') && !(i > 0 && flags.has(args[i - 1])));
if (!guidePath || !outDir) { console.error('usage: node tools/paper-map/paint.mjs <guide.png> <out-dir> [--only style,style] [--force] [--dry-run]'); process.exit(2); }
const only = opt('--only', '') ? new Set(opt('--only').split(',')) : null;
const force = args.includes('--force'), dryRun = args.includes('--dry-run');
const size = opt('--size', '2048x2048'), quality = opt('--quality', 'high');

const sheet = JSON.parse(readFileSync(join(dirname(fileURLToPath(import.meta.url)), 'styles.json'), 'utf8'));
const chosen = Object.entries(sheet.styles).filter(([name]) => !only || only.has(name))
    .map(([name, s]) => ({ name, prompt: sheet.brief.replace(/\{(\w+)\}/g, (_, k) => s[k]) }));

if (dryRun) {
    for (const e of chosen) console.log(`${e.name}\n${e.prompt}\n`);
    process.exit(0);
}
const key = process.env.OPENAI_API_KEY;
if (!key) { console.error('OPENAI_API_KEY is not set'); process.exit(2); }
mkdirSync(outDir, { recursive: true });
const guide = new Blob([readFileSync(guidePath)], { type: 'image/png' });

async function paint(entry) {
    const file = join(outDir, `${entry.name}.png`);
    if (existsSync(file) && !force) { console.log(`kept    ${entry.name}`); return true; }
    const form = new FormData();
    form.append('model', sheet.model);
    form.append('prompt', entry.prompt);
    form.append('image[]', guide, 'guide.png');
    form.append('size', size);
    form.append('quality', quality);
    form.append('output_format', 'png');
    const started = Date.now();
    const res = await fetch('https://api.openai.com/v1/images/edits', { method: 'POST', headers: { 'Authorization': `Bearer ${key}` }, body: form });
    const json = await res.json().catch(() => ({}));
    if (!res.ok || !json.data?.[0]?.b64_json) {
        console.error(`FAILED  ${entry.name}: ${json.error?.message || `${res.status} ${res.statusText}`}`);
        return false;
    }
    writeFileSync(file, Buffer.from(json.data[0].b64_json, 'base64'));
    console.log(`wrote   ${entry.name} (${((Date.now() - started) / 1000).toFixed(0)} s)${json.usage ? ' ' + JSON.stringify(json.usage) : ''}`);
    return true;
}

const results = await Promise.all(chosen.map(paint));
process.exit(results.every(Boolean) ? 0 : 1);
