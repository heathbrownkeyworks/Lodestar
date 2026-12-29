// The skills menu: what the page says to the game (docs/contracts/skills.md) for each key, pad button and
// click, and what it does on its own with the game's skills and trees.
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

// What the page said beyond asking for the skills and pointing at one.
const acts = async (stage) => (await said(stage)).filter((text) => text !== 'skills' && !text.startsWith('select|'));
const pointed = async (stage) => (await said(stage)).findLast((text) => text.startsWith('select|'))?.slice(7);
const isUp = (stage) => stage.harness((h) => h.isUp());
const tap = (stage, ...controls) => stage.harness((h, all) => all.forEach((control) => h.input.tap(control)), controls);

const row = (page) => page.locator('[role=option][aria-selected=true]');
const rows = (page) => page.getByRole('option');
const tabs = (page) => page.locator('.groups [role=tab]');
const tab = (page) => page.locator('.groups [role=tab][aria-selected=true]');
const title = (page) => page.locator('.sky h1');
const stars = (page) => page.locator('.tree .node');
const star = (page) => page.locator('.tree .node[aria-current=true]');
const inTree = (page) => page.locator('.tree.active');
const card = (page) => page.locator('.side .card .panel');
const question = (page) => page.getByRole('dialog');

async function open(page, scenario, options) {
  const stage = await openStage(page, 'skills', scenario, options);
  await expect.poll(async () => (await said(stage)).includes('skills')).toBe(true);
  return stage;
}

async function press(page, ...codes) {
  for (const code of codes) await page.keyboard.press(code);
}

test.describe('skills: the list', () => {
  test('opens on the skill the game was last on, and asks for the skills and then its tree', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(row(page)).toContainText('One-Handed');
    await expect(title(page)).toHaveText('One-Handed');
    await expect(rows(page).first()).toContainText('Smithing');
    await expect(stars(page)).toHaveCount(10);
    expect(await said(stage)).toEqual(['skills', 'select|OneHanded']);
    expect(await isUp(stage)).toBe(true);
    expect(stage.errors).toEqual([]);
  });

  test('a star tells its perk and its state', async ({ page }) => {
    await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    const labels = await stars(page).evaluateAll((all) => all.map((one) => one.getAttribute('aria-label')));
    expect(labels).toEqual(
      expect.arrayContaining([
        'Armsman, some ranks taken',
        'Fighting Stance, taken',
        'Hack and Slash, can be taken',
        'Bladesman, some ranks taken',
        'Dual Savagery, not yet',
        'Paralyzing Strike, not yet',
      ]),
    );
    await expect(star(page), 'no star is chosen while the keys are in the list').toHaveCount(0);
  });

  test('with no skill named by the game it opens on the first', async ({ page }) => {
    const stage = await open(page, 'fresh');
    await expect(row(page)).toContainText('Smithing');
    expect(await pointed(stage)).toBe('Smithing');
  });

  test('up and down move through the skills, round and round, and each asks for its tree', async ({ page }) => {
    const stage = await open(page, 'typical');
    await page.keyboard.press('KeyS');
    await expect(row(page)).toContainText('Archery');
    await expect(title(page)).toHaveText('Archery');
    expect(await pointed(stage)).toBe('Marksman');
    await press(page, 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyW');
    await expect(row(page)).toContainText('Smithing');
    await page.keyboard.press('ArrowUp');
    await expect(row(page)).toContainText('Enchanting');
    expect(await pointed(stage)).toBe('Enchanting');
    await page.keyboard.press('ArrowDown');
    await expect(row(page)).toContainText('Smithing');
    expect(await acts(stage)).toEqual([]);
  });

  test('the tree shown is the selected skill\'s, however fast the keys go', async ({ page }) => {
    await open(page, 'typical');
    await press(page, 'KeyS', 'KeyS');
    await expect(title(page)).toHaveText('Light Armor');
    await expect(page.locator('.tree .node[aria-label^="Agile Defender"]')).toHaveCount(1);
    await expect(page.locator('.tree .node[aria-label^="Armsman"]')).toHaveCount(0);
  });

  test('the groups: left and right step through them, and a group lists its own skills', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(tabs(page)).toHaveText(['All', 'Warrior', 'Mage', 'Thief']);
    await expect(tab(page)).toHaveText('All');
    await expect(rows(page).first()).toBeVisible();
    await page.keyboard.press('KeyD');
    await expect(tab(page)).toHaveText('Warrior');
    await expect(rows(page)).toHaveCount(6);
    await expect(row(page), 'the skill stays chosen when it is in the group').toContainText('One-Handed');
    await page.keyboard.press('ArrowRight');
    await expect(tab(page)).toHaveText('Mage');
    await expect(row(page)).toContainText('Illusion');
    expect(await pointed(stage)).toBe('Illusion');
    await tap(stage, 'dpadRight');
    await expect(tab(page)).toHaveText('Thief');
    await page.keyboard.press('KeyD');
    await expect(tab(page)).toHaveText('All');
    await page.keyboard.press('KeyA');
    await expect(tab(page)).toHaveText('Thief');
    expect(await acts(stage)).toEqual([]);
  });

  test('cancel, Escape and the close keys close the menu from the list', async ({ page }) => {
    for (const code of ['Tab', 'Escape', 'Slash']) {
      const stage = await open(page, 'typical');
      await expect(row(page)).toContainText('One-Handed');
      await page.keyboard.press(code);
      await expect.poll(() => isUp(stage), code).toBe(false);
    }
  });
});

test.describe('skills: the tree', () => {
  test('accept goes into the tree at its root, and cancel comes back to the list', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await page.keyboard.press('KeyE');
    await expect(inTree(page)).toHaveCount(1);
    await expect(star(page)).toHaveAttribute('aria-label', /^Armsman/);
    await expect(card(page)).toContainText('Rank 4 of 5');
    await expect(page.locator('.foot')).toContainText('Skills');
    await page.keyboard.press('Tab');
    await expect(inTree(page)).toHaveCount(0);
    expect(await isUp(stage), 'cancel left the tree only').toBe(true);
    expect(await acts(stage)).toEqual([]);
  });

  test('Escape, B and the close keys do not end the menu from the tree', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await page.keyboard.press('KeyE');
    await expect(inTree(page)).toHaveCount(1);
    await page.keyboard.press('Slash');
    await expect(inTree(page), 'the skills key is the list\'s').toHaveCount(1);
    await page.keyboard.press('Escape');
    await expect(inTree(page)).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('KeyE');
    await expect(inTree(page)).toHaveCount(1);
    await tap(stage, 'east');
    await expect(inTree(page)).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    expect(await acts(stage)).toEqual([]);
  });

  test('the directions go to the star that way, and stay where there is none', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'KeyS');
    await expect(star(page), 'nothing is under the root').toHaveAttribute('aria-label', /^Armsman/);
    await page.keyboard.press('KeyW');
    await expect(star(page)).toHaveAttribute('aria-label', /^Fighting Stance/);
    await page.keyboard.press('KeyA');
    await expect(star(page)).toHaveAttribute('aria-label', /^Hack and Slash/);
    await press(page, 'KeyS', 'KeyW', 'KeyW', 'KeyW', 'KeyW');
    await expect(star(page)).toHaveAttribute('aria-label', /^Paralyzing Strike/);
    await expect(card(page)).toContainText('Paralyzing Strike');
    expect(await acts(stage)).toEqual([]);
  });

  test('the card says what a perk asks for, and which of it is met', async ({ page }) => {
    await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'KeyW', 'KeyW', 'KeyW', 'KeyW');
    await expect(card(page)).toContainText('Not yet');
    const needs = card(page).locator('.need');
    await expect(needs).toHaveText(['One-Handed 100', 'One of: Savage Strike, Critical Charge', 'One of your 2 perks to spend']);
    expect(await needs.evaluateAll((all) => all.map((one) => one.classList.contains('met')))).toEqual([false, false, true]);
  });

  test('a perk held back only by the perk before it does not say "other requirements"', async ({ page }) => {
    await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'PageUp');
    await expect(title(page)).toHaveText('Two-Handed');
    await expect(star(page)).toHaveAttribute('aria-label', /^Barbarian/);
    await page.keyboard.press('KeyW');
    await expect(star(page)).toHaveAttribute('aria-label', /^Champion's Stance/);
    const needs = card(page).locator('.need');
    await expect(needs).toHaveText(['Two-Handed 20', 'Barbarian', 'One of your 2 perks to spend']);
    expect(await needs.evaluateAll((all) => all.map((one) => one.classList.contains('met')))).toEqual([true, false, true]);
  });

  test('a level that effects raise does not count for a perk, and the card says so', async ({ page }) => {
    await open(page, 'typical');
    await press(page, 'PageUp', 'PageUp', ...Array(10).fill('KeyS'));
    await expect(title(page)).toHaveText('Speech');
    await expect(stars(page).first()).toBeVisible();
    await press(page, 'KeyE', 'KeyW');
    await expect(star(page)).toHaveAttribute('aria-label', 'Allure, not yet');
    await expect(card(page)).toContainText('It is 15 without effects.');
  });

  test('the tree keeps the star it was on for each skill', async ({ page }) => {
    await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'KeyW');
    await expect(star(page)).toHaveAttribute('aria-label', /^Fighting Stance/);
    await press(page, 'Tab', 'KeyS');
    await expect(title(page)).toHaveText('Archery');
    await page.keyboard.press('KeyW');
    await expect(title(page)).toHaveText('One-Handed');
    await expect(stars(page)).toHaveCount(10);
    await page.keyboard.press('KeyE');
    await expect(star(page)).toHaveAttribute('aria-label', /^Fighting Stance/);
  });

  test('PageDown and PageUp go to the next skill\'s tree without leaving the tree', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'PageDown');
    await expect(title(page)).toHaveText('Archery');
    await expect(inTree(page)).toHaveCount(1);
    await expect(star(page)).toHaveAttribute('aria-label', /^Overdraw/);
    expect(await pointed(stage)).toBe('Marksman');
    await press(page, 'PageUp', 'PageUp');
    await expect(title(page)).toHaveText('Two-Handed');
    await expect(inTree(page)).toHaveCount(1);
  });
});

test.describe('skills: taking a perk', () => {
  const toHack = async (page) => {
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'KeyW', 'KeyA');
    await expect(star(page)).toHaveAttribute('aria-label', 'Hack and Slash, can be taken');
  };

  test('accept asks first, and yes tells the game the skill and the perk', async ({ page }) => {
    const stage = await open(page, 'typical');
    await toHack(page);
    await page.keyboard.press('KeyE');
    await expect(question(page)).toContainText('Take this perk?');
    await expect(question(page)).toContainText('Hack and Slash');
    expect(await acts(stage), 'nothing is taken before the answer').toEqual([]);
    await page.keyboard.press('KeyE');
    await expect(question(page)).toHaveCount(0);
    expect(await acts(stage)).toEqual(['take|OneHanded|2']);
    await expect(star(page)).toHaveAttribute('aria-label', 'Hack and Slash, some ranks taken');
    await expect(card(page)).toContainText('Rank 2 of 3');
    await expect(page.locator('.spend .points')).toHaveText('1');
    await expect(row(page)).toContainText('6 perks');
    await expect(inTree(page)).toHaveCount(1);
  });

  test('no, cancel, Escape and B take the question back, and the keys stay in the tree', async ({ page }) => {
    const stage = await open(page, 'typical');
    await toHack(page);
    const noes = [() => press(page, 'KeyD', 'KeyE'), () => page.keyboard.press('Tab'), () => page.keyboard.press('Escape'), () => tap(stage, 'east')];
    for (const no of noes) {
      await page.keyboard.press('KeyE');
      await expect(question(page)).toHaveCount(1);
      await no();
      await expect(question(page)).toHaveCount(0);
      await expect(inTree(page)).toHaveCount(1);
      expect(await isUp(stage)).toBe(true);
    }
    expect(await acts(stage)).toEqual([]);
    await expect(page.locator('.spend .points')).toHaveText('2');
  });

  test('a perk that cannot be taken is not asked about', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await press(page, 'KeyE', 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE');
    await expect(star(page)).toHaveAttribute('aria-label', /^Paralyzing Strike/);
    await expect(question(page)).toHaveCount(0);
    await expect(page.locator('.foot')).not.toContainText('Take perk');
    expect(await acts(stage)).toEqual([]);
  });

  test('with no perk to spend nothing can be taken', async ({ page }) => {
    const stage = await open(page, 'levelUp');
    await expect(title(page)).toHaveText('Sneak');
    await expect(stars(page).first()).toBeVisible();
    expect(await stars(page).evaluateAll((all) => all.filter((one) => one.dataset.state === 'can').length)).toBe(0);
    await press(page, 'KeyE', 'KeyE');
    await expect(question(page)).toHaveCount(0);
    await expect(card(page).locator('.need').last()).toHaveText('A perk to spend');
    expect(await acts(stage)).toEqual([]);
  });
});

test.describe('skills: legendary and the level', () => {
  test('R asks whether to make the skill legendary, with the answer on Back', async ({ page }) => {
    const stage = await open(page, 'legendary');
    await expect(row(page)).toContainText('Smithing');
    await expect(page.locator('.foot')).toContainText('Legendary');
    await page.keyboard.press('KeyR');
    await expect(question(page)).toContainText('Make it legendary?');
    await expect(question(page)).toContainText('Its 10 perks come back');
    await page.keyboard.press('KeyE');
    await expect(question(page)).toHaveCount(0);
    expect(await acts(stage), 'accept was Back').toEqual([]);
    await press(page, 'KeyR', 'KeyA', 'KeyE');
    await expect(question(page)).toHaveCount(0);
    expect(await acts(stage)).toEqual(['legendary|Smithing']);
    await expect(row(page).locator('.level')).toHaveText('15');
    await expect(page.locator('.spend .points')).toHaveText('14');
    await expect(card(page)).toContainText('0 of 10');
  });

  test('a skill under a hundred cannot be made legendary', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(row(page)).toContainText('One-Handed');
    await expect(page.locator('.foot')).not.toContainText('Legendary');
    await page.keyboard.press('KeyR');
    await tap(stage, 'west');
    await expect(question(page)).toHaveCount(0);
    expect(await acts(stage)).toEqual([]);
  });

  test('L asks the game for the level that is waiting, and the page comes back where it was', async ({ page }) => {
    const stage = await open(page, 'levelUp');
    await expect(row(page)).toContainText('Sneak');
    await expect(page.locator('.rise')).toContainText('A new level is waiting');
    await page.keyboard.press('KeyS');
    await expect(row(page)).toContainText('Lockpicking');
    await page.keyboard.press('KeyL');
    await expect.poll(() => stage.harness((h) => h.box()?.text)).toContain('level-up menu');
    expect(await acts(stage)).toEqual(['levelup']);
    await stage.harness((h) => h.answer(1));
    await expect(page.locator('.lv .n')).toHaveText('14');
    await expect(page.locator('.spend .points')).toHaveText('1');
    await expect(row(page), 'the game\'s menu coming back does not move the selection').toContainText('Lockpicking');
    await expect(page.locator('.rise'), 'another level is waiting').toHaveCount(1);
    await tap(stage, 'north');
    await expect.poll(() => stage.harness((h) => h.box()?.text)).toContain('level 15');
    await stage.harness((h) => h.answer(0));
    await expect(page.locator('.lv .n')).toHaveText('15');
    await expect(page.locator('.rise')).toHaveCount(0);
    await expect(page.locator('.foot')).not.toContainText('Level up');
    expect(stage.errors).toEqual([]);
  });

  test('with no level waiting L says nothing', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(row(page)).toContainText('One-Handed');
    await page.keyboard.press('KeyL');
    await tap(stage, 'north');
    expect(await acts(stage)).toEqual([]);
  });
});

test.describe('skills: pad and mouse', () => {
  test('the pad: A into the tree, the d-pad between stars, the shoulders between skills, B back and out', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    await tap(stage, 'rightShoulder');
    await expect(title(page)).toHaveText('Archery');
    await tap(stage, 'leftShoulder');
    await expect(title(page)).toHaveText('One-Handed');
    await expect(stars(page)).toHaveCount(10);
    await tap(stage, 'south');
    await expect(inTree(page)).toHaveCount(1);
    await tap(stage, 'dpadUp');
    await expect(star(page)).toHaveAttribute('aria-label', /^Fighting Stance/);
    await tap(stage, 'dpadLeft');
    await expect(star(page)).toHaveAttribute('aria-label', /^Hack and Slash/);
    await tap(stage, 'south');
    await expect(question(page)).toHaveCount(1);
    await tap(stage, 'south');
    expect(await acts(stage)).toEqual(['take|OneHanded|2']);
    await tap(stage, 'rightShoulder');
    await expect(title(page)).toHaveText('Archery');
    await expect(inTree(page)).toHaveCount(1);
    await tap(stage, 'east');
    await expect(inTree(page)).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await tap(stage, 'east');
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('the mouse: a star, the question, a group, a row and the hints', async ({ page }) => {
    const stage = await open(page, 'typical');
    await expect(stars(page)).toHaveCount(10);
    const hack = page.locator('.tree .node[data-id="2"]');
    await hack.click();
    await expect(inTree(page)).toHaveCount(1);
    await expect(star(page)).toHaveAttribute('aria-label', /^Hack and Slash/);
    await expect(question(page), 'a click from the list chooses the star').toHaveCount(0);
    await hack.click();
    await expect(question(page)).toHaveCount(1);
    await question(page).getByRole('button', { name: 'Back' }).click();
    await expect(question(page)).toHaveCount(0);
    expect(await acts(stage)).toEqual([]);
    await hack.click();
    await question(page).getByRole('button', { name: 'Take perk' }).click();
    expect(await acts(stage)).toEqual(['take|OneHanded|2']);
    await page.locator('.foot').getByText('Skills', { exact: true }).click();
    await expect(inTree(page)).toHaveCount(0);
    await tabs(page).filter({ hasText: 'Mage' }).click();
    await expect(tab(page)).toHaveText('Mage');
    await expect(rows(page)).toHaveCount(6);
    await rows(page).filter({ hasText: 'Restoration' }).click();
    await expect(title(page)).toHaveText('Restoration');
    await expect(inTree(page), 'a click on a skill goes to its perks').toHaveCount(1);
    await page.locator('.foot').getByText('Skills', { exact: true }).click();
    await page.locator('.foot').getByText('Close', { exact: true }).click();
    await expect.poll(() => isUp(stage)).toBe(false);
  });
});

test.describe('skills: what the game may send', () => {
  test('beast: one skill with no level has no groups, and its tree is walked like any other', async ({ page }) => {
    const stage = await open(page, 'beast');
    await expect(rows(page)).toHaveCount(1);
    await expect(tabs(page)).toHaveCount(0);
    await expect(row(page).locator('.level')).toHaveText('');
    await expect(page.locator('.sky .rank')).toHaveCount(0);
    await expect(stars(page).first()).toBeVisible();
    await press(page, 'KeyE', 'KeyW');
    await expect(star(page)).toHaveCount(1);
    await expect(inTree(page)).toHaveCount(1);
    expect(stage.errors).toEqual([]);
  });

  test('empty: with nothing from the game the page says so, takes any key, and closes', async ({ page }) => {
    const stage = await open(page, 'empty');
    await expect(page.getByText('No skills.')).toBeVisible();
    await press(page, 'KeyE', 'KeyS', 'KeyD', 'KeyR', 'KeyL', 'PageDown');
    await tap(stage, 'south', 'rightShoulder', 'west', 'north');
    expect(await said(stage)).toEqual(['skills']);
    expect(stage.errors).toEqual([]);
    await page.keyboard.press('Tab');
    await expect.poll(() => isUp(stage)).toBe(false);
  });

  test('stress: a skill the game does not list falls to the first, and the other groups are one', async ({ page }) => {
    const stage = await open(page, 'stress');
    await expect(row(page)).toContainText('Smithing');
    expect(await pointed(stage)).toBe('Smithing');
    await expect(tabs(page)).toHaveText(['All', 'Warrior', 'Mage', 'Thief', 'Other']);
    await expect(page.locator('.list .count')).toHaveText('46');
    expect(stage.errors).toEqual([]);
  });

  test('stress: a skill with no perks says so, and accept does not go into a tree', async ({ page }) => {
    const stage = await open(page, 'stress');
    await expect(row(page)).toContainText('Smithing');
    await press(page, ...Array(22).fill('KeyS'));
    await expect(title(page)).toHaveText('Thaumaturgy');
    await expect(page.getByText('No perks.')).toBeVisible();
    await page.keyboard.press('KeyE');
    await expect(inTree(page)).toHaveCount(0);
    await expect(page.locator('.foot')).not.toContainText('Perks');
    expect(await acts(stage)).toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  test('stress: the big tree is drawn whole inside the screen, and the keys cross it', async ({ page }) => {
    const stage = await open(page, 'stress');
    await expect(row(page)).toContainText('Smithing');
    await press(page, ...Array(14).fill('KeyS'));
    await expect(title(page)).toHaveText('Destruction');
    await expect.poll(() => stars(page).count()).toBeGreaterThan(40);
    const box = await page.locator('.sky .stars').boundingBox();
    const outside = await stars(page).evaluateAll(
      (all, sky) =>
        all.filter((one) => {
          const at = one.getBoundingClientRect();
          return at.left < sky.x - 1 || at.top < sky.y - 1 || at.right > sky.x + sky.width + 1 || at.bottom > sky.y + sky.height + 1;
        }).length,
      box,
    );
    expect(outside).toBe(0);
    await page.keyboard.press('KeyE');
    const seen = new Set();
    for (const code of ['KeyW', 'KeyW', 'KeyA', 'KeyW', 'KeyD', 'KeyD', 'KeyS']) {
      await page.keyboard.press(code);
      seen.add(await star(page).getAttribute('data-id'));
    }
    expect(seen.size).toBeGreaterThan(3);
    expect(stage.errors).toEqual([]);
  });

  test('stress: nothing leaves the screen, and the game\'s markup is never run', async ({ page }) => {
    const stage = await open(page, 'stress');
    await expect(row(page)).toContainText('Smithing');
    for (const keys of [[], ['KeyE'], ['Tab', 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE'], ['PageDown'], ['PageDown']]) {
      await press(page, ...keys);
      await expect(card(page)).toBeVisible();
      for (const part of ['.list', '.sky', '.side', '.side .card .panel', '.foot']) await expect(page.locator(part).first()).toBeInViewport({ ratio: 1 });
      expect(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth && document.documentElement.scrollHeight <= window.innerHeight)).toBe(true);
      expect(await page.locator('.menu font, .menu b, .menu i, .menu script, .menu img:not([src*="/shared/"])').count()).toBe(0);
    }
    expect(stage.errors).toEqual([]);
  });
});

// The UI scale (--ls-scale, which Core sends with the theme): the menu's frame (the list, the sky and the side,
// and the box the stars stand in) is in full units of a 1080-line screen at any scale, and what is in it
// (icons, stars, words) is drawn at the scale.
test('skills: the frame keeps its size at any UI scale, and what is in it follows the scale', async ({ page }) => {
  const seen = {};
  for (const scale of [1, 0.8]) {
    await open(page, 'typical', { scale });
    await expect(stars(page)).toHaveCount(10);
    await page.waitForTimeout(450); // the entrance
    const full = page.viewportSize().height / 1080;
    const box = (selector) => page.locator(selector).first().evaluate((element) => element.getBoundingClientRect().toJSON());
    const [list, side, sky, icon, node] = await Promise.all(['.list', '.side', '.sky .stars', '.of .art', '.tree .node'].map(box));
    const near = (actual, expected, what) => expect(Math.abs(actual - expected), what).toBeLessThanOrEqual(1);
    near(list.x, 64 * full, 'the list\'s left edge');
    near(list.width, 520 * full, 'the list\'s width');
    near(side.width, 470 * full, 'the side\'s width');
    near(icon.width, 92 * full * scale, 'the skill\'s icon');
    seen[scale] = { sky, node };
  }
  expect(Math.abs(seen[0.8].sky.width - seen[1].sky.width), 'the stars\' box is as wide at either scale').toBeLessThanOrEqual(1);
  expect(seen[0.8].node.width / seen[1].node.width, 'a star is drawn at the scale').toBeCloseTo(0.8, 1);
});
