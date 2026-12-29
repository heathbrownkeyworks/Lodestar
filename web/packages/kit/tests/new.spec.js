// The controls Horde needs that Lodestar's own pages had not: a segmented choice, a toast, a chip, pips and a
// ring gauge, each on the demo page as another mod's page has them.
import { expect, test } from '@playwright/test';

const open = (page) => page.goto('/demo/index.html', { waitUntil: 'load' });

// A listener on the document for every key the controls let through to the page.
const listen = (page) =>
  page.evaluate(() => {
    window.heard = [];
    document.addEventListener('keydown', (event) => window.heard.push(event.key));
  });

// The next event of a name on an element, as its detail. The listener is on before this returns, so a key pressed
// after it is heard; the function it returns waits for the event.
const next = async (page, selector, name) => {
  await page.locator(selector).evaluate((element, name) => {
    window.nextEvent = new Promise((done) => element.addEventListener(name, (event) => done(event.detail), { once: true }));
  }, name);
  return () => page.evaluate(() => window.nextEvent);
};

test('every new tag is defined and draws', async ({ page }) => {
  await open(page);
  const tags = ['ls-segmented', 'ls-chip', 'ls-pips', 'ls-ring-gauge'];
  const defined = await page.evaluate((all) => [...all, 'ls-toast'].filter((tag) => !customElements.get(tag)), tags);
  expect(defined).toEqual([]);
  for (const tag of tags) {
    const box = await page.locator(tag).first().boundingBox();
    expect(box?.height, tag).toBeGreaterThan(0);
  }
});

test('a segmented choice shows every option and raises change on a click', async ({ page }) => {
  await open(page);
  await expect(page.locator('#segmented [role=radio]')).toHaveText(['Close', 'Normal', 'Far']);
  await expect(page.locator('#segmented [role=radio][aria-checked=true]')).toHaveText('Normal');
  const clicked = await next(page, '#segmented', 'change');
  await page.locator('#segmented [role=radio]', { hasText: 'Far' }).click();
  expect(await clicked()).toEqual({ value: 'far' });
  await expect(page.locator('#segmented')).toHaveAttribute('value', 'far');
  await expect(page.locator('#segmented [role=radio][aria-checked=true]')).toHaveText('Far');
});

test('a segmented choice steps on ArrowRight while focused, which the page does not hear', async ({ page }) => {
  await open(page);
  await listen(page);
  await page.locator('#segmented [role=radiogroup]').focus();
  const stepped = await next(page, '#segmented', 'change');
  await page.keyboard.press('ArrowRight');
  expect(await stepped()).toEqual({ value: 'far' });
  expect(await page.locator('#segmented').evaluate((element) => element.value)).toBe('far');
  // At the last option it stays, and the key is still its own.
  await page.keyboard.press('ArrowRight');
  expect(await page.locator('#segmented').evaluate((element) => element.value)).toBe('far');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
  // Up and Down are the page's.
  await page.keyboard.press('ArrowDown');
  expect(await page.evaluate(() => window.heard)).toEqual(['ArrowDown']);
});

test('a segmented choice is one stop for Tab, and shows the ring while focused', async ({ page }) => {
  await open(page);
  const group = page.locator('#segmented [role=radiogroup]');
  const plain = await group.evaluate((element) => getComputedStyle(element).boxShadow);
  // A button of the page's just before it, to Tab from.
  await page.locator('#segmented').evaluate((element) => {
    const before = document.createElement('button');
    before.id = 'before';
    element.before(before);
  });
  await page.locator('#before').focus();
  await page.keyboard.press('Tab');
  await expect(group).toBeFocused();
  await expect.poll(() => group.evaluate((element) => getComputedStyle(element).boxShadow)).not.toBe(plain);
  await page.keyboard.press('Tab');
  expect(await page.evaluate(() => !!document.activeElement.closest('#segmented'))).toBe(false);
});

test('a toast is shown at the foot of the page, then goes after its duration and raises close', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    window.closes = [];
    const toast = document.createElement('ls-toast');
    toast.id = 'toast';
    toast.text = 'Lydia will wait here.';
    toast.tone = 'gain';
    toast.duration = 600;
    toast.addEventListener('close', (event) => window.closes.push(event.detail));
    document.body.append(toast);
  });
  const shown = page.locator('#toast .toast');
  await expect(shown).toBeVisible();
  await expect(shown).toHaveText('Lydia will wait here.');
  // Over the middle of the page's foot.
  const box = await shown.boundingBox();
  const view = page.viewportSize();
  expect(Math.abs(box.x + box.width / 2 - view.width / 2)).toBeLessThan(2);
  expect(box.y).toBeGreaterThan(view.height / 2);
  await expect(page.locator('#toast .toast')).toHaveCount(0, { timeout: 3000 });
  expect(await page.evaluate(() => window.closes)).toEqual([{}]);
  expect(await page.locator('#toast').evaluate((element) => element.open)).toBe(false);
  // Opened again, it shows again.
  await page.locator('#toast').evaluate((element) => (element.open = true));
  await expect(page.locator('#toast .toast')).toBeVisible();
});

test('a toast that closed by itself stays closed when it is taken out and put back', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    const toast = document.createElement('ls-toast');
    toast.id = 'toast';
    toast.text = 'Lydia will wait here.';
    toast.duration = 300;
    document.body.append(toast);
  });
  await expect(page.locator('#toast .toast')).toBeVisible();
  await expect(page.locator('#toast .toast')).toHaveCount(0, { timeout: 3000 });
  const again = await page.locator('#toast').evaluate(async (toast) => {
    const tick = () => new Promise((done) => setTimeout(done, 50));
    toast.remove();
    await tick();
    const detached = toast.open;
    document.body.append(toast);
    await tick();
    return { detached, open: toast.open };
  });
  expect(again).toEqual({ detached: false, open: false });
  await expect(page.locator('#toast')).toHaveAttribute('open', 'false');
  await expect(page.locator('#toast .toast')).toHaveCount(0);
});

test('pips draw one dot for each of max, value of them lit', async ({ page }) => {
  await open(page);
  await expect(page.locator('#pips .pip')).toHaveCount(5);
  await expect(page.locator('#pips .pip.lit')).toHaveCount(2);
  await page.locator('#pips').evaluate((element) => (element.value = 4));
  await expect(page.locator('#pips .pip.lit')).toHaveCount(4);
});

test('a ring gauge draws an arc of value over max', async ({ page }) => {
  await open(page);
  const arc = page.locator('#ring .arc');
  const read = () =>
    arc.evaluate((element) => {
      const whole = 2 * Math.PI * Number(element.getAttribute('r'));
      return Number(element.getAttribute('stroke-dashoffset')) / whole;
    });
  expect(await read()).toBeCloseTo(0.75, 3);
  await expect(page.locator('#ring .text')).toHaveText('25');
  await expect(page.locator('#ring .label')).toHaveText('Health');
  await page.locator('#ring').evaluate((element) => (element.value = 100));
  await expect.poll(read).toBeCloseTo(0, 3);
});

test('a chip draws its label', async ({ page }) => {
  await open(page);
  await expect(page.locator('#chip .label')).toHaveText('Augmented Flames');
});
