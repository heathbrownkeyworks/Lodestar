// The Tab menu on its stand-in: the compass and the game's four menus, Lodestar's own list behind the star,
// and the notification history. Lodestar's settings are in the Journal (tests/journal.spec.js).
import { expect, test } from '@playwright/test';
import { openStage, said } from './stage.js';

const isUp = (stage) => stage.harness((h) => h.isUp());
const notes = (stage) => stage.harness((h) => h.log.filter((e) => e.way === 'note').map((e) => e.text));
const lastUpdate = async (stage) => JSON.parse((await stage.harness((h) => h.received('update'))).at(-1));
const press = async (page, ...keys) => {
  for (const key of keys) await page.keyboard.press(key);
};
// The hints at the foot.
const hints = (page) => page.locator('.hints .label:visible').allTextContents();
const sizes = [{ width: 1920, height: 1080 }, { width: 1280, height: 720 }, { width: 3440, height: 1440 }];
// Is every one of these inside the screen, and above the bar at the foot?
const onScreen = (page, selector) =>
  page.evaluate((selector) => {
    const bar = document.querySelector('.foot .bar').getBoundingClientRect();
    return [...document.querySelectorAll(selector)]
      .filter((element) => element.offsetWidth)
      .every((element) => {
        const box = element.getBoundingClientRect();
        return box.left >= 0 && box.top >= 0 && box.right <= window.innerWidth && box.bottom <= bar.top + 1;
      });
  }, selector);

test.describe('hub', () => {
  test('shows the four menus, the date and the level', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    for (const text of ['Skills', 'Magic', 'Items', 'Map']) await expect(page.getByText(text, { exact: true })).toBeVisible();
    await expect(page.getByText('Morndas, 9:42 AM, 17th of Last Seed, 4E 201')).toBeVisible();
    await expect(page.getByText('14', { exact: true })).toBeVisible();
    await expect(page.getByText('Level up')).toHaveCount(0);
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({
      level: 14,
      progress: 263 / 425,
      levelUp: false,
      cheats: true,
      date: 'Morndas, 9:42 AM, 17th of Last Seed, 4E 201',
    });
  });

  test('a level that waits to be taken is marked on Skills', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'levelUp');
    await expect(page.getByText('Level up')).toBeVisible();
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toMatchObject({ level: 27, progress: 1, levelUp: true });
  });

  for (const [key, control, id, opens] of [
    ['KeyW', 'dpadUp', 'skills', 'the Skills menu'],
    ['KeyA', 'dpadLeft', 'magic', 'the Magic menu'],
    ['KeyD', 'stickRight', 'items', 'the Inventory'],
    ['KeyS', 'stickDown', 'map', 'the Map'],
  ]) {
    test(`a direction opens ${id}, on the keyboard and on the pad`, async ({ page }) => {
      let stage = await openStage(page, 'hub', 'typical');
      await page.keyboard.press(key);
      expect(await said(stage)).toEqual([`open|${id}`]);
      expect(await notes(stage)).toContain(`the game opens ${opens}`);
      expect(await isUp(stage), 'the menu that opens takes the Tab menu with it').toBe(false);

      stage = await openStage(page, 'hub', 'typical');
      await stage.harness((h, pad) => h.input.tap(pad), control);
      expect(await said(stage)).toEqual([`open|${id}`]);
      expect(await isUp(stage)).toBe(false);
    });
  }

  test('cancel asks the game to close; Escape and B end the menu in the host', async ({ page }) => {
    let stage = await openStage(page, 'hub', 'typical');
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['close']);
    expect(await isUp(stage)).toBe(false);

    stage = await openStage(page, 'hub', 'typical');
    await page.keyboard.press('Escape');
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(false);

    stage = await openStage(page, 'hub', 'typical');
    await stage.harness((h) => h.input.tap('east'));
    expect(await said(stage)).toEqual([]);
    expect(await isUp(stage)).toBe(false);
  });

  test("behind the star the page holds Escape: it steps back, and ends the menu only from the compass", async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await page.keyboard.press('KeyE');
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1']);
    await page.keyboard.press('KeyW');
    expect(await said(stage), 'a direction opens nothing behind the star').toEqual([]);

    await page.keyboard.press('Escape');
    expect(await isUp(stage)).toBe(true);
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1', '0']);
    await page.keyboard.press('KeyW');
    expect(await said(stage)).toEqual(['open|skills']);
  });

  test('the pad behind the star: A opens the list and a screen, B steps back one at a time', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await stage.harness((h) => {
      h.input.tap('south'); // the list
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['history']);
    await expect(page.getByText('Lockpick (3) Added')).toBeVisible();

    await stage.harness((h) => h.input.tap('east')); // back to the list
    await expect(page.getByText('Lockpick (3) Added')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    await stage.harness((h) => h.input.tap('east')); // back to the compass
    expect(await isUp(stage)).toBe(true);
    await stage.harness((h) => h.input.tap('east')); // the host ends the menu
    expect(await isUp(stage)).toBe(false);
    expect(await said(stage)).toEqual(['history']);
  });

  test("the list has the history, the Character Sheet, the followers' sheets, RaceMenu and the two Cheat Menu rows, with no settings, and cancel steps back without closing", async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE');
    await expect(page.getByText('Notification history', { exact: true })).toHaveCount(1);
    await expect(page.getByText('Character Sheet', { exact: true })).toHaveCount(1);
    await expect(page.getByText('Follower Character Sheets', { exact: true })).toHaveCount(1);
    await expect(page.getByText('RaceMenu', { exact: true })).toHaveCount(1);
    await expect(page.getByText('Settings', { exact: true })).toHaveCount(0);
    await press(page, 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE'); // up goes round the six rows to the history again
    expect(await said(stage)).toEqual(['history']);
    await press(page, 'Tab', 'KeyE');
    expect(await said(stage)).toEqual(['history', 'history']);
    await press(page, 'Tab', 'Tab'); // back to the list, back to the compass
    expect(await isUp(stage)).toBe(true);
    await page.keyboard.press('Tab');
    expect(await said(stage)).toEqual(['history', 'history', 'close']);
  });

  test('character: the page asks, and draws the character, the fight and the eighteen skills', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyS', 'KeyE');
    expect(await said(stage)).toEqual(['character']);
    const sheet = page.locator('.character');
    await expect(sheet.locator('.name')).toHaveText('Lana');
    await expect(sheet.locator('.plaque b')).toHaveText('63');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    await expect(sheet.locator('.dial')).toHaveCount(6);
    await expect(sheet.locator('.vital')).toHaveCount(4);
    await expect(sheet.getByText('Daedric Bow of the Inferno')).toBeVisible();
    // Poison is over its cap: the ring says the cap, and what is over under it.
    await expect(sheet.getByText('139% before the cap')).toBeVisible();
    expect(await hints(page)).toContain('Factions');
  });

  test('character: Q and E, left and right, and a tab go between Statistics and Factions; cancel steps back', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyS', 'KeyE');
    const sheet = page.locator('.character');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    // The sheet takes keys from the task after it came up (the E that opened it is not its own); the stand-in
    // answers within that same key press, faster than a hand can press again.
    await page.waitForTimeout(100);
    await press(page, 'KeyE');
    await expect(sheet.locator('.hold')).toHaveCount(9);
    await expect(sheet.locator('.hold.earned')).toHaveCount(8);
    await expect(sheet.locator('.prince')).toHaveCount(16);
    await expect(sheet.locator('.prince.earned')).toHaveCount(13);
    await expect(sheet.locator('.guild')).toHaveCount(10);
    await expect(sheet.getByText('Guild Master')).toBeVisible();
    await press(page, 'KeyQ');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    await press(page, 'KeyD');
    await expect(sheet.locator('.hold')).toHaveCount(9);
    await page.getByRole('tab', { name: /Statistics/ }).click();
    await expect(sheet.locator('.skill')).toHaveCount(18);
    await press(page, 'Tab'); // back to the list
    await expect(page.locator('.character')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    expect(await said(stage)).toEqual(['character']);
  });

  test('character: on the pad (typed as keys), the d-pad goes between the tabs and B steps back', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await stage.harness((h) => {
      h.input.tap('south');
      h.input.tap('dpadDown');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['character']);
    await stage.harness((h) => h.input.tap('dpadRight'));
    await expect(page.locator('.hold')).toHaveCount(9);
    await stage.harness((h) => h.input.tap('dpadLeft'));
    await expect(page.locator('.skill')).toHaveCount(18);
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.locator('.character')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
  });

  test('character: empty and stress keep inside the screen at every size', async ({ page }) => {
    for (const scenario of ['empty', 'stress', 'levelUp']) {
      for (const size of sizes) {
        await page.setViewportSize(size);
        await openStage(page, 'hub', scenario);
        await press(page, 'KeyE', 'KeyS', 'KeyE');
        await expect(page.locator('.character .skill')).toHaveCount(18);
        await page.waitForTimeout(400);
        const at = `${scenario} ${size.width}x${size.height}`;
        expect(await onScreen(page, '.character .panel, .character .skill, .character .dial, .character .weapon'), `statistics ${at}`).toBe(true);
        await press(page, 'KeyE');
        await expect(page.locator('.character .hold')).toHaveCount(9);
        await page.waitForTimeout(400);
        expect(await onScreen(page, '.character .panel, .character .guild, .character .hold, .character .prince'), `factions ${at}`).toBe(true);
      }
    }
  });

  // The followers' sheets: the third row of the list.
  const openFollowers = (page) => press(page, 'KeyE', 'KeyS', 'KeyS', 'KeyE');

  test("followers: the page asks, and draws a row of the followers over the first one's sheet, with nothing that is the player's alone", async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await openFollowers(page);
    expect(await said(stage)).toEqual(['followers']);
    const sheet = page.locator('.character');
    await expect(sheet.getByText('Follower Character Sheets', { exact: true })).toBeVisible();
    await expect(sheet.locator('.party .one')).toHaveCount(3);
    await expect(sheet.locator('.party .one.picked .name')).toHaveText('Aela the Huntress');
    await expect(sheet.locator('.hero .name')).toHaveText('Aela the Huntress');
    await expect(sheet.locator('.plaque b')).toHaveText('30');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    // Under each skill its level out of 100, and the three best lit.
    await expect(sheet.locator('.skill-bar')).toHaveCount(18);
    await expect(sheet.locator('.skill.best')).toHaveCount(3);
    await expect(sheet.locator('.tally')).toHaveCount(0);
    await expect(sheet.locator('.next')).toHaveCount(0);
    await expect(sheet.locator('.likeness')).toHaveCount(1);
    await expect(sheet.locator('.party.compact')).toHaveCount(0);
    await expect(sheet.getByRole('tab', { name: /Spells/ })).toHaveCount(1);
    await expect(sheet.getByRole('tab', { name: /Factions/ })).toHaveCount(0);
    expect(await hints(page)).toEqual(expect.arrayContaining(['Follower', 'Spells']));
    expect(stage.errors).toEqual([]);
  });

  test('followers: left and right and a click go from follower to follower; Q, E, up and down between Statistics and Spells, which lists their spells by school', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await openFollowers(page);
    const sheet = page.locator('.character');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    await page.waitForTimeout(100);
    await press(page, 'KeyD');
    await expect(sheet.locator('.hero .name')).toHaveText('Lydia');
    await expect(sheet.getByText('Steel Sword')).toBeVisible();
    await press(page, 'KeyA', 'KeyA');
    await expect(sheet.locator('.hero .name')).toHaveText('Serana');
    await sheet.locator('.party .one', { hasText: 'Aela' }).click();
    await expect(sheet.locator('.hero .name')).toHaveText('Aela the Huntress');
    await press(page, 'KeyE');
    // Aela: a healing spell and a power; the five schools and Powers.
    await expect(sheet.locator('.spells .column')).toHaveCount(6);
    await expect(sheet.locator('.spells .spell')).toHaveCount(2);
    await expect(sheet.locator('.column', { hasText: 'Restoration' }).getByText('Healing')).toBeVisible();
    await expect(sheet.locator('.column', { hasText: 'Restoration' }).getByText('13 a second')).toBeVisible();
    await expect(sheet.locator('.column', { hasText: 'Powers' }).getByText('Beast Form')).toBeVisible();
    await expect(sheet.locator('.column', { hasText: 'Illusion' }).getByText('None')).toBeVisible();
    await press(page, 'KeyD'); // the tab stays as the follower changes
    await expect(sheet.locator('.party .one.picked .name')).toHaveText('Lydia');
    await expect(sheet.getByText('No spells.')).toBeVisible();
    await press(page, 'KeyD');
    // Serana: Destruction the longest of her schools.
    await expect(sheet.locator('.column', { hasText: 'Destruction' }).locator('.spell')).toHaveCount(15);
    await expect(sheet.locator('.column', { hasText: 'Destruction' }).locator('.many')).toHaveText('15');
    await press(page, 'KeyW');
    await expect(sheet.locator('.skill')).toHaveCount(18);
    await press(page, 'KeyS');
    await expect(sheet.locator('.spells')).toHaveCount(1);
    await press(page, 'Tab');
    await expect(page.locator('.character')).toHaveCount(0);
    expect(await isUp(stage)).toBe(true);
    expect(await said(stage)).toEqual(['followers']);
  });

  test("followers: on the pad, the d-pad's left and right go between followers and up and down between the tabs", async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await stage.harness((h) => {
      h.input.tap('south');
      h.input.tap('dpadDown');
      h.input.tap('dpadDown');
      h.input.tap('south');
    });
    expect(await said(stage)).toEqual(['followers']);
    await stage.harness((h) => h.input.tap('dpadRight'));
    await expect(page.locator('.hero .name')).toHaveText('Lydia');
    await stage.harness((h) => h.input.tap('dpadDown'));
    await expect(page.locator('.spells')).toHaveCount(1);
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.locator('.character')).toHaveCount(0);
  });

  test('followers: with no one following, the sheet says so, and one follower has no hint to change follower', async ({ page }) => {
    await openStage(page, 'hub', 'empty');
    await openFollowers(page);
    await expect(page.getByText('No one is following you.')).toBeVisible();
    await expect(page.locator('.character .tabs')).toHaveCount(0);
    await openStage(page, 'hub', 'levelUp');
    await openFollowers(page);
    await expect(page.locator('.hero .name')).toHaveText('Lydia');
    expect(await hints(page)).not.toContain('Follower');
  });

  test('followers: twenty are their portraits alone, with which of how many, and the one shown stays in sight', async ({ page }) => {
    await openStage(page, 'hub', 'stress');
    await openFollowers(page);
    const sheet = page.locator('.character');
    await expect(sheet.locator('.party.compact .one')).toHaveCount(20);
    await expect(sheet.locator('.party .who')).toHaveCount(0);
    await expect(sheet.locator('.which')).toHaveText('1 of 20');
    await page.waitForTimeout(100);
    await press(page, 'KeyA'); // round to the last
    await expect(sheet.locator('.which')).toHaveText('20 of 20');
    await expect(sheet.locator('.hero .name')).toHaveText('Njada Stonearm');
    const inSight = await page.evaluate(() => {
      const strip = document.querySelector('.party .strip').getBoundingClientRect();
      const one = document.querySelector('.one.picked').getBoundingClientRect();
      return one.left >= strip.left - 1 && one.right <= strip.right + 1;
    });
    expect(inSight).toBe(true);
  });

  test('followers: stress keeps inside the screen at every size', async ({ page }) => {
    for (const size of sizes) {
      await page.setViewportSize(size);
      await openStage(page, 'hub', 'stress');
      await openFollowers(page);
      await expect(page.locator('.character .skill')).toHaveCount(18);
      await page.waitForTimeout(400);
      const at = `${size.width}x${size.height}`;
      expect(await onScreen(page, '.character .party, .character .which, .character .panel, .character .skill, .character .dial, .character .weapon'), `statistics ${at}`).toBe(true);
      await page.waitForTimeout(100);
      await press(page, 'KeyD', 'KeyD', 'KeyE'); // Serana, and her spells
      await expect(page.locator('.character .spells .column')).toHaveCount(6);
      await page.waitForTimeout(400);
      expect(await onScreen(page, '.character .party, .character .panel, .character .column, .character .column .head'), `spells ${at}`).toBe(true);
      const wide = await page.evaluate(() =>
        [...document.querySelectorAll('.spells .column')].filter((column) => column.scrollWidth > column.clientWidth + 1).length,
      );
      expect(wide, `no spell column runs wider than itself ${at}`).toBe(0);
    }
  });

  test("the player's sheet holds their portrait once it is taken, and their race's icon until then", async ({ page }) => {
    await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyS', 'KeyE');
    await expect(page.locator('.character .likeness')).toHaveCount(1);
    await expect(page.locator('.character .race')).toHaveCount(0);
    await expect(page.locator('.character .medallion .arc')).toHaveCount(1);
    await openStage(page, 'hub', 'empty');
    await press(page, 'KeyE', 'KeyS', 'KeyE');
    await expect(page.locator('.character .race')).toHaveCount(1);
    await expect(page.locator('.character .likeness')).toHaveCount(0);
  });

  test('racemenu: the page asks the game to leave for RaceMenu, once', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    expect(await said(stage)).toEqual(['racemenu']);
    expect(await notes(stage)).toContain('the game closes the Tab menu and opens RaceMenu (showracemenu)');
  });

  test("the star's list ends with the two Cheat Menu rows", async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state.cheats).toBe(true);
    await press(page, 'KeyE');
    const names = await page.locator('.own').innerText();
    const order = ['Character Sheet', 'Follower Character Sheets', 'RaceMenu', 'Cheat Menu - Mod Search', 'Cheat Menu - Item Search'].map((name) => names.indexOf(name));
    expect(order.every((at) => at >= 0)).toBe(true);
    expect(order).toEqual([...order].sort((a, b) => a - b));
    await press(page, 'KeyS', 'KeyS', 'KeyS', 'KeyS', 'KeyE');
    expect(await said(stage)).toEqual(['cheats|mod']);
    expect(await notes(stage)).toContain('the game closes the Tab menu and opens the Cheat Menu on Mod Search');
    expect(await isUp(stage)).toBe(false);
  });

  test('with cheats off they are not there', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'cheatsOff');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state.cheats).toBe(false);
    await press(page, 'KeyE');
    await expect(page.getByText('RaceMenu', { exact: true })).toHaveCount(1);
    await expect(page.getByText('Cheat Menu', { exact: false })).toHaveCount(0);
    await press(page, 'KeyW', 'KeyW', 'KeyW', 'KeyW', 'KeyE'); // up goes round the four rows to the history again
    expect(await said(stage)).toEqual(['history']);
  });

  test('picking Cheat Menu - Item Search sends cheats|item, once', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyW', 'KeyE', 'KeyE'); // up from the history is the last row; a second accept is ignored
    expect(await said(stage)).toEqual(['cheats|item']);
    expect(await notes(stage)).toContain('the game closes the Tab menu and opens the Cheat Menu on Item Search');
  });

  test('history: the page asks, and lists the newest first', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyE');
    expect(await said(stage)).toEqual(['history']);
    const { history } = await lastUpdate(stage);
    expect(history).toHaveLength(9);
    expect(history[0]).toEqual({ text: 'Quicksaving...', when: 'Morndas, 9:41 AM, 17th of Last Seed' });
    expect(history.at(-1)).toEqual({ text: 'Autosaving...', when: 'Morndas, 8:02 AM, 17th of Last Seed' });
    const newest = await page.getByText('Quicksaving...').boundingBox();
    const oldest = await page.getByText('Autosaving...').boundingBox();
    expect(newest.y).toBeLessThan(oldest.y);
    await expect(page.getByText('Morndas, 8:40 AM, 17th of Last Seed', { exact: true })).toBeVisible();
  });

  test('game event: a notification that comes is in the history the next time it is asked for', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyE');
    await stage.harness((h) => {
      h.event('notification');
      h.event('notification');
    });
    await expect(page.getByText('Steel Arrow (12) Added'), 'the page is told nothing').toHaveCount(0);
    await press(page, 'Tab', 'KeyE');
    await expect(page.getByText('Steel Arrow (12) Added')).toBeVisible();
    expect((await lastUpdate(stage)).history).toHaveLength(11);
  });

  test('game event: a level that becomes ready shows the next time the menu comes up', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    await stage.harness((h) => h.event('levelReady'));
    await expect(page.getByText('Level up')).toHaveCount(0);
    await press(page, 'Tab', 'F4');
    await expect(page.getByText('Level up')).toBeVisible();
  });

  test('empty: the level alone, no notifications', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'empty');
    expect(JSON.parse((await stage.harness((h) => h.received('show')))[0]).state).toEqual({ level: 1, cheats: true });
    await expect(page.getByText('1', { exact: true })).toBeVisible();
    await expect(page.locator('.foot .date'), 'no date, so none is drawn').toHaveCount(0);
    await expect(page.locator('.foot .groove'), 'and no measure of the next level').toHaveCount(0);
    await press(page, 'KeyE', 'KeyE');
    await expect(page.getByText('No notifications yet.')).toBeVisible();
    expect((await lastUpdate(stage)).history).toEqual([]);
    expect(await hints(page), 'nothing to scroll').toEqual(['Back']);
  });

  test('stress: 200 notifications scroll with the keys, the pad and PageDown', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'stress');
    await press(page, 'KeyE', 'KeyE');
    expect((await lastUpdate(stage)).history).toHaveLength(200);
    const newest = page.getByText('$SKILL_INCREASED [200]');
    const oldest = page.getByText(/Added \[2\]$/);
    await expect(newest).toBeInViewport();
    await expect(oldest).not.toBeInViewport();

    for (let i = 0; i < 4; i += 1) await page.keyboard.press('KeyS');
    await stage.harness((h) => {
      for (let i = 0; i < 4; i += 1) h.input.tap('dpadDown');
    });
    await expect(newest).not.toBeInViewport();
    for (let i = 0; i < 40; i += 1) await page.keyboard.press('PageDown');
    await expect(oldest).toBeInViewport();
    for (let i = 0; i < 40; i += 1) await page.keyboard.press('PageUp');
    await expect(newest).toBeInViewport();
  });

  test('the compass: each menu has its key, the pad has none, and the bar says what the keys do', async ({ page }) => {
    const stage = await openStage(page, 'hub', 'typical');
    expect(await page.locator('.entry .name > .cap:visible').allTextContents()).toEqual(['W', 'A', 'D', 'S']);
    expect(await hints(page)).toEqual(['Lodestar', 'Close']);

    // The pad's directions are the compass's own: no key by a menu, and a hint for the d-pad.
    await stage.harness((h) => h.input.tap('south'));
    await stage.harness((h) => h.input.tap('east'));
    await expect(page.locator('.entry .name > .cap:visible')).toHaveCount(0);
    expect(await hints(page)).toEqual(['Lodestar', 'Open a menu', 'Close']);
  });

  test('the level: how far the next one is, and a level that waits', async ({ page }) => {
    await openStage(page, 'hub', 'typical');
    await expect(page.locator('.foot .part')).toHaveText('61%');
    const scale = await page.locator('.foot .fill').evaluate((fill) => new DOMMatrix(getComputedStyle(fill).transform).a);
    expect(scale).toBeCloseTo(263 / 425, 3);

    await openStage(page, 'hub', 'levelUp');
    await expect(page.locator('.foot .part')).toHaveText('Ready');
    expect(await page.locator('.foot .fill').evaluate((fill) => new DOMMatrix(getComputedStyle(fill).transform).a)).toBe(1);
  });

  test('the mouse: a menu, the star, a row of the list and the hints are all clicked', async ({ page }) => {
    let stage = await openStage(page, 'hub', 'typical');
    await page.waitForTimeout(700);
    await page.locator('.entry.right').click();
    expect(await said(stage)).toEqual(['open|items']);

    stage = await openStage(page, 'hub', 'typical');
    await page.waitForTimeout(700);
    await page.locator('.star').click();
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1']);
    await page.getByText('Notification history', { exact: true }).click();
    expect(await said(stage)).toEqual(['history']);
    await expect(page.getByText('Lockpick (3) Added')).toBeVisible();

    // Back, one screen at a time, and out.
    const back = page.locator('.hints .hint', { hasText: 'Back' });
    await back.click();
    await expect(page.getByText('Lockpick (3) Added')).toHaveCount(0);
    await back.click();
    expect(await stage.harness((h) => h.sent('__escapecapture'))).toEqual(['0', '1', '0']);
    await page.locator('.hints .hint', { hasText: 'Close' }).click();
    expect(await said(stage)).toEqual(['history', 'close']);
    expect(await isUp(stage)).toBe(false);
  });

  test('history: how many lines there are, and no hint to scroll what all shows', async ({ page }) => {
    await openStage(page, 'hub', 'typical');
    await press(page, 'KeyE', 'KeyE');
    await expect(page.locator('.count')).toHaveText('9 lines, newest first');
    expect(await hints(page)).toEqual(['Back']);

    await openStage(page, 'hub', 'stress');
    await press(page, 'KeyE', 'KeyE');
    await expect(page.locator('.count')).toHaveText('200 lines, newest first');
    expect(await hints(page)).toEqual(['Scroll', 'Page', 'Back']);
    await page.mouse.move(600, 500);
    await page.mouse.wheel(0, 400);
    expect(await page.locator('.log').evaluate((log) => log.scrollTop)).toBeGreaterThan(0);
  });

  test('stress: markup is drawn as written and never run, on every screen', async ({ page }) => {
    await openStage(page, 'hub', 'stress');
    await press(page, 'KeyE', 'KeyE');
    await expect(page.getByText("<font color='#C0392B'>(Stolen)</font>").first()).toBeVisible();
    await expect(page.locator('.sheet font, .sheet i, .sheet b')).toHaveCount(0);
  });

  test('stress: nothing leaves the screen or runs under the bar, on any screen of the page, at three sizes', async ({ page }) => {
    for (const size of sizes) {
      const at = `at ${size.width}x${size.height}`;
      await page.setViewportSize(size);
      await openStage(page, 'hub', 'stress');
      await page.evaluate(() => document.fonts.ready);
      await page.waitForTimeout(700);
      expect(await onScreen(page, '.entry, .entry .name, .entry .tag, .star, .rose'), `the compass ${at}`).toBe(true);
      const foot = await page.evaluate(() => {
        const box = (selector) => document.querySelector(selector).getBoundingClientRect();
        return { bar: box('.foot .bar'), left: box('.foot .left'), hints: box('.foot .hints'), cut: document.querySelector('.foot .date').scrollWidth > document.querySelector('.foot .date').clientWidth };
      });
      expect(foot.cut, `the long date is cut ${at}`).toBe(true);
      expect(foot.bar.bottom, `the bar is on the screen ${at}`).toBeLessThanOrEqual(size.height);
      expect(foot.left.right, `the date and the level end before the hints ${at}`).toBeLessThanOrEqual(foot.hints.left + 1);

      await page.keyboard.press('KeyE');
      await page.waitForTimeout(400);
      expect(await onScreen(page, '.own, .own .row'), `the list ${at}`).toBe(true);

      await page.keyboard.press('KeyE');
      await page.waitForTimeout(500);
      expect(await onScreen(page, '.sheet, .sheet .panel'), `the history ${at}`).toBe(true);
      const wide = await page.evaluate(() => {
        const log = document.querySelector('.log').getBoundingClientRect();
        return [...document.querySelectorAll('.log .line, .log .text, .log .when')]
          .map((element) => element.getBoundingClientRect())
          .filter((box) => box.left < log.left - 1 || box.right > log.right + 1).length;
      });
      expect(wide, `no line is wider than the list ${at}`).toBe(0);
    }
  });
});

// The UI scale (--ls-scale, which Core sends with the theme): the compass (its ring, its rays, where its menus
// stand) and the sheets are the frame, in full units of a 1080-line screen at any scale; the icons and the words
// are drawn at the scale, and a ray still runs from the star to its menu's icon.
test('hub: the compass keeps its size at any UI scale, and its icons follow the scale', async ({ page }) => {
  for (const scale of [1, 0.8]) {
    await openStage(page, 'hub', 'typical', { scale });
    await page.waitForTimeout(600); // the entrance
    const full = page.viewportSize().height / 1080;
    const box = (selector) => page.locator(selector).first().evaluate((element) => element.getBoundingClientRect().toJSON());
    const [star, up, left, rayUp, rayLeft, rose] = await Promise.all(['.star', '.entry.up', '.entry.left', '.ray.up', '.ray.left', '.rose'].map(box));
    const middle = { x: star.x + star.width / 2, y: star.y + star.height / 2 };
    const near = (actual, expected, what) => expect(Math.abs(actual - expected), what).toBeLessThanOrEqual(1);
    near(rose.width, 460 * full, 'the rose');
    near(up.y + up.height / 2, middle.y - 292 * full, 'the menu above');
    near(left.x + left.width / 2, middle.x - 374 * full, 'the menu at the left');
    near(up.width, 128 * full * scale, 'a menu\'s icon');
    near(star.width, 148 * full * scale, 'the star');
    near(rayUp.y, up.y + up.height, 'the ray up meets its icon');
    near(rayUp.y + rayUp.height, middle.y - 78 * full * scale, 'and starts by the star');
    near(rayLeft.x, left.x + left.width, 'the ray at the left meets its icon');
    near(rayLeft.x + rayLeft.width, middle.x - 78 * full * scale, 'and starts by the star');
  }
});
