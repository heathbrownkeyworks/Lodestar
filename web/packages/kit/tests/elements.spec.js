// The kit's first elements on its demo page, loaded as another mod's page loads them: <ls-toggle>, <ls-slider>
// and <ls-row>. These are the checks the test mod ran in the game (docs/design/09-shared-controls.md), plus a
// property set before the kit loads and a page whose broad rules reach inside the controls.
import { expect, test } from '@playwright/test';
import { readFileSync } from 'node:fs';

// Every tag the kit defines, read from its one script: each wrapper it imports names its tag.
const source = (name) => readFileSync(new URL(`../src/${name}`, import.meta.url), 'utf8');
const allTags = [...source('elements.js').matchAll(/import '\.\/(\w+\.ce\.svelte)'/g)].map(
  ([, file]) => source(file).match(/tag: '(ls-[a-z-]+)'/)[1],
);

// The demo, measured only once the window has loaded: before then the fonts and the kit's stylesheet may not be
// in, and what is drawn is not yet its size.
const open = (page, query = '') => page.goto(`/demo/index.html${query}`, { waitUntil: 'load' });

// What a toggle shows: on or off, read from its switch.
const isOn = (page, id) => page.locator(`#${id} [role=switch]`).getAttribute('aria-checked');

test('the kit defines its tags', async ({ page }) => {
  await open(page);
  const defined = await page.evaluate(() => ['ls-toggle', 'ls-slider', 'ls-row'].map((tag) => !!customElements.get(tag)));
  expect(defined).toEqual([true, true, true]);
});

test('a toggle draws its groove, in the theme', async ({ page }) => {
  await open(page);
  const track = await page.locator('#toggle .track').boundingBox();
  expect(track.width).toBeGreaterThan(0);
  expect(track.height).toBeGreaterThan(0);
  expect(await page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue('--ls-ink').trim())).toBe('#ffffff');
  // The theme's colours reach the word: ink when on, mute when off.
  await expect(page.locator('#on .word')).toHaveCSS('color', 'rgb(255, 255, 255)');
  await expect(page.locator('#toggle .word')).toHaveCSS('color', 'rgb(174, 174, 174)');
});

test('an attribute or a property sets a toggle', async ({ page }) => {
  await open(page);
  expect(await isOn(page, 'on')).toBe('true');
  expect(await isOn(page, 'toggle')).toBe('false');
  await page.locator('#toggle').evaluate((toggle) => (toggle.checked = true));
  expect(await isOn(page, 'toggle')).toBe('true');
  await expect(page.locator('#toggle')).toHaveAttribute('checked', '');
});

test('a click raises change and the value reflects', async ({ page }) => {
  await open(page);
  const detail = page.locator('#toggle').evaluate((toggle) => new Promise((done) => toggle.addEventListener('change', (event) => done(event.detail), { once: true })));
  await page.locator('#toggle [role=switch]').click();
  expect(await detail).toEqual({ checked: true });
  await expect(page.locator('#toggle')).toHaveAttribute('checked', '');
  expect(await page.locator('#toggle').evaluate((toggle) => toggle.checked)).toBe(true);
  // flip() is the page's own keys' way to the same.
  await page.locator('#toggle').evaluate((toggle) => toggle.flip());
  await expect(page.locator('#toggle')).not.toHaveAttribute('checked');
});

test('a slider fills to its value and nudge moves it a step', async ({ page }) => {
  await open(page);
  const fill = page.locator('#slider .fill');
  expect(await fill.evaluate((element) => element.style.width)).toBe('40%');
  const detail = await page.locator('#slider').evaluate((slider) => {
    const changed = new Promise((done) => slider.addEventListener('change', (event) => done(event.detail), { once: true }));
    slider.nudge(1);
    return changed;
  });
  expect(detail).toEqual({ value: 41 });
  expect(await fill.evaluate((element) => element.style.width)).toBe('41%');
  await expect(page.locator('#slider')).toHaveAttribute('value', '41');
});

test('a row has height and its name', async ({ page }) => {
  await open(page);
  const row = await page.locator('#row').boundingBox();
  expect(row.height).toBeGreaterThan(0);
  await expect(page.locator('#row .label')).toHaveText('Iron Sword');
  await expect(page.locator('#row .sub')).toHaveText('One-handed');
});

test('an element made from script draws, and survives being taken out and put back', async ({ page }) => {
  await open(page);
  const drawn = await page.evaluate(async () => {
    const tick = () => new Promise((done) => setTimeout(done, 50));
    const measure = (toggle) => {
      const box = toggle.querySelector('.track')?.getBoundingClientRect();
      return { switches: toggle.querySelectorAll('[role=switch]').length, width: box?.width ?? 0 };
    };
    const toggle = document.createElement('ls-toggle');
    toggle.label = 'Made from script';
    toggle.checked = true;
    document.body.append(toggle);
    await tick();
    const first = measure(toggle);
    toggle.remove();
    await tick();
    document.body.append(toggle);
    await tick();
    return { first, again: measure(toggle), on: toggle.querySelector('[role=switch]')?.getAttribute('aria-checked') };
  });
  expect(drawn.first.switches).toBe(1);
  expect(drawn.first.width).toBeGreaterThan(0);
  expect(drawn.again).toEqual(drawn.first);
  expect(drawn.on).toBe('true');
});

test('the kit brings its font and its art', async ({ page, request }) => {
  await open(page);
  const jost = await page.evaluate(async () => {
    await document.fonts.ready;
    return document.fonts.check('16px Jost') && [...document.fonts].some((face) => face.family.replace(/["']/g, '') === 'Jost' && face.status === 'loaded');
  });
  expect(jost).toBe(true);
  expect((await request.get('/dist/lodestar-kit/icons/corner.png')).status()).toBe(200);
  expect((await request.get('/dist/lodestar-kit-art/icons/gold.png')).status()).toBe(200);
  // Jost is inlined in the stylesheet, so its licence goes beside it.
  const licence = await request.get('/dist/lodestar-kit/OFL-1.1.txt');
  expect(licence.status()).toBe(200);
  expect(await licence.text()).toContain('SIL OPEN FONT LICENSE');
});

test('a property set before the kit loads is applied once it does', async ({ page }) => {
  await open(page);
  expect(await isOn(page, 'early')).toBe('true');
  // Over an attribute that says otherwise, the property is the later word.
  expect(await isOn(page, 'early-over')).toBe('false');
  // And the element's own property no longer stands in front of the kit's: setting it still reaches the switch.
  await page.locator('#early-over').evaluate((toggle) => (toggle.checked = true));
  expect(await isOn(page, 'early-over')).toBe('true');
});

test("a page's broad rules leave a toggle its shape", async ({ page }) => {
  await open(page);
  const plain = await page.locator('#toggle .track').boundingBox();
  await open(page, '?hostile');
  expect(await page.evaluate(() => [...document.styleSheets].some((sheet) => sheet.href?.endsWith('/hostile.css')))).toBe(true);
  const hostile = await page.locator('#toggle .track').boundingBox();
  expect(Math.abs(hostile.width - plain.width)).toBeLessThanOrEqual(1);
  expect(Math.abs(hostile.height - plain.height)).toBeLessThanOrEqual(1);
});

test('every tag, hidden, is drawn as none', async ({ page }) => {
  await open(page);
  expect(allTags.length).toBe(28);
  const shown = await page.evaluate(async (tags) => {
    const made = tags.map((tag) => {
      const element = document.createElement(tag);
      element.hidden = true;
      document.body.append(element);
      return element;
    });
    await new Promise((done) => setTimeout(done, 50));
    const left = made.filter((element) => getComputedStyle(element).display !== 'none').map((element) => element.localName);
    for (const element of made) element.remove();
    return left;
  }, allTags);
  expect(shown).toEqual([]);
});

test('every tag has a display of its own', async ({ page }) => {
  await open(page);
  const inline = await page.evaluate(
    (tags) =>
      tags.filter((tag) => {
        const element = document.createElement(tag);
        document.body.append(element);
        const display = getComputedStyle(element).display;
        element.remove();
        return display === 'inline';
      }),
    allTags,
  );
  expect(inline).toEqual([]);
});
