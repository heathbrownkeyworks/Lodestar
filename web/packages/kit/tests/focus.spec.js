// Controls take real DOM focus and handle their own keys, as a mod page that moves focus with Tab or Magelight's
// pad expects. Lodestar's own pages use `selected` instead; the ring is the same.
import { expect, test } from '@playwright/test';

const open = (page) => page.goto('/demo/index.html', { waitUntil: 'load' });

// A listener on the document for every key the controls let through to the page.
const listen = (page) =>
  page.evaluate(() => {
    window.heard = [];
    document.addEventListener('keydown', (event) => window.heard.push(event.key));
  });

test('Tab reaches the first toggle and Space flips it', async ({ page }) => {
  await open(page);
  await page.keyboard.press('Tab');
  expect(await page.evaluate(() => document.activeElement === document.querySelector('#toggle [role=switch]'))).toBe(true);
  await page.evaluate(() => document.getElementById('toggle').addEventListener('change', (event) => (window.detail = event.detail), { once: true }));
  await page.keyboard.press('Space');
  expect(await page.evaluate(() => window.detail)).toEqual({ checked: true });
  // One press is one flip, even where a key also clicks.
  await expect(page.locator('#toggle [role=switch]')).toHaveAttribute('aria-checked', 'true');
  await page.keyboard.press('Enter');
  await expect(page.locator('#toggle [role=switch]')).toHaveAttribute('aria-checked', 'false');
});

test('a toggle keeps its keys from the page', async ({ page }) => {
  await open(page);
  await listen(page);
  await page.locator('#toggle [role=switch]').focus();
  await page.keyboard.press('Space');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test('Tab reaches the slider; arrows move it by step and stay out of the page', async ({ page }) => {
  await open(page);
  await page.locator('#early-over [role=switch]').focus();
  await page.keyboard.press('Tab');
  expect(await page.evaluate(() => document.activeElement === document.querySelector('#slider [role=slider]'))).toBe(true);
  await listen(page);
  await page.keyboard.press('ArrowRight');
  await expect(page.locator('#slider')).toHaveAttribute('value', '41');
  await page.keyboard.press('ArrowLeft');
  await page.keyboard.press('ArrowLeft');
  await expect(page.locator('#slider')).toHaveAttribute('value', '39');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
  await page.keyboard.press('ArrowDown');
  expect(await page.evaluate(() => window.heard)).toEqual(['ArrowDown']);
});

test('a disabled slider is no stop for Tab, and leaves Left and Right to the page', async ({ page }) => {
  await open(page);
  await page.locator('#slider').evaluate((slider) => (slider.disabled = true));
  const range = page.locator('#slider [role=slider]');
  await expect(range).toHaveAttribute('tabindex', '-1');
  await page.locator('#early-over [role=switch]').focus();
  await page.keyboard.press('Tab');
  expect(await page.evaluate(() => !!document.activeElement.closest('#slider'))).toBe(false);
  // Focused by script all the same, its keys are the page's and its value stays.
  await range.focus();
  await listen(page);
  await page.keyboard.press('ArrowRight');
  await page.keyboard.press('ArrowLeft');
  expect(await page.evaluate(() => window.heard)).toEqual(['ArrowRight', 'ArrowLeft']);
  await expect(page.locator('#slider')).toHaveAttribute('value', '40');
  // Enabled again, it is a stop once more.
  await page.locator('#slider').evaluate((slider) => (slider.disabled = false));
  await expect(range).toHaveAttribute('tabindex', '0');
});

test('a focused toggle shows the ring a selected one does', async ({ page }) => {
  await open(page);
  const track = page.locator('#toggle .track');
  const plain = await track.evaluate((el) => getComputedStyle(el).boxShadow);
  await page.keyboard.press('Tab');
  await expect.poll(() => track.evaluate((el) => getComputedStyle(el).boxShadow)).not.toBe(plain);
  // The ring fades in; read it once it has settled.
  await page.waitForTimeout(500);
  const focused = await track.evaluate((el) => getComputedStyle(el).boxShadow);
  const selected = await page.evaluate(async () => {
    const toggle = document.createElement('ls-toggle');
    toggle.selected = true;
    document.body.append(toggle);
    await new Promise((done) => setTimeout(done, 400));
    return getComputedStyle(toggle.querySelector('.track')).boxShadow;
  });
  expect(focused).toBe(selected);
});

test('a focused slider lights its thumb as selected does', async ({ page }) => {
  await open(page);
  const thumb = page.locator('#slider .thumb');
  const plain = await thumb.evaluate((el) => getComputedStyle(el).boxShadow);
  await page.locator('#early-over [role=switch]').focus();
  await page.keyboard.press('Tab');
  await expect.poll(() => thumb.evaluate((el) => getComputedStyle(el).boxShadow)).not.toBe(plain);
});

test('props left out take the inner control defaults', async ({ page }) => {
  await open(page);
  const made = await page.evaluate(async () => {
    const make = (artSize) => {
      const row = document.createElement('ls-row');
      row.label = 'Art';
      row.art = 'gold';
      if (artSize) row.setAttribute('art-size', artSize);
      return row;
    };
    const bare = make();
    const explicit = make('44');
    const other = make('60');
    const slider = document.createElement('ls-slider');
    document.body.append(bare, explicit, other, slider);
    await new Promise((done) => setTimeout(done, 300));
    const width = (row) => row.querySelector('.art .art')?.getBoundingClientRect().width;
    const range = slider.querySelector('[role=slider]');
    return { bare: width(bare), explicit: width(explicit), other: width(other), max: range.getAttribute('aria-valuemax'), now: range.getAttribute('aria-valuenow') };
  });
  // Row's own default art size is 44: the same as saying so, and not the size another value gives.
  expect(made.bare).toBeGreaterThan(0);
  expect(made.bare).toBe(made.explicit);
  expect(made.other).toBeGreaterThan(made.bare);
  // Slider's own range is 0 to 100, at 0.
  expect(made.max).toBe('100');
  expect(made.now).toBe('0');
});
