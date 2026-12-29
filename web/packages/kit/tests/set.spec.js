// The rest of the first set: buttons, choices, a text entry, titles, tabs, lists, scrolling text, rules, empty
// states, meters, tags, hints, key caps and icons, each on the demo page as another mod's page has them.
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

const tags = ['ls-button', 'ls-choice', 'ls-title', 'ls-tab-bar', 'ls-list', 'ls-scroll-area', 'ls-rule', 'ls-empty', 'ls-meter', 'ls-tag', 'ls-hint-bar', 'ls-hint', 'ls-key-cap', 'ls-icon'];

test('every tag of the set is defined and draws', async ({ page }) => {
  await open(page);
  const defined = await page.evaluate((all) => [...all, 'ls-text-entry'].filter((tag) => !customElements.get(tag)), tags);
  expect(defined).toEqual([]);
  for (const tag of tags) {
    const box = await page.locator(tag).first().boundingBox();
    expect(box?.height, tag).toBeGreaterThan(0);
  }
  // A text entry takes the keys as it comes, so the demo has none: it is made here, measured and taken away.
  const height = await page.evaluate(async () => {
    const entry = document.createElement('ls-text-entry');
    entry.label = 'Name';
    document.body.append(entry);
    await new Promise((done) => setTimeout(done, 50));
    const height = entry.getBoundingClientRect().height;
    entry.remove();
    return height;
  });
  expect(height).toBeGreaterThan(0);
});

test('a button raises pick on a click, and on Enter while focused, which the page does not hear', async ({ page }) => {
  await open(page);
  const clicked = await next(page, '#button', 'pick');
  await page.locator('#button button').click();
  expect(await clicked()).toEqual({});
  await listen(page);
  await page.evaluate(() => {
    window.picks = 0;
    document.getElementById('button').addEventListener('pick', () => window.picks++);
  });
  await page.locator('#button button').focus();
  await page.keyboard.press('Enter');
  await page.keyboard.press('Space');
  expect(await page.evaluate(() => window.picks)).toBe(2);
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test('a choice steps on ArrowRight and raises change with the value', async ({ page }) => {
  await open(page);
  await listen(page);
  const changed = await next(page, '#choice', 'change');
  await page.locator('#choice [role=group]').focus();
  await page.keyboard.press('ArrowRight');
  expect(await changed()).toEqual({ value: 'High' });
  await expect(page.locator('#choice')).toHaveAttribute('value', 'High');
  await expect(page.locator('#choice .value')).toHaveText('High');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
  // Up and Down are the page's.
  await page.keyboard.press('ArrowDown');
  expect(await page.evaluate(() => window.heard)).toEqual(['ArrowDown']);
});

test('a choice is one stop for Tab', async ({ page }) => {
  await open(page);
  await page.locator('#choice [role=group]').focus();
  await page.keyboard.press('Tab');
  expect(await page.evaluate(() => !!document.activeElement.closest('#choice'))).toBe(false);
});

test('a tab bar raises select on a click and on ArrowRight', async ({ page }) => {
  await open(page);
  const clicked = await next(page, '#tabs', 'select');
  await page.locator('#tabs [role=tab]', { hasText: 'Magic' }).click();
  expect(await clicked()).toEqual({ id: 'magic' });
  await expect(page.locator('#tabs [role=tab]', { hasText: 'Magic' })).toHaveAttribute('aria-selected', 'true');
  // WebKit does not focus a button that is clicked: the page's pad or Tab does.
  await page.locator('#tabs [role=tab]', { hasText: 'Magic' }).focus();
  await listen(page);
  const stepped = await next(page, '#tabs', 'select');
  await page.keyboard.press('ArrowRight');
  expect(await stepped()).toEqual({ id: 'items' });
  expect(await page.locator('#tabs').evaluate((tabs) => tabs.selected)).toBe('items');
  // The keys follow the chosen tab.
  expect(await page.evaluate(() => document.activeElement.textContent.trim())).toContain('Items');
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test('a list of 30 shows its first row; ArrowDown raises select and stays out of the page; Enter picks', async ({ page }) => {
  await open(page);
  await expect(page.locator('#list [role=option]').first().locator('.label')).toHaveText('Amulet of Mara');
  await listen(page);
  await page.locator('#list [role=listbox]').focus();
  const moved = await next(page, '#list', 'select');
  await page.keyboard.press('ArrowDown');
  expect(await moved()).toEqual({ index: 1, item: { label: 'Iron Sword', sub: 'One-handed' } });
  expect(await page.locator('#list').evaluate((list) => list.selected)).toBe(1);
  const picked = await next(page, '#list', 'pick');
  await page.keyboard.press('Enter');
  expect(await picked()).toEqual({ index: 1, item: { label: 'Iron Sword', sub: 'One-handed' } });
  expect(await page.evaluate(() => window.heard)).toEqual([]);
});

test('a list keeps its chosen row when it is taken out and put back', async ({ page }) => {
  await open(page);
  const list = page.locator('#list');
  await list.evaluate((element) => {
    element.act('down');
    element.act('down');
  });
  await expect(page.locator('#list [role=option][aria-selected=true] .label')).toHaveText(await page.locator('#list [role=option]').nth(2).locator('.label').textContent());
  const kept = await list.evaluate(async (element) => {
    const tick = () => new Promise((done) => setTimeout(done, 50));
    const parent = element.parentNode;
    const next = element.nextSibling;
    element.remove();
    await tick();
    const detached = element.selected;
    parent.insertBefore(element, next);
    await tick();
    return { detached, again: element.selected };
  });
  expect(kept).toEqual({ detached: 2, again: 2 });
  await expect(list).toHaveAttribute('selected', '2');
  await expect(page.locator('#list [role=option][aria-selected=true]')).toHaveCount(1);
  expect(await page.locator('#list [role=option]').nth(2).getAttribute('aria-selected')).toBe('true');
});

test('a filterable list narrows to the rows that hold what is typed after /', async ({ page }) => {
  await open(page);
  const list = page.locator('#list');
  await list.evaluate((element) => (element.filterable = true));
  await expect(page.locator('#list [role=search]')).toHaveCount(1);
  await page.locator('#list [role=listbox]').focus();
  await page.keyboard.type('/am');
  const labels = page.locator('#list [role=option] .label');
  await expect.poll(() => labels.allTextContents()).toEqual(['Amulet of Mara', 'Hammer of Ysgramor', 'Amber', 'Ram horn', 'Flame atronach']);
  // Enter ends the typing. The indexes stay the page's: the second row shown is items[3], the third items[10].
  await page.keyboard.press('Enter');
  const moved = await next(page, '#list', 'select');
  await page.keyboard.press('ArrowDown');
  expect(await moved()).toEqual({ index: 3, item: { label: 'Hammer of Ysgramor', sub: 'Two-handed' } });
  await page.keyboard.press('ArrowDown');
  await expect.poll(() => list.evaluate((element) => element.selected)).toBe(10);
  // Escape is the page's: it clears the filter with clearFilter().
  expect(await list.evaluate((element) => element.clearFilter())).toBe(true);
  await expect.poll(() => labels.first().textContent()).toBe('Amulet of Mara');
});

test('a list without its filter leaves / and letters to the page', async ({ page }) => {
  await open(page);
  await listen(page);
  await page.locator('#list [role=listbox]').focus();
  await page.keyboard.type('/a');
  expect(await page.evaluate(() => window.heard)).toEqual(['/', 'a']);
  await expect(page.locator('#list [role=search]')).toHaveCount(0);
});

test('a hint bar with no keys prints the game keys: E for accept', async ({ page }) => {
  await open(page);
  await expect(page.locator('#hint-bar .hint').first().locator('.kb')).toHaveText('E');
  await expect(page.locator('#hint-bar .hint').nth(1).locator('.kb')).toHaveText('Tab');
  // Its own keys, where the page gives them.
  await page.locator('#hint-bar').evaluate((bar) => (bar.keys = { accept: ['Enter'] }));
  await expect(page.locator('#hint-bar .hint').first().locator('.kb')).toHaveText('Enter');
  await expect(page.locator('#hint-bar .hint').nth(1).locator('.kb')).toHaveText('Tab');
});

test('a live hint in a bar raises pick when clicked', async ({ page }) => {
  await open(page);
  await expect(page.locator('#hint-bar button')).toHaveCount(1);
  const picked = await next(page, '#hint-bar', 'pick');
  await page.locator('#hint-bar button').click();
  expect(await picked()).toEqual({ index: 1, hint: { action: 'cancel', label: 'Back', live: true } });
});

test('a lone hint prints the key of its action, or the keys it is given', async ({ page }) => {
  await open(page);
  await expect(page.locator('#hint .kb')).toHaveText('E');
  await page.locator('#hint').evaluate((hint) => (hint.keys = ['F5']));
  await expect(page.locator('#hint .kb')).toHaveText('F5');
});

test('a text entry raises input with its value, and no input or select event without one reaches the page', async ({ page }) => {
  await open(page);
  await listen(page);
  await page.evaluate(() => {
    // Listeners on the element itself and on the page: each hears only the kit's events.
    window.inputs = [];
    window.pageInputs = [];
    window.selects = [];
    document.addEventListener('input', (event) => window.pageInputs.push(event.detail ?? 'native'));
    document.addEventListener('select', (event) => window.selects.push(event.detail ?? 'native'));
    const entry = document.createElement('ls-text-entry');
    entry.id = 'entry';
    entry.label = 'Name';
    entry.addEventListener('input', (event) => window.inputs.push(event.detail ?? 'native'));
    entry.addEventListener('select', (event) => window.selects.push(event.detail ?? 'native'));
    document.body.append(entry);
  });
  await expect(page.locator('#entry input')).toBeFocused();
  await page.keyboard.type('Ulf');
  const typed = [{ value: 'U' }, { value: 'Ul' }, { value: 'Ulf' }];
  expect(await page.evaluate(() => window.inputs)).toEqual(typed);
  expect(await page.evaluate(() => window.pageInputs)).toEqual(typed);
  // The field's own select, as its text is selected, stops at the field.
  await page.evaluate(async () => {
    document.querySelector('#entry input').select();
    await new Promise((done) => setTimeout(done, 50));
  });
  expect(await page.evaluate(() => window.selects)).toEqual([]);
  expect(await page.locator('#entry').evaluate((entry) => entry.value)).toBe('Ulf');
  // Its letters are its own; Enter is the page's, to say it is done.
  await page.keyboard.press('Enter');
  expect(await page.evaluate(() => window.heard)).toEqual(['Enter']);
});

test('a text entry keeps what was typed when it is taken out and put back', async ({ page }) => {
  await open(page);
  await page.evaluate(() => {
    const entry = document.createElement('ls-text-entry');
    entry.id = 'entry';
    document.body.append(entry);
  });
  await expect(page.locator('#entry input')).toBeFocused();
  await page.keyboard.type('hello');
  const kept = await page.locator('#entry').evaluate(async (entry) => {
    const tick = () => new Promise((done) => setTimeout(done, 50));
    entry.remove();
    await tick();
    const detached = entry.value;
    document.body.append(entry);
    await tick();
    return { detached, again: entry.value, field: entry.querySelector('input').value };
  });
  expect(kept).toEqual({ detached: 'hello', again: 'hello', field: 'hello' });
});

test('an empty state draws its words, and holds the page\'s button only when it has one', async ({ page }) => {
  await open(page);
  await expect(page.locator('#empty .title')).toHaveText('Nothing carried.');
  await expect(page.locator('#empty [data-part=content]')).toHaveCount(0);
  await page.locator('#empty').evaluate((empty) => {
    const button = document.createElement('ls-button');
    button.id = 'empty-button';
    button.label = 'Go to market';
    empty.body.append(button);
  });
  await expect(page.locator('#empty [data-part=content] #empty-button button')).toBeVisible();
  expect(await page.locator('#empty').evaluate((empty) => empty.hasAttribute('title'))).toBe(false);
});

test('a scroll area holds the page\'s text and scrolls it a step', async ({ page }) => {
  await open(page);
  await expect(page.locator('#scroll [data-part=content] p').first()).toBeVisible();
  const moved = await page.locator('#scroll').evaluate((area) => ({ scrolls: area.scrolls(), moved: area.scroll(1) }));
  expect(moved).toEqual({ scrolls: true, moved: true });
});

test('a meter, a tag, a key cap, an icon and a title draw what they are given', async ({ page }) => {
  await open(page);
  await expect(page.locator('#meter [role=meter]')).toHaveAttribute('aria-valuenow', '40');
  await expect(page.locator('#tag .label')).toHaveText('Stolen');
  await expect(page.locator('#key-cap')).toHaveText('E');
  expect((await page.locator('#icon svg').boundingBox()).width).toBeGreaterThan(0);
  await expect(page.locator('#title h1')).toHaveText('Inventory');
});

test("the set's host rules stay off a page's own button", async ({ page }) => {
  await open(page);
  const reaching = await page.evaluate(async () => {
    const own = document.createElement('button');
    document.getElementById('empty').body.append(own);
    await new Promise((done) => setTimeout(done, 50));
    const found = [];
    for (const sheet of document.styleSheets) {
      for (const rule of sheet.cssRules) {
        const selector = rule.selectorText;
        if (!selector?.includes('ls-')) continue;
        if (own.matches(selector.replaceAll(':focus-visible', ''))) found.push(selector);
      }
    }
    return found;
  });
  expect(reaching).toEqual([]);
});
