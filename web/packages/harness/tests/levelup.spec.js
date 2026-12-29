// The level-up menu on its stand-in: the three cards and what they say of the player, the game's "are you
// sure?", and a menu with no way out.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const cards = (page) => page.getByRole('radio');
const card = (page, name) => cards(page).filter({ hasText: name });
const chosen = (page) => page.locator('[role="radio"][aria-checked="true"] .name');
// What a card says under its name, piece by piece.
const figures = (page, name) => card(page, name).locator('.figures > span').allTextContents();

test.describe('levelup', () => {
  test('shows the level, the question and the three attributes in the game\'s order, on health', async ({ page }) => {
    await openStage(page, 'levelup', 'typical');
    await expect(page.getByRole('heading', { name: 'Level 13' })).toBeVisible();
    await expect(page.getByText('Choose what grows stronger.')).toBeVisible();
    await expect(cards(page).locator('.name')).toHaveText(['Magicka', 'Health', 'Stamina']);
    await expect(chosen(page)).toHaveText(['Health']);
    await expect(page.getByText('Attribute')).toBeVisible();
    await expect(page.getByRole('button', { name: 'Choose' })).toBeVisible();
  });

  test('typical: each card says what the attribute is and what it becomes, and stamina its carry weight', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({ level: 13, health: 180, magicka: 130, stamina: 140, gain: 10, carry: 5, perks: 1 });
    expect(await figures(page, 'Magicka')).toEqual(['130', '140', '+10']);
    expect(await figures(page, 'Health')).toEqual(['180', '190', '+10']);
    expect(await figures(page, 'Stamina')).toEqual(['140', '150', '+10']);
    await expect(card(page, 'Stamina')).toContainText('+5 carry weight');
    await expect(page.getByText('carry weight')).toHaveCount(1);
    await expect(page.getByText('A perk to spend comes with the level.')).toBeVisible();
  });

  test('bare: with nothing from the game a card is its name, and nothing is said of the level or a perk', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'bare');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({});
    await expect(page.getByRole('heading', { name: 'Level up' })).toBeVisible();
    await expect(cards(page)).toHaveText(['Magicka', 'Health', 'Stamina']);
    await expect(page.locator('.figures')).toHaveCount(0);
    await expect(page.getByText(/carry weight|perk/)).toHaveCount(0);
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['add|magicka']);
    expect((await stage.harness((h) => h.box())).text).toBe('Increase Magicka?');
    await stage.harness((h) => h.answer(0));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('partial: a card shows what is known of it and no more', async ({ page }) => {
    await openStage(page, 'levelup', 'partial');
    await expect(page.getByRole('heading', { name: 'Level up' })).toBeVisible();
    expect(await figures(page, 'Magicka')).toEqual(['+10']);
    expect(await figures(page, 'Health')).toEqual(['310', '320', '+10']);
    expect(await figures(page, 'Stamina')).toEqual(['260', '270', '+10']);
    await expect(page.getByText(/carry weight|perk/)).toHaveCount(0);
  });

  test('accept chooses health, which the selection starts on', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['add|health']);
    expect(await stage.harness((h) => h.box())).toEqual({ text: 'Increase Health?', buttons: ['Yes', 'No'] });
  });

  test('left and right, up and down move the selection, and it goes round', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    const choose = async (keys, name) => {
      for (const key of keys) await page.keyboard.press(key);
      await expect(chosen(page)).toHaveText([name]);
      await page.keyboard.press('KeyE');
      await stage.harness((h) => h.answer(1));
    };
    await choose(['KeyA'], 'Magicka'); // from health
    await choose(['KeyA'], 'Stamina'); // round
    await choose(['KeyD'], 'Magicka'); // round
    await choose(['KeyS'], 'Health');
    await choose(['KeyW', 'KeyW'], 'Stamina'); // magicka, stamina
    expect(await said(stage)).toEqual(['add|magicka', 'add|stamina', 'add|magicka', 'add|health', 'add|stamina']);
  });

  test('the mouse: pointing at a card selects it, a click chooses it, and the hint chooses the selected one', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await card(page, 'Stamina').hover();
    await expect(chosen(page)).toHaveText(['Stamina']);
    expect(await said(stage), 'pointing chooses nothing').toEqual([]);
    await card(page, 'Magicka').click();
    await expect(chosen(page)).toHaveText(['Magicka']);
    expect(await said(stage)).toEqual(['add|magicka']);
    expect((await stage.harness((h) => h.box())).text).toBe('Increase Magicka?');
    await stage.harness((h) => h.answer(1));
    await page.mouse.move(5, 5); // off the cards: the keys move the selection from here
    await page.keyboard.press('KeyD');
    await expect(chosen(page)).toHaveText(['Health']);
    await page.getByRole('button', { name: 'Choose' }).click();
    expect(await said(stage)).toEqual(['add|magicka', 'add|health']);
  });

  test('yes: the game closes the menu', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['add|stamina']);
    expect(await stage.harness((h) => h.state())).toBe('aside');
    await stage.harness((h) => h.answer(0));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    const notes = await stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
    expect(notes).toContain('Stamina goes up to 150, and the player is level 13: the game closes the menu');
  });

  test('no: the page comes back as it was, and the choice is still to make', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    await page.keyboard.press('KeyE');
    expect(await said(stage), 'a page that is aside hears no keys').toEqual(['add|stamina']);
    await stage.harness((h) => h.answer(1));
    expect(await stage.harness((h) => h.state())).toBe('page');
    expect(await stage.harness((h) => h.received('show').length)).toBe(2);
    await expect(page.getByRole('heading', { name: 'Level 13' })).toBeVisible();
    await expect(chosen(page)).toHaveText(['Stamina']);
    expect(await figures(page, 'Stamina')).toEqual(['140', '150', '+10']);
    await page.keyboard.press('KeyA');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['add|stamina', 'add|health']);
  });

  test('the page holds Escape: Escape, cancel and B leave the menu up and say nothing', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1']);
    await page.keyboard.press('Escape');
    await page.keyboard.press('Tab');
    await stage.harness((h) => h.input.tap('east'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(await said(stage)).toEqual([]);
    expect(await stage.harness((h) => h.sent('menu').filter((text) => text === 'close'))).toEqual([]);
    await expect(chosen(page)).toHaveText(['Health']);
  });

  test('the pad: the d-pad and the stick move and go round, A chooses', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await stage.harness((h) => {
      h.input.tap('dpadLeft');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['add|magicka']);
    await stage.harness((h) => h.answer(1));
    await stage.harness((h) => {
      h.input.tap('stickRight');
      h.input.tap('dpadDown');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['add|magicka', 'add|stamina']);
    await stage.harness((h) => h.answer(1));
    await stage.harness((h) => {
      h.input.tap('dpadRight');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['add|magicka', 'add|stamina', 'add|magicka']);
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'typical');
    await page.keyboard.press('F2');
    await page.keyboard.press('ArrowRight');
    await page.keyboard.press('Space');
    expect(await said(stage)).toEqual(['add|stamina']);
  });

  test('stress: the rebound keys choose, the game\'s default keys do not, and the hints name the keys', async ({ page }) => {
    const stage = await openStage(page, 'levelup', 'stress');
    for (const key of ['BracketLeft', 'BracketRight', 'ShiftRight']) await expect(page.getByText(key, { exact: true })).toBeVisible();
    await page.keyboard.press('KeyD');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual([]);
    await page.keyboard.press('BracketRight');
    await page.keyboard.press('ShiftRight');
    expect(await said(stage)).toEqual(['add|stamina']);
    await stage.harness((h) => h.answer(1));
    await page.keyboard.press('BracketLeft');
    await page.keyboard.press('Backslash');
    expect(await said(stage)).toEqual(['add|stamina', 'add|health']);
  });

  test('stress: huge numbers are grouped, and nothing is cut off or leaves the screen', async ({ page }) => {
    await openStage(page, 'levelup', 'stress');
    await expect(page.getByRole('heading', { name: 'Level 65,535' })).toBeVisible();
    for (const name of ['Magicka', 'Health', 'Stamina']) expect(await figures(page, name)).toEqual(['2,147,483,640', '4,294,967,287', '+2,147,483,647']);
    await expect(card(page, 'Stamina')).toContainText('+2,147,483,647 carry weight');
    await expect(page.getByText('255 perks to spend come with the level.')).toBeVisible();
    await page.waitForTimeout(900); // the plate and the cards have arrived
    const faults = await page.evaluate(() => {
      const found = [];
      const within = (inner, outer) => inner.left >= outer.left - 1 && inner.right <= outer.right + 1 && inner.top >= outer.top - 1 && inner.bottom <= outer.bottom + 1;
      const screen = { left: 0, top: 0, right: innerWidth, bottom: innerHeight };
      const plate = document.querySelector('.plate').getBoundingClientRect();
      const bar = document.querySelector('footer').getBoundingClientRect();
      if (!within(plate, screen)) found.push('the plate leaves the screen');
      if (plate.bottom > bar.top) found.push('the plate is over the hint bar');
      if (document.querySelector('.medal').getBoundingClientRect().top < 0) found.push('the medal leaves the screen');
      for (const each of document.querySelectorAll('[role="radio"]')) {
        const box = each.getBoundingClientRect();
        const name = each.querySelector('.name').textContent;
        if (!within(box, plate)) found.push(`${name} leaves the plate`);
        for (const part of each.querySelectorAll('.name, .now, .then, .gain, .also')) {
          if (!within(part.getBoundingClientRect(), box)) found.push(`${name}: "${part.textContent}" leaves its card`);
          if (part.scrollWidth > part.clientWidth + 1) found.push(`${name}: "${part.textContent}" is cut off`);
        }
      }
      for (const hint of document.querySelectorAll('footer .hint')) {
        if (!within(hint.getBoundingClientRect(), screen)) found.push(`the hint "${hint.textContent}" leaves the screen`);
      }
      return found;
    });
    expect(faults).toEqual([]);
  });
});
