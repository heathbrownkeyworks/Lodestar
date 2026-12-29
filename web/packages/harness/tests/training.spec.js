// The training menu on its stand-in: what the page makes of the game's texts, a lesson and how it is felt,
// what the game says when there is none to be had, leaving, and data that is not kind.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const skill = (page) => page.getByRole('heading', { level: 1 });
const level = (page) => page.locator('.level .number');
const meter = (page) => page.getByRole('meter');
const rank = (page) => page.locator('.trainer .rank');
const pips = (page) => page.locator('.pips');
const taken = (page) => page.locator('.pips .pip.on');
const cost = (page) => page.locator('.cost .figure');
const gold = (page) => page.locator('.gold .figure');
const notice = (page) => page.locator('.notice');
const medal = (page) => page.locator('.medal img');
const trainButton = (page) => page.locator('.plate').getByRole('button', { name: 'Train' });
const hint = (page, name) => page.locator('footer').getByRole('button', { name });
const update = async (stage) => JSON.parse((await stage.harness((h) => h.received('update'))).at(-1));

// What leaves the plate, the screen or its own box, or is cut off, once everything has arrived.
async function faults(page) {
  await page.waitForTimeout(1000);
  return page.evaluate(() => {
    const found = [];
    const within = (inner, outer) => inner.left >= outer.left - 1 && inner.right <= outer.right + 1 && inner.top >= outer.top - 1 && inner.bottom <= outer.bottom + 1;
    const screen = { left: 0, top: 0, right: innerWidth, bottom: innerHeight };
    const plate = document.querySelector('.plate').getBoundingClientRect();
    const bar = document.querySelector('footer').getBoundingClientRect();
    if (!within(plate, screen)) found.push('the plate leaves the screen');
    if (plate.bottom > bar.top) found.push('the plate is over the hint bar');
    if (document.querySelector('.medal').getBoundingClientRect().top < 0) found.push('the medal leaves the screen');
    for (const each of document.querySelectorAll('.plate .kicker, .plate h1, .plate .level, .plate .progress, .plate .cell, .plate .says, .plate .act button')) {
      if (!within(each.getBoundingClientRect(), plate)) found.push(`"${each.textContent.trim().slice(0, 40)}" leaves the plate`);
    }
    for (const cell of document.querySelectorAll('.plate .cell')) {
      const box = cell.getBoundingClientRect();
      for (const part of cell.querySelectorAll('.cap, .rank, .more, .pips, .count, .figure, .art')) {
        if (!within(part.getBoundingClientRect(), box)) found.push(`"${part.textContent.trim().slice(0, 40) || part.className}" leaves its plaque`);
      }
    }
    for (const part of document.querySelectorAll('.plate .kicker, .plate h1, .plate .number, .plate .progress .label, .plate .progress .text, .plate .cap, .plate .rank, .plate .more, .plate .count, .plate .figure, .plate .why, .plate .after')) {
      if (part.scrollWidth > part.clientWidth + 1) found.push(`"${part.textContent.trim().slice(0, 40)}" is cut off`);
    }
    for (const each of document.querySelectorAll('footer .hint')) {
      if (!within(each.getBoundingClientRect(), screen)) found.push(`the hint "${each.textContent}" leaves the screen`);
    }
    return found;
  });
}

test.describe('training', () => {
  test('shows the skill and its level, the trainer, the lessons, the cost and the gold', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({ skill: 'Smithing 42', trainer: 'Master', trained: '0/5', cost: '1050', gold: '3250', progress: 37.5 });
    await expect(skill(page)).toHaveText('Smithing');
    await expect(page.locator('.kicker')).toHaveText('Training');
    await expect(level(page)).toHaveText('42');
    await expect(medal(page)).toHaveAttribute('src', /skill-smithing\.png$/);
    await expect(meter(page)).toHaveAttribute('aria-label', 'To level 43');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '37.5');
    await expect(page.locator('.progress')).toContainText('37%');
    await expect(rank(page)).toHaveText('Master');
    await expect(pips(page)).toHaveAttribute('aria-label', '0 of 5 lessons taken');
    await expect(page.locator('.pips .pip')).toHaveCount(5);
    await expect(taken(page)).toHaveCount(0);
    await expect(page.locator('.count')).toHaveText('0/5');
    await expect(cost(page)).toHaveText('1,050');
    await expect(gold(page)).toHaveText('3,250');
    await expect(page.locator('.after')).toHaveText('2,200 gold left after a lesson');
    await expect(notice(page)).toHaveCount(0);
    await expect(trainButton(page)).toBeVisible();
    await expect(hint(page, 'Train')).toBeVisible();
    await expect(hint(page, 'Exit')).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('accept asks for a lesson, and the new figures come back', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['train']);
    expect(await update(stage)).toEqual({ skill: 'Smithing 43', trainer: 'Master', trained: '1/5', cost: '1075', gold: '2200', progress: 0 });
    await expect(level(page)).toHaveText('43');
    await expect(taken(page)).toHaveCount(1);
    await expect(page.locator('.count')).toHaveText('1/5');
    await expect(cost(page)).toHaveText('1,075');
    await expect(page.locator('.gold .amount')).toHaveText('2,200');
    await expect(meter(page)).toHaveAttribute('aria-label', 'To level 44');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '0');
    await expect(page.locator('.after')).toHaveText('1,125 gold left after a lesson');
  });

  test('a lesson that lands is felt: the medal flashes, the level and the gold say what changed, the meter runs to its end', async ({ page }) => {
    await page.clock.install();
    const stage = await openStage(page, 'training', 'typical');
    await expect(page.locator('.burst, .gone')).toHaveCount(0);
    await page.clock.pauseAt(Date.now() + 2000);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['train']);
    await expect(level(page)).toHaveText('43');
    await expect(page.locator('.burst')).toHaveCount(1);
    await expect(page.locator('.gone.up')).toHaveText('+1');
    await expect(page.locator('.gone.paid')).toHaveText('-1,050');
    await expect(taken(page)).toHaveCount(1);
    // The meter is still the old level's, and full.
    await expect(meter(page)).toHaveAttribute('aria-label', 'To level 43');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '100');
    await expect(page.locator('.progress')).toContainText('100%');
    await page.clock.runFor(600);
    await expect(meter(page)).toHaveAttribute('aria-label', 'To level 44');
    await expect(meter(page)).toHaveAttribute('aria-valuenow', '0');
    await expect(page.locator('.progress')).toContainText('0%');
  });

  test('a show is not a lesson: the page comes up again with nothing flashing', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await page.keyboard.press('KeyE');
    await expect(page.locator('.burst')).toHaveCount(1);
    await page.keyboard.press('Tab');
    await page.keyboard.press('F4');
    expect(await stage.harness((h) => h.received('show').length)).toBe(2);
    await expect(level(page)).toHaveText('43');
    await expect(page.locator('.burst, .gone')).toHaveCount(0);
  });

  test('the mouse: the Train button and the Train hint ask for a lesson, the Exit hint closes', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await trainButton(page).click();
    expect(await said(stage)).toEqual(['train']);
    await expect(level(page)).toHaveText('43');
    await hint(page, 'Train').click();
    expect(await said(stage)).toEqual(['train', 'train']);
    await expect(level(page)).toHaveText('44');
    await hint(page, 'Exit').click();
    expect(await said(stage)).toEqual(['train', 'train', 'close']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });

  test('the pad: A asks for a lesson, B ends the menu in the host, and the hints show the pad', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await stage.harness((h) => h.input.tap('south'));
    expect(await said(stage)).toEqual(['train']);
    await expect(page.locator('.count')).toHaveText('1/5');
    await expect(page.locator('footer .gp').first()).toBeVisible();
    await expect(page.locator('footer .kb').first()).toBeHidden();

    await stage.harness((h) => h.input.tap('east'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await said(stage), 'the page is not asked: the host ends the menu').toEqual(['train']);
  });

  test('the pad: the d-pad and the stick do nothing here', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await stage.harness((h) => {
      for (const control of ['dpadLeft', 'dpadRight', 'dpadUp', 'dpadDown', 'stickRight']) h.input.tap(control);
    });
    for (const key of ['KeyW', 'KeyA', 'KeyS', 'KeyD']) await page.keyboard.press(key);
    expect(await said(stage)).toEqual([]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(level(page)).toHaveText('42');
  });

  test('the keyboard standing in for the pad', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await page.keyboard.press('F2');
    await page.keyboard.press('Enter');
    await page.keyboard.press('Space');
    expect(await said(stage)).toEqual(['train', 'train']);
    await expect(page.locator('.count')).toHaveText('2/5');
  });

  test('a held key asks once', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await page.keyboard.down('KeyE');
    await page.keyboard.down('KeyE');
    await page.keyboard.down('KeyE');
    await page.keyboard.up('KeyE');
    expect(await said(stage)).toEqual(['train']);
  });

  test('cancel asks the game to close, Escape ends the menu in the host', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['close']);
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await page.keyboard.press('F4');
    await page.keyboard.press('Escape');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await said(stage), 'Escape is the host\'s: the page says nothing').toEqual(['close']);
    expect(await stage.harness((h) => h.sent('__escapecapture').filter((text) => text === '1')), 'the page never holds Escape').toEqual([]);
  });

  test('out of gold: the game says so in a message box, and the page comes back saying it cannot be afforded', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    for (let lesson = 0; lesson < 3; lesson += 1) await page.keyboard.press('KeyE');
    await expect(level(page)).toHaveText('45');
    await expect(cost(page)).toHaveText('1,125');
    await expect(page.locator('.gold .amount')).toHaveText('25');
    await expect(notice(page)).toHaveText('Cannot affordYou are 1,100 gold short.');
    await expect(page.locator('.purse')).toHaveClass(/short/);

    await page.keyboard.press('KeyE');
    expect(await said(stage), 'the page asks all the same: the game is the judge').toEqual(['train', 'train', 'train', 'train']);
    expect(await stage.harness((h) => h.box())).toEqual({ text: "You don't have enough gold to train.", buttons: ['OK'] });
    expect(await stage.harness((h) => h.state())).toBe('aside');

    await page.keyboard.press('KeyE');
    expect(await said(stage), 'a page that is aside hears no keys').toHaveLength(4);

    await stage.harness((h) => h.answer(0));
    expect(await stage.harness((h) => h.state())).toBe('page');
    expect(await stage.harness((h) => h.received('show').length)).toBe(2);
    await expect(level(page)).toHaveText('45');
    await expect(taken(page)).toHaveCount(3);
    await expect(page.locator('.gold .amount')).toHaveText('25');
    await expect(notice(page)).toContainText('Cannot afford');
  });

  test('not enough gold from the start: the page says so, and still asks when told to', async ({ page }) => {
    const stage = await openStage(page, 'training', 'broke');
    await expect(skill(page)).toHaveText('Sneak');
    await expect(level(page)).toHaveText('31');
    await expect(medal(page)).toHaveAttribute('src', /skill-sneak\.png$/);
    await expect(meter(page), 'no progress was sent').toHaveCount(0);
    await expect(cost(page)).toHaveText('465');
    await expect(gold(page)).toHaveText('12');
    await expect(notice(page)).toHaveText('Cannot affordYou are 453 gold short.');
    await expect(page.locator('.after')).toHaveCount(0);
    await expect(taken(page)).toHaveCount(2);
    await trainButton(page).click();
    expect(await said(stage)).toEqual(['train']);
    expect((await stage.harness((h) => h.box())).text).toBe("You don't have enough gold to train.");
    await stage.harness((h) => h.answer(0));
    await expect(page.locator('.count')).toHaveText('2/5');
  });

  test('gold that came since the page was told: the page still asks, and the lesson is given', async ({ page }) => {
    const stage = await openStage(page, 'training', 'broke');
    await stage.harness((h) => h.event('gold'));
    await expect(gold(page), 'the page is told nothing').toHaveText('12');
    await expect(notice(page)).toContainText('Cannot afford');
    await page.keyboard.press('KeyE');
    expect(await stage.harness((h) => h.box())).toBe(null);
    await expect(level(page)).toHaveText('32');
    await expect(page.locator('.gold .amount')).toHaveText('47');
  });

  test('the last lesson of a level: the fifth pip, and no more this level', async ({ page }) => {
    const stage = await openStage(page, 'training', 'last');
    await expect(skill(page)).toHaveText('Heavy Armor');
    await expect(medal(page)).toHaveAttribute('src', /skill-heavy-armor\.png$/);
    await expect(taken(page)).toHaveCount(4);
    await expect(notice(page)).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await expect(level(page)).toHaveText('64');
    await expect(taken(page)).toHaveCount(5);
    await expect(pips(page)).toHaveAttribute('aria-label', '5 of 5 lessons taken');
    await expect(notice(page)).toHaveText('No lessons leftYou have trained all you may at this level.');
    await expect(page.locator('.after')).toHaveCount(0);

    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['train', 'train']);
    expect((await stage.harness((h) => h.box())).text).toBe('You cannot train any more at this level.');
    await stage.harness((h) => h.answer(0));
    await expect(level(page)).toHaveText('64');
    await expect(notice(page)).toContainText('No lessons left');
  });

  test('no lessons left this level', async ({ page }) => {
    const stage = await openStage(page, 'training', 'spent');
    await expect(page.locator('.count')).toHaveText('5/5');
    await expect(taken(page)).toHaveCount(5);
    await expect(notice(page)).toContainText('No lessons left');
    await page.keyboard.press('KeyE');
    expect((await stage.harness((h) => h.box())).text).toBe('You cannot train any more at this level.');
    await stage.harness((h) => h.answer(0));
    expect(await stage.harness((h) => h.state())).toBe('page');
    await expect(gold(page)).toHaveText('9,400');
  });

  test('all the trainer can teach: the page is not told the limit, and the game refuses', async ({ page }) => {
    const stage = await openStage(page, 'training', 'taught');
    await page.keyboard.press('KeyE');
    await expect(skill(page)).toHaveText('Archery');
    await expect(level(page)).toHaveText('50');
    await expect(notice(page)).toHaveCount(0);
    await page.keyboard.press('KeyE');
    expect((await stage.harness((h) => h.box())).text).toBe('Your skill is too high for this trainer to teach you anything more.');
  });

  test('told what the page would like: the icon by the skill\'s id, the trainer\'s name, and the limit', async ({ page }) => {
    const stage = await openStage(page, 'training', 'told');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({ skill: 'Verzauberung 74', trainer: 'Experte', trained: '1/5', cost: '4440', gold: '18250', progress: 58, id: 'Enchanting', trainerName: 'Sergius Turrianus', limit: 75 });
    await expect(skill(page)).toHaveText('Verzauberung');
    await expect(medal(page)).toHaveAttribute('src', /skill-enchanting\.png$/);
    await expect(page.locator('.kicker')).toHaveText('Training with Sergius Turrianus');
    await expect(page.locator('.trainer .more')).toHaveText('Teaches to level 75');
    await expect(notice(page)).toHaveCount(0);
    await page.keyboard.press('KeyE');
    await expect(level(page)).toHaveText('75');
    await expect(notice(page)).toHaveText('Fully taughtThis trainer has no more to teach you.');
    await page.keyboard.press('KeyE');
    expect((await stage.harness((h) => h.box())).text).toBe('Your skill is too high for this trainer to teach you anything more.');
    expect(await faults(page)).toEqual([]);
  });

  test('empty: the plate with nothing known on it, and a lesson changes nothing', async ({ page }) => {
    const stage = await openStage(page, 'training', 'empty');
    await expect(skill(page)).toHaveText('Training');
    await expect(page.locator('.kicker, .level, .pips')).toHaveCount(0);
    await expect(meter(page)).toHaveCount(0);
    await expect(medal(page)).toHaveAttribute('src', /\/train\.png$/);
    for (const label of ['Trainer', 'Lessons this level', 'Cost of a lesson', 'Your gold']) await expect(page.getByText(label, { exact: true })).toBeVisible();
    await expect(page.locator('.plate .none')).toHaveText(['—', '—', '—', '—']);
    await expect(notice(page)).toHaveCount(0);
    await expect(page.locator('.after')).toHaveCount(0);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['train']);
    expect(await stage.harness((h) => h.box())).toBe(null);
    expect(await update(stage)).toEqual({ skill: '', trainer: '', trained: '', cost: '', gold: '' });
    await expect(page.locator('.burst, .gone')).toHaveCount(0);
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('garbled: texts that are not numbers are drawn as written, and nothing is guessed from them', async ({ page }) => {
    const stage = await openStage(page, 'training', 'garbled');
    await expect(skill(page)).toHaveText("Wayfarer's Lore");
    await expect(page.locator('.level')).toHaveCount(0);
    await expect(medal(page)).toHaveAttribute('src', /\/train\.png$/);
    await expect(meter(page)).toHaveAttribute('aria-label', 'To the next level');
    await expect(page.locator('.progress'), 'progress below nothing is an empty bar').toContainText('0%');
    await expect(page.locator('.pips')).toHaveCount(0);
    await expect(page.locator('.lessons .rank')).toHaveText('twice');
    await expect(cost(page)).toHaveText('Free');
    await expect(gold(page)).toHaveText('1,250 septims');
    await expect(page.locator('.trainer .none')).toHaveText('—');
    await expect(notice(page), 'gold against a cost in words: nothing is said').toHaveCount(0);
    await expect(page.locator('.after')).toHaveCount(0);
    await page.keyboard.press('KeyE');
    expect(await said(stage)).toEqual(['train']);
    await expect(page.locator('.burst, .gone')).toHaveCount(0);
    expect(await faults(page)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('stress: a long name, huge numbers and 12/5 are all on the plate, and nothing is cut off', async ({ page }) => {
    const stage = await openStage(page, 'training', 'stress');
    await expect(skill(page)).toContainText('Hand-to-Hand & Unarmed Combat');
    await expect(skill(page)).toContainText('$SkillNameSuffix');
    await expect(level(page)).toHaveText('2,147,483');
    await expect(meter(page)).toHaveAttribute('aria-label', 'To level 2,147,484');
    await expect(page.locator('.progress'), 'progress past the end is a full bar').toContainText('100%');
    await expect(rank(page)).toHaveText('<b>$TrainerRankGrandmasterOfTheCollegeOfWinterholdAndAllItsHalls</b>');
    await expect(page.locator('.pips .pip')).toHaveCount(5);
    await expect(taken(page)).toHaveCount(5);
    await expect(page.locator('.count')).toHaveText('12/5');
    await expect(cost(page)).toHaveText('215,748,299');
    await expect(gold(page)).toHaveText('2,147,483,647');
    await expect(notice(page)).toContainText('No lessons left');
    expect(await faults(page)).toEqual([]);

    await stage.harness((h) => h.input.tap('south'));
    expect(await said(stage)).toEqual(['train']);
    expect((await stage.harness((h) => h.box())).text).toBe('You cannot train any more at this level.');
    await stage.harness((h) => h.answer(0));
    await expect(page.locator('.count')).toHaveText('12/5');
    expect(stage.errors).toEqual([]);
  });

  test('stress: markup in a text is drawn as text and never run', async ({ page }) => {
    await openStage(page, 'training', 'stress');
    await expect(skill(page)).toContainText('<img src=x onerror="window.__ran = 1">');
    await expect(page.locator('.plate h1 img, .plate .cell b')).toHaveCount(0);
    await page.waitForTimeout(300);
    expect(await page.evaluate(() => window.__ran)).toBeUndefined();
  });

  test('typical and broke: nothing leaves the plate, before a lesson and after', async ({ page }) => {
    await openStage(page, 'training', 'typical');
    expect(await faults(page)).toEqual([]);
    await page.keyboard.press('KeyE');
    await expect(level(page)).toHaveText('43');
    expect(await faults(page)).toEqual([]);
    await openStage(page, 'training', 'broke');
    expect(await faults(page)).toEqual([]);
  });

  test('game events: gold changes unseen until the next lesson, and the game can close the menu', async ({ page }) => {
    const stage = await openStage(page, 'training', 'typical');
    await stage.harness((h) => h.event('gold'));
    await expect(gold(page), 'the page is told nothing').toHaveText('3,250');
    await page.keyboard.press('KeyE');
    await expect(page.locator('.gold .amount')).toHaveText('2,700');

    await stage.harness((h) => h.event('shut'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);
  });
});
