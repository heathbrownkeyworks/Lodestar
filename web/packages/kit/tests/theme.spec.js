// lodestarTheme and <ls-theme-select>, on the demo page as a mod's page has them.
import { expect, test } from '@playwright/test';

const open = (page) => page.goto('/demo/index.html', { waitUntil: 'load' });

// A select made after the call, as a page that is given Lodestar's theme before it draws its settings.
const make = (page) =>
  page.evaluate(() => {
    const select = document.createElement('ls-theme-select');
    select.id = 'theme';
    document.body.append(select);
  });

test('lodestarTheme sets the theme, and the scale', async ({ page }) => {
  await open(page);
  expect(await page.evaluate(() => window.lodestarTheme('skyrim'))).toBe(true);
  await expect(page.locator('html')).toHaveAttribute('data-theme', 'skyrim');
  await page.evaluate(() => window.lodestarTheme('skyrim', { scale: 1 }));
  expect(await page.evaluate(() => document.documentElement.style.getPropertyValue('--ls-scale'))).toBe('1');
});

test('a scale that is not a positive number leaves the scale as it was', async ({ page }) => {
  await open(page);
  await page.evaluate(() => window.lodestarTheme('skyrim', { scale: 1.25 }));
  for (const scale of [0, -1, Number.NaN, Number.POSITIVE_INFINITY, '2']) {
    await page.evaluate((scale) => window.lodestarTheme('skyrim', { scale }), scale);
    expect(await page.evaluate(() => document.documentElement.style.getPropertyValue('--ls-scale')), String(scale)).toBe('1.25');
  }
});

test("Lodestar's themes are the kit's: Lodestar, Regal, Obsidian, Frost and OStim", async ({ page }) => {
  await open(page);
  expect(await page.evaluate(() => window.__lodestarKitThemes)).toEqual([
    { id: 'skyrim', label: 'Lodestar' },
    { id: 'regal', label: 'Regal' },
    { id: 'obsidian', label: 'Obsidian' },
    { id: 'frost', label: 'Frost' },
    { id: 'ostim', label: 'OStim' },
  ]);
  for (const id of ['regal', 'obsidian', 'frost', 'ostim']) {
    expect(await page.evaluate((id) => window.lodestarTheme(id, { fromLodestar: true }), id)).toBe(true);
    await expect(page.locator('html')).toHaveAttribute('data-theme', id);
  }
});

test('an unknown theme from Lodestar changes nothing', async ({ page }) => {
  await open(page);
  await page.evaluate(() => window.lodestarTheme('skyrim'));
  expect(await page.evaluate(() => window.lodestarTheme('witcher', { fromLodestar: true }))).toBe(false);
  await expect(page.locator('html')).toHaveAttribute('data-theme', 'skyrim');
});

test('with one theme the select is hidden', async ({ page }) => {
  await open(page);
  await page.evaluate(() => window.__lodestarKitThemes.splice(1));
  await make(page);
  await expect(page.locator('#theme')).toHaveCSS('display', 'none');
});

const two = (page) => page.evaluate(() => window.__lodestarKitThemes.splice(1, Infinity, { id: 'test', label: 'Test' }));

// Counts the select's change events into window.heard.
const count = (page, selector) =>
  page.locator(selector).evaluate((element) => {
    window.heard = [];
    element.addEventListener('change', (event) => window.heard.push(event.detail));
  });

test('with two themes the select lists both and raises change once', async ({ page }) => {
  await open(page);
  await two(page);
  await make(page);
  await expect(page.locator('#theme')).not.toHaveCSS('display', 'none');
  await expect(page.locator('#theme .pips span')).toHaveCount(2);
  await count(page, '#theme');
  await page.locator('#theme [aria-label=Next]').click();
  await expect(page.locator('#theme .value')).toHaveText('Test');
  await expect(page.locator('html')).toHaveAttribute('data-theme', 'test');
  await expect(page.locator('#theme')).toHaveAttribute('value', 'test');
  expect(await page.evaluate(() => window.heard)).toEqual([{ theme: 'test' }]);
});

test('the lock lifts, and the select shows the current theme', async ({ page }) => {
  await open(page);
  await two(page);
  await make(page);
  await page.locator('#theme [aria-label=Next]').click();
  await page.evaluate(() => window.lodestarTheme('skyrim', { fromLodestar: true }));
  await expect(page.locator('#theme .value')).toHaveText('Follows Lodestar');
  await page.evaluate(() => window.lodestarTheme('skyrim', { fromLodestar: false }));
  await expect(page.locator('#theme .value')).toHaveText('Lodestar');
  await expect(page.locator('#theme [aria-label=Next]')).toBeEnabled();
  await expect(page.locator('#theme [role=group]')).toHaveAttribute('tabindex', '0');
});

test('an existing select locks live, and its keys do nothing while locked', async ({ page }) => {
  await open(page);
  await two(page);
  await make(page);
  await count(page, '#theme');
  await page.evaluate(() => window.lodestarTheme('skyrim', { fromLodestar: true }));
  await expect(page.locator('#theme .value')).toHaveText('Follows Lodestar');
  await page.locator('#theme [role=group]').focus();
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowLeft');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
  await expect(page.locator('html')).toHaveAttribute('data-theme', 'skyrim');
});

test('two selects stay in step', async ({ page }) => {
  await open(page);
  await two(page);
  await make(page);
  await page.evaluate(() => {
    const other = document.createElement('ls-theme-select');
    other.id = 'other';
    document.body.append(other);
  });
  await page.locator('#theme [aria-label=Next]').click();
  await expect(page.locator('#other .value')).toHaveText('Test');
  await page.locator('#other [aria-label=Previous]').click();
  await expect(page.locator('#theme .value')).toHaveText('Lodestar');
  await page.locator('#theme [aria-label=Next]').click();
  await page.evaluate(() => window.lodestarTheme('skyrim'));
  await expect(page.locator('#theme .value')).toHaveText('Lodestar');
  await expect(page.locator('#other .value')).toHaveText('Lodestar');
});

test('a theme from Lodestar, given before the select exists, locks it', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    window.__lodestarKitThemes.splice(1, Infinity, { id: 'test', label: 'Test' });
    window.lodestarTheme('skyrim', { fromLodestar: true });
  });
  await make(page);
  await expect(page.locator('#theme .value')).toHaveText('Follows Lodestar');
  await expect(page.locator('#theme [role=group]')).toHaveAttribute('tabindex', '-1');
  await expect(page.locator('#theme [aria-label=Next]')).toBeDisabled();
});
