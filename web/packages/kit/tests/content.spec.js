// Elements that hold the page's own content: <ls-panel>, <ls-dialog>, <ls-tooltip> and <ls-field>. What a page
// writes inside one is drawn in the component's content box ([data-part=content]), stays there when the element is
// taken out and put back, and a page adds more later through el.body.
import { expect, test } from '@playwright/test';

const open = (page) => page.goto('/demo/index.html', { waitUntil: 'load' });

// Each wait inside the page is long enough for Svelte to destroy a component taken out, or draw one put in.

test('a panel draws what the page wrote inside it in its content box', async ({ page }) => {
  await open(page);
  await expect(page.locator('#panel h2')).toHaveText('Orders');
  await expect(page.locator('#panel [data-part=content] #kid')).toHaveText('Hold');
  await expect(page.locator('#panel #kid')).toBeVisible();
  // The content is inside the panel's plate, not beside it.
  expect(await page.locator('#kid').evaluate((kid) => !!kid.closest('ls-panel section'))).toBe(true);
});

test('a panel taken out and put back keeps its content, once', async ({ page }) => {
  await open(page);
  const counts = await page.evaluate(async () => {
    const wait = () => new Promise((done) => setTimeout(done, 50));
    const panel = document.getElementById('panel');
    const home = panel.parentNode;
    const count = () => ({ kids: panel.querySelectorAll('#kid').length, boxes: panel.querySelectorAll('[data-part=content]').length, inBox: !!panel.querySelector('[data-part=content] #kid') });
    // Out for long enough that Svelte destroys the component and makes it again.
    panel.remove();
    await wait();
    home.append(panel);
    await wait();
    const later = count();
    // Moved within the same task: Svelte keeps the component.
    home.prepend(panel);
    await wait();
    return { later, moved: count() };
  });
  expect(counts.later).toEqual({ kids: 1, boxes: 1, inBox: true });
  expect(counts.moved).toEqual({ kids: 1, boxes: 1, inBox: true });
});

test('panel.body.append shows what is added, and it survives a remove and re-add', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    const extra = document.createElement('p');
    extra.id = 'extra';
    extra.textContent = 'Added later';
    document.getElementById('panel').body.append(extra);
  });
  await expect(page.locator('#panel [data-part=content] #extra')).toBeVisible();
  const kept = await page.evaluate(async () => {
    const panel = document.getElementById('panel');
    const home = panel.parentNode;
    panel.remove();
    await new Promise((done) => setTimeout(done, 50));
    home.append(panel);
    await new Promise((done) => setTimeout(done, 50));
    return [...panel.querySelector('[data-part=content]').children].map((child) => child.id);
  });
  expect(kept).toEqual(['kid', 'extra']);
});

test('a panel made from script takes content through body before it has drawn', async ({ page }) => {
  await open(page);
  const made = await page.evaluate(async () => {
    const panel = document.createElement('ls-panel');
    panel.heading = 'Made';
    panel.innerHTML = '<p class="first">First</p>';
    document.body.append(panel);
    // Not drawn yet (Svelte draws a microtask later), and body is already there.
    const second = document.createElement('p');
    second.className = 'second';
    panel.body.append(second);
    await new Promise((done) => setTimeout(done, 50));
    const box = panel.querySelector('[data-part=content]');
    return { classes: [...box.children].map((child) => child.className), same: panel.body === box };
  });
  expect(made).toEqual({ classes: ['first', 'second'], same: true });
});

test('a dialog raises pick with the button clicked', async ({ page }) => {
  await open(page);
  await expect(page.locator('#dialog [data-part=content] #question')).toBeVisible();
  const detail = page.locator('#dialog').evaluate((dialog) => new Promise((done) => dialog.addEventListener('pick', (event) => done(event.detail), { once: true })));
  await page.locator('#dialog button', { hasText: 'No' }).click();
  expect(await detail).toEqual({ index: 1, button: 'No' });
});

test('a focused dialog button picks on Enter and keeps the key from the page', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    window.heard = [];
    document.addEventListener('keydown', (event) => window.heard.push(event.key));
    document.getElementById('dialog').addEventListener('pick', (event) => (window.picked = event.detail));
  });
  await page.locator('#dialog button', { hasText: 'Yes' }).focus();
  await page.keyboard.press('Enter');
  expect(await page.evaluate(() => window.picked)).toEqual({ index: 0, button: 'Yes' });
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test('a dialog filled while closed shows its content when it opens, and keeps it through close and open', async ({ page }) => {
  await open(page);
  const seen = await page.evaluate(async () => {
    const wait = () => new Promise((done) => setTimeout(done, 50));
    const dialog = document.createElement('ls-dialog');
    dialog.open = false;
    dialog.inline = true;
    dialog.innerHTML = '<p class="written">Written</p>';
    document.body.append(dialog);
    await wait();
    const closed = dialog.querySelectorAll('[role=dialog]').length;
    const added = document.createElement('p');
    added.className = 'added';
    dialog.body.append(added);
    dialog.open = true;
    await wait();
    const first = [...dialog.querySelector('[data-part=content]').children].map((child) => child.className);
    dialog.open = false;
    await new Promise((done) => setTimeout(done, 300));
    dialog.open = true;
    await wait();
    const again = [...dialog.querySelector('[data-part=content]').children].map((child) => child.className);
    return { closed, first, again, boxes: dialog.querySelectorAll('[data-part=content]').length };
  });
  expect(seen).toEqual({ closed: 0, first: ['written', 'added'], again: ['written', 'added'], boxes: 1 });
});

test('a tooltip shows its text on hover of its content', async ({ page }) => {
  await open(page);
  await expect(page.locator('#tooltip [role=tooltip]')).toHaveCount(0);
  await page.locator('#tooltip [data-part=content] #tip-anchor').hover();
  await expect(page.locator('#tooltip [role=tooltip]')).toContainText('Carried weight over the limit slows you.');
});

test('a field draws its name and holds its control', async ({ page }) => {
  await open(page);
  await expect(page.locator('#field [role=group]')).toHaveAttribute('aria-label', 'Compass');
  await expect(page.locator('#field [data-part=content] ls-toggle [role=switch]')).toHaveCount(1);
});

test('a heading names a panel, a dialog and a tooltip, and no element carries a title attribute', async ({ page }) => {
  await open(page);
  await expect(page.locator('#panel h2')).toHaveText('Orders');
  await expect(page.locator('#dialog h2')).toHaveText('Leave the camp?');
  await page.locator('#tip-anchor').hover();
  await expect(page.locator('#tooltip [role=tooltip]')).toContainText('Burdened');
  // title on an element is the browser's own tooltip, over the whole of it.
  for (const id of ['panel', 'dialog', 'tooltip']) await expect(page.locator(`#${id}`)).not.toHaveAttribute('title');
  expect(await page.locator('#panel').evaluate((panel) => panel.heading)).toBe('Orders');
});

test('a dialog inside a panel answers its own Enter, once', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    const dialog = document.createElement('ls-dialog');
    dialog.id = 'nested';
    dialog.inline = true;
    dialog.buttons = ['Yes', 'No'];
    document.getElementById('panel').body.append(dialog);
    window.heard = [];
    window.picks = [];
    document.addEventListener('keydown', (event) => window.heard.push(event.key));
    dialog.addEventListener('pick', (event) => window.picks.push(event.detail));
  });
  await page.locator('#nested button', { hasText: 'Yes' }).focus();
  await page.keyboard.press('Enter');
  expect(await page.evaluate(() => window.picks)).toEqual([{ index: 0, button: 'Yes' }]);
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test("an element's own rules stay off what is inside it", async ({ page }) => {
  await open(page);
  const seen = await page.evaluate(async () => {
    // A field in a panel's body: its content box is not made the panel's column, so two words sit side by side.
    const field = document.createElement('ls-field');
    field.label = 'Pair';
    field.innerHTML = '<span id="one">One</span> <span id="two">Two</span>';
    document.getElementById('panel').body.append(field);
    // A page's own button in a dialog's body.
    const own = document.createElement('button');
    own.id = 'own';
    own.textContent = 'Mine';
    document.getElementById('dialog').body.append(own);
    await new Promise((done) => setTimeout(done, 50));
    const top = (id) => document.getElementById(id).getBoundingClientRect().top;
    // Every kit host rule that would reach the page's button, focused or not.
    const reaching = [];
    for (const sheet of document.styleSheets) {
      for (const rule of sheet.cssRules) {
        const selector = rule.selectorText;
        if (!selector?.includes('ls-')) continue;
        if (own.matches(selector.replaceAll(':focus-visible', ''))) reaching.push(selector);
      }
    }
    return { sideBySide: top('one') === top('two'), reaching };
  });
  expect(seen).toEqual({ sideBySide: true, reaching: [] });
});

test('a dialog raises select when its lit button changes, and el.selected follows', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    window.selects = [];
    document.getElementById('dialog').addEventListener('select', (event) => window.selects.push(event.detail));
  });
  const dialog = page.locator('#dialog');
  const no = page.locator('#dialog button', { hasText: 'No' });
  const yes = page.locator('#dialog button', { hasText: 'Yes' });
  // Button 0 is lit from the start (Dialog's own), so the pointer on the other is the change.
  await no.hover();
  await expect.poll(() => page.evaluate(() => window.selects)).toEqual([{ index: 1 }]);
  expect(await dialog.evaluate((element) => element.selected)).toBe(1);
  await expect(no).toHaveClass(/\bselected\b/);
  // The page moves it back.
  await dialog.evaluate((element) => (element.selected = 0));
  await expect.poll(() => page.evaluate(() => window.selects)).toEqual([{ index: 1 }, { index: 0 }]);
  await expect(yes).toHaveClass(/\bselected\b/);
});

test('lift="false" and open="false" turn off what is on by default', async ({ page }) => {
  await open(page);
  const seen = await page.evaluate(async () => {
    const wait = () => new Promise((done) => setTimeout(done, 50));
    const flat = document.createElement('ls-panel');
    flat.setAttribute('lift', 'false');
    const lifted = document.createElement('ls-panel');
    lifted.setAttribute('lift', '');
    const shut = document.createElement('ls-dialog');
    shut.setAttribute('open', 'false');
    shut.setAttribute('inline', '');
    document.body.append(flat, lifted, shut);
    await wait();
    const shadow = (panel) => getComputedStyle(panel.querySelector('section')).boxShadow;
    const plain = shadow(document.getElementById('panel'));
    const result = { flat: shadow(flat), lifted: shadow(lifted) === plain, shut: shut.querySelectorAll('[role=dialog]').length };
    shut.setAttribute('open', '');
    await wait();
    result.opened = shut.querySelectorAll('[role=dialog]').length;
    shut.open = false;
    await new Promise((done) => setTimeout(done, 300));
    result.closedByProperty = shut.querySelectorAll('[role=dialog]').length;
    return result;
  });
  expect(seen).toEqual({ flat: 'none', lifted: true, shut: 0, opened: 1, closedByProperty: 0 });
});
