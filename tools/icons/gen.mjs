// Generates Lodestar's icon art with the OpenAI Images API. Copied from Romantasy's tools/view-icons, with one
// addition: an icon's "gem" names one of the manifest's "gems", whose words fill {gem}, {glow} and {palette}
// in the template (turquoise when it names none), so a set in one metal can still tell red from blue.
//
//   node tools/icons/gen.mjs <manifest.json> <out-dir> [--theme name] [--only key,key] [--force] [--dry-run]
//                                 [--model gpt-image-2.6-sunburst] [--size 1024x1024] [--quality medium] [--concurrency 3]
//
// The manifest is either the icon set's shape, { "model", "template", "smallHint", "icons": [{ "key",
// "group", "subject", "sizes" }] }, where each prompt is the template with {subject} filled in and the
// small-mark hint appended when the icon's largest size is 36 px or under (an icon whose group or key one of
// the manifest's "styles" names is painted with that style's template and hint instead), or a plain array of
// { "name", "prompt" } for an ad-hoc sheet. --theme names one of the manifest's "themes": the same icons painted with
// that theme's template, each subject's words swapped as its "replace" says (gold to silver, say). Each image is written to <out-dir>/<key>.png as a
// transparent PNG; an existing file is kept unless --force. --dry-run prints the prompts and writes
// nothing. OPENAI_API_KEY must be set.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from 'node:fs';
import { join } from 'node:path';

const args = process.argv.slice(2);
const flags = new Set(['--only', '--model', '--size', '--quality', '--concurrency', '--theme']);
const opt = (name, fallback) => { const i = args.indexOf(name); return i >= 0 ? args[i + 1] : fallback; };
const positional = args.filter((a, i) => !a.startsWith('--') && !(i > 0 && flags.has(args[i - 1])));
const [manifestPath, outDir] = positional;
const only = opt('--only', '') ? new Set(opt('--only').split(',').map(s => s.trim()).filter(Boolean)) : null;
const force = args.includes('--force'), dryRun = args.includes('--dry-run');
const size = opt('--size', '1024x1024');
const quality = opt('--quality', 'medium');
const concurrency = Number(opt('--concurrency', '3'));

if (!manifestPath || !outDir) { console.error('usage: node tools/icons/gen.mjs <manifest.json> <out-dir> [--theme name] [--only key,key] [--force] [--dry-run]'); process.exit(2); }
const manifest = JSON.parse(readFileSync(manifestPath, 'utf8'));
const themeName = opt('--theme', '');
const theme = themeName ? (manifest.themes || {})[themeName] : null;
if (themeName && !theme) { console.error(`no such theme: ${themeName}`); process.exit(2); }
const template = theme ? theme.template : manifest.template;
const subjectOf = icon => Object.entries((theme && theme.replace) || {}).reduce((text, [from, to]) => text.split(from).join(to), icon.subject);
const model = opt('--model', manifest.model || 'gpt-image-2.6-sunburst');

// The style an icon is painted in when it is not the house one: the first of the manifest's "styles" that names
// its group or its key. A style has its own template and small-mark hint (the map markers are flat glyphs).
const styleOf = icon => Object.values(manifest.styles || {}).find(s => (s.groups || []).includes(icon.group) || (s.keys || []).includes(icon.key));

// The template with the icon's subject and its gem's words filled in.
function paint(text, icon) {
    const gem = (manifest.gems || {})[icon.gem || 'turquoise'] || { gem: 'turquoise', glow: 'teal', palette: 'turquoise teal' };
    return text.replace('{subject}', subjectOf(icon)).replace('{gem}', gem.gem).replace('{glow}', gem.glow).replace('{palette}', gem.palette);
}

// One list of { name, prompt } whichever shape the manifest has.
const entries = Array.isArray(manifest)
    ? manifest.map(e => ({ name: e.name, prompt: e.prompt, size: e.size, quality: e.quality }))
    : manifest.icons.map(icon => {
        const style = (!theme && styleOf(icon)) || { template, smallHint: manifest.smallHint };
        return {
            name: icon.key,
            prompt: paint(style.template, icon) + (Math.max(...icon.sizes) <= 36 && style.smallHint ? ' ' + style.smallHint : ''),
            size: icon.size, quality: icon.quality
        };
    });
const chosen = entries.filter(e => !only || only.has(e.name));
if (only) for (const key of only) if (!entries.some(e => e.name === key)) console.error(`no such key: ${key}`);

if (dryRun) {
    for (const e of chosen) console.log(`${e.name}\n  ${e.prompt}\n`);
    console.log(`${chosen.length} prompt(s), nothing generated`);
    process.exit(0);
}
const key = process.env.OPENAI_API_KEY;
if (!key) { console.error('OPENAI_API_KEY is not set'); process.exit(2); }
mkdirSync(outDir, { recursive: true });

async function generate(entry) {
    const file = join(outDir, `${entry.name}.png`);
    if (existsSync(file) && !force) { console.log(`kept    ${entry.name}`); return { name: entry.name, kept: true }; }
    const body = { model, prompt: entry.prompt, n: 1, size: entry.size || size, quality: entry.quality || quality, background: 'transparent', output_format: 'png' };
    const started = Date.now();
    const res = await fetch('https://api.openai.com/v1/images/generations', {
        method: 'POST', headers: { 'Authorization': `Bearer ${key}`, 'Content-Type': 'application/json' }, body: JSON.stringify(body)
    });
    const json = await res.json().catch(() => ({}));
    if (!res.ok || !json.data || !json.data[0] || !json.data[0].b64_json) {
        const message = (json.error && json.error.message) || `${res.status} ${res.statusText}`;
        console.error(`FAILED  ${entry.name}: ${message}`);
        return { name: entry.name, error: message };
    }
    writeFileSync(file, Buffer.from(json.data[0].b64_json, 'base64'));
    console.log(`wrote   ${entry.name} (${((Date.now() - started) / 1000).toFixed(0)} s)`);
    return { name: entry.name, file };
}

const queue = chosen.slice();
const results = [];
await Promise.all(Array.from({ length: Math.max(1, concurrency) }, async () => {
    while (queue.length) results.push(await generate(queue.shift()));
}));
const failed = results.filter(r => r.error);
console.log(`${results.length - failed.length} of ${results.length} ok`);
process.exit(failed.length ? 1 : 0);
