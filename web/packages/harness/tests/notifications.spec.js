// The notifications on the stage: the game's lines are drawn, each with its number and its kind, the settings
// reach the page, and the view goes when the page says its last line has left.
import { readFileSync } from 'node:fs';
import { expect, test } from '@playwright/test';
import { openStage } from './stage.js';

const fixture = JSON.parse(readFileSync(new URL('../fixtures/notifications.json', import.meta.url), 'utf8'));
const data = (scenario) => fixture.scenarios[scenario].data;

// The settings as the plugin sends them when the player has changed nothing.
const defaults = { holdMs: 5000, openMs: 620, closeMs: 560, rowInMs: 240, rowOutMs: 200, moveMs: 240, maxRows: 3 };

const settingsSent = (stage) => stage.harness((h) => h.received('settings').map((text) => JSON.parse(text)));

test.describe('notifications', () => {
  test('the lines the game sends are drawn, each sent with its number', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'typical');
    for (const line of data('typical').lines) await expect(stage.frame.getByText(line, { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.received('notify'))).toEqual([
      '1|added|Iron Sword Added',
      '2|added|Gold (25) Added',
      '3||Bleak Falls Barrow added to your map.',
    ]);
    expect(await settingsSent(stage), 'the settings come once, before the first line').toEqual([defaults]);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('a line, an item added and the same line again each join the list', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'typical');
    await stage.harness((h) => h.event('line'));
    await expect(stage.frame.getByText('Lockpick (3) Added', { exact: true })).toBeVisible();

    await stage.harness((h) => h.event('item'));
    await expect(stage.frame.getByText('Dragon Bone (3) Added', { exact: true })).toBeVisible();

    await stage.harness((h) => h.event('again'));
    await expect(stage.frame.getByText('Dragon Bone (3) Added', { exact: true })).toHaveCount(2);
    expect(await stage.harness((h) => h.received('notify').slice(-2))).toEqual(['5|added|Dragon Bone (3) Added', '6|added|Dragon Bone (3) Added']);
  });

  test('the page says idle with the number of its last line, and the plugin hides the view', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'quick');
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['5']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);

    // A line after that shows the view again, and the page answers for it in turn.
    await stage.harness((h) => h.event('line'));
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    expect(await stage.harness((h) => h.received('notify').at(-1))).toBe('6||Autosaving...');
    await expect.poll(() => stage.harness((h) => h.sent('idle'))).toEqual(['5', '6']);
    await expect.poll(() => stage.harness((h) => h.isUp())).toBe(false);
  });

  test('a burst of ten arrives as ten lines, and no more are drawn than the settings allow', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'typical');
    await stage.harness((h) => h.event('burst'));
    expect(await stage.harness((h) => h.received('notify').length)).toBe(13);

    const more = data('typical').more;
    // The three newest stay, once the lines they pushed out have faded.
    const drawn = async () => {
      const text = await stage.frame.locator('body').innerText();
      return [...data('typical').lines, ...more].filter((line) => text.includes(line));
    };
    await expect.poll(drawn).toEqual(more.slice(7, 10));
  });

  test('stress: of 60 lines at once only the newest three are drawn', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'stress');
    const lines = data('stress').lines;
    expect(await stage.harness((h) => h.received('notify').length)).toBe(60);
    // The newest: its tag-like "<unknown>" is dropped, as the game's movie drops a tag it does not know.
    await expect(stage.frame.locator('.notice').last()).toHaveText(/The Elder Scroll \(Dragon\)"\s+100% & more$/);

    const text = await stage.frame.locator('body').innerText();
    const newest = lines.slice(57);
    const kept = lines.slice(0, 57).filter((line) => line && !newest.includes(line) && text.includes(line));
    expect(kept, 'the 57 older lines have gone').toEqual([]);
    // A pipe in the text is the text's own: the message is cut at its first two only.
    expect(text).toContain(lines[57]);
  });

  test("a line's markup is drawn as the game draws it: coloured, bold, italic, and never shown or run", async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'typical');
    await stage.harness((h) => h.event('learned'));
    const notice = stage.frame.locator('.notice', { hasText: 'Sparks' });
    await expect(notice.locator('.text')).toHaveText('New Spell Learned: Sparks');
    await expect(notice.locator('.run').first()).toHaveCSS('color', 'rgb(99, 255, 100)');
    await expect(stage.frame.locator('body')).not.toContainText('<font');

    // The stress lines: a colour, bold, italic and entities; no tag is shown and nothing is made of one.
    const stress = await openStage(page, 'notifications', 'stress');
    const warning = stress.frame.locator('.notice', { hasText: 'Survival' }).first();
    await expect(warning.locator('.text')).toHaveText(/^Warning: your Survival needs are critical\.\s+Eat, drink & sleep/);
    await expect(warning.locator('.run', { hasText: 'Warning:' })).toHaveCSS('color', 'rgb(255, 64, 64)');
    await expect(warning.locator('.run.bold')).toHaveText('Survival');
    await expect(warning.locator('.run.italic')).toHaveText('critical');
    expect(await stress.frame.locator('.notice b, .notice i, .notice font').count()).toBe(0);
    await expect(stress.frame.locator('body')).not.toContainText('&amp;');
  });

  test('a settings change is sent as whole numbers inside the range the page can draw', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'stress');
    await stage.harness((h) => h.event('settings'));
    expect((await settingsSent(stage)).at(-1)).toEqual({ ...defaults, holdMs: 60000, openMs: 0, moveMs: 13, maxRows: 3 });
  });

  test('a changed hold time is the one a new line stays for', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'held');
    await expect(stage.frame.getByText('Potion of Minor Healing (2) Added', { exact: true })).toBeVisible();
    expect((await settingsSent(stage))[0].holdMs).toBe(60000);

    await stage.harness((h) => h.event('settings'));
    expect((await settingsSent(stage)).at(-1)).toEqual({ ...defaults, holdMs: 1500, maxRows: 3 });
    await stage.harness((h) => h.event('line'));
    await expect(stage.frame.getByText('Lockpick (3) Added', { exact: true })).toBeVisible();

    // The new line leaves after a second and a half. The ones that came under the old setting stay.
    await expect(stage.frame.getByText('Lockpick (3) Added', { exact: true })).toHaveCount(0);
    await expect(stage.frame.getByText('Potion of Minor Healing (2) Added', { exact: true })).toBeVisible();
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  test('switched off, the view is hidden and the lines are the game\'s; switched on, it takes them again', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'typical');
    await stage.harness((h) => h.event('off'));
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('line'));
    expect(await stage.harness((h) => h.received('notify').length), 'nothing is sent while it is off').toBe(3);
    expect(await stage.harness((h) => h.isUp())).toBe(false);

    await stage.harness((h) => h.event('on'));
    expect(await settingsSent(stage), 'the settings are sent again').toEqual([defaults, defaults]);
    await stage.harness((h) => h.event('line'));
    expect(await stage.harness((h) => h.received('notify').at(-1))).toBe('4||You cannot fast travel when enemies are nearby.');
    expect(await stage.harness((h) => h.isUp())).toBe(true);
    await expect(stage.frame.getByText('You cannot fast travel when enemies are nearby.', { exact: true })).toBeVisible();
  });

  test('empty: the view stays hidden until a line comes, and a line with no text is still a line', async ({ page }) => {
    const stage = await openStage(page, 'notifications', 'empty');
    expect(await stage.harness((h) => h.isUp())).toBe(false);
    expect(await stage.harness((h) => h.received('notify'))).toEqual([]);

    await stage.harness((h) => h.event('line'));
    expect(await stage.harness((h) => h.received('notify'))).toEqual(['1||']);
    expect(await stage.harness((h) => h.isUp())).toBe(true);
  });

  // The UI scale (the theme's scale, ?scale= on the stage): where the column stands and how wide it is stay, in full units of a 1080-line screen at
  // any scale; what is in it is drawn at the scale.
  test('at a smaller UI scale the column stands where it did, and the lines in it are smaller', async ({ page }) => {
    const measure = async (scale) => {
      await openStage(page, 'notifications', 'typical', { scale });
      await expect(page.locator('.notice').first()).toBeVisible();
      return page.evaluate(() => {
        const window_ = getComputedStyle(document.querySelector('.window'));
        const notice = getComputedStyle(document.querySelector('.notice'));
        return { unit: innerHeight / 1080, top: parseFloat(window_.top), left: parseFloat(window_.left), width: parseFloat(window_.width), text: parseFloat(notice.fontSize), height: parseFloat(notice.minHeight) };
      });
    };
    const full = await measure('1');
    const small = await measure('0.8');
    for (const at of [full, small]) {
      expect(at.top).toBeCloseTo(56 * at.unit, 1);
      expect(at.left).toBeCloseTo(56 * at.unit, 1);
      expect(at.width).toBeCloseTo(470 * at.unit, 1);
    }
    expect(small.text / full.text).toBeCloseTo(0.8, 2);
    expect(small.height / full.height).toBeCloseTo(0.8, 2);
  });
});
