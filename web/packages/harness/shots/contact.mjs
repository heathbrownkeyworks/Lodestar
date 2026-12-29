// Contact sheets of the screenshots npm run shots took: one picture for each menu with every scenario side by
// side, into shots/out/contact/<engine>-<menu>-<size>.png. For looking over many at once; look at the full
// picture for anything that seems off.   node shots/contact.mjs [engine] [size] [menu]
import { chromium } from '@playwright/test';
import { existsSync, mkdirSync, readdirSync, writeFileSync } from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';

const out = fileURLToPath(new URL('./out/', import.meta.url));
const [engine = 'chromium', size = '1080', only] = process.argv.slice(2);
const from = `${out}${engine}/`;
mkdirSync(`${out}contact`, { recursive: true });

const browser = await chromium.launch();
const page = await browser.newPage({ viewport: { width: 1960, height: 600 } });
for (const menu of readdirSync(from)) {
  if (menu.startsWith('foundation') || (only && only !== menu) || !existsSync(`${from}${menu}`)) continue;
  const shots = readdirSync(`${from}${menu}`).filter((name) => name.endsWith(`-${size}.png`));
  if (!shots.length) continue;
  const cells = shots
    .map((name) => `<figure><img src="${pathToFileURL(`${from}${menu}/${name}`)}"><figcaption>${menu} / ${name.replace(`-${size}.png`, '')}</figcaption></figure>`)
    .join('');
  const html = `<style>body{margin:0;padding:8px;background:#333;font:14px sans-serif;color:#fff;display:flex;flex-wrap:wrap}
    figure{margin:4px;width:${size === 'wide' ? 960 : 640}px}img{display:block;width:100%}figcaption{padding:3px 0}</style>${cells}`;
  writeFileSync(`${out}contact/_page.html`, html);
  await page.goto(String(pathToFileURL(`${out}contact/_page.html`)));
  await page.screenshot({ path: `${out}contact/${engine}-${menu}-${size}.png`, fullPage: true });
}
await browser.close();
