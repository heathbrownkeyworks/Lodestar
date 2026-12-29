// The HUD in play on the stage: the player's bars, the crosshair, the activation prompt's window and the
// target's bar. Each is a part with a channel of its own; a part with nothing to draw sends an empty text, and
// the view is up while any part has something.
import { expect, test } from '@playwright/test';
import { fileURLToPath } from 'node:url';
import { openStage } from './stage.js';

// What a part was sent last, read: null for an empty text, undefined when it was sent nothing yet.
const last = (stage, channel) =>
  stage.harness((h, name) => {
    const text = h.received(name).at(-1);
    return text === undefined ? undefined : text ? JSON.parse(text) : null;
  }, channel);
const event = (stage, ...ids) => stage.harness((h, list) => list.forEach((id) => h.event(id)), ids);
const up = (stage) => stage.harness((h) => h.isUp());

// A bar is known by where it lies.
const places = {
  Health: '.vital.health',
  Magicka: '.vital.magicka',
  Stamina: '.vital.stamina',
};
const bar = (page, name) => page.locator(`${places[name]} [role=meter]`);
// The prompt's window shows the words of what the crosshair is on now (.now) over a plate of its own; the
// words of what it was on a moment ago (.gone) fade out over them.
const prompt = (page) => page.locator('.say .window > .now .prompt');
// The lines of the prompt's window, as drawn.
const facts = (page) => prompt(page).locator('.fact').allInnerTexts();
const target = (page) => page.locator('.foe .target');
const crosshair = (page) => page.locator('.aim .crosshair');
// The key caps the prompt shows now: the keyboard's or the pad's, never both.
const caps = (page) => page.locator('.say .window > .now .caps').filter({ visible: true }).locator('.cap').allInnerTexts();
// Lengths in units of a 1080-line screen: full units (uf) for where a part stands and how far a bar reaches,
// and units at the UI's scale (Core::kUiScale, sent with the theme) for what is drawn there.
const scale = 0.8;
const units = (page) => {
  const { width, height } = page.viewportSize();
  return { width, height, uf: height / 1080, u: (height / 1080) * scale };
};
// Once everything that was moving has come to rest.
const settled = (page) => page.evaluate(() => Promise.all(document.getAnimations().map((animation) => animation.finished)).then(() => true));

// Has the game do each of the events, and reads the prompt's window as drawn straight after: whether it is
// the window that was there before (same), whether it is going (away), the names of the words it shows now
// and of those fading out over them, and whether its plate is growing or shrinking to new words.
const windowAfter = (page, ...ids) =>
  page.evaluate(async (list) => {
    const before = document.querySelector('.say');
    for (const id of list) window.__harness.event(id);
    await new Promise((done) => setTimeout(done, 0));
    const say = document.querySelector('.say');
    const back = say?.querySelector('.back');
    const names = (selector) => [...document.querySelectorAll(selector)].map((name) => name.textContent);
    return {
      same: !!before && before === say,
      away: !!say?.classList.contains('away'),
      now: names('.say .window > .now .name'),
      gone: names('.say .window > .gone .name'),
      reshaping: !!back && back.getAnimations().some((animation) => animation.transitionProperty === 'transform'),
    };
  }, ids);

test.describe('hud', () => {
  test('a fight: the three bars, the charge of both weapons, and the foe under the crosshair', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'typical');
    expect(await last(stage, 'vitals')).toEqual({
      health: { value: 149, max: 260 },
      magicka: { value: 97, max: 160 },
      stamina: { value: 131, max: 190 },
      left: { value: 640, max: 1000, art: 'dagger' },
      right: { value: 1811, max: 3000, art: 'sword' },
      raceId: 'NordRace',
      level: 27,
      xp: 64,
      style: 'frost',
      name: 'Vulkus',
      file: 'Lodestar/portraits/vulkus-ee94684da3be4918.png',
    });
    for (const [name, now, max] of [
      ['Health', '149', '260'],
      ['Magicka', '97', '160'],
      ['Stamina', '131', '190'],
    ]) {
      await expect(bar(page, name)).toBeVisible();
      await expect(bar(page, name)).toHaveAttribute('aria-valuenow', now);
      await expect(bar(page, name)).toHaveAttribute('aria-valuemax', max);
      await expect(page.locator(`.vital.${name.toLowerCase()} .figures`)).toHaveText(`${now} / ${max}`);
    }
    // Each charge as its weapon's icon and the share left.
    await expect(page.locator('.charge.left img')).toHaveAttribute('src', /dagger\.png$/);
    await expect(page.locator('.charge.left .share')).toHaveText('64%');
    await expect(page.locator('.charge.right img')).toHaveAttribute('src', /sword\.png$/);
    await expect(page.locator('.charge.right .share')).toHaveText('60%');
    // Frost Aperture (default): feathered circular portrait, orbital XP halo arc (no XP% text), level pip, and name.
    await expect(page.locator('.me .face img').first()).toHaveAttribute('src', '../../portraits/vulkus-ee94684da3be4918.png');
    await expect(page.locator('.me .name')).toHaveText('Vulkus');
    await expect(page.locator('.me .level')).toHaveText('27');
    await expect(page.locator('.me [role=meter][aria-label="Experience"]')).toHaveAttribute('aria-valuenow', '64');
    await expect(page.locator('.me .halo path')).toHaveCount(1);
    await expect(page.locator('.me .head')).not.toContainText('XP');

    expect(await last(stage, 'target')).toEqual({ name: 'Draugr Wight', tone: 'foe', art: '', level: 24, value: 312, max: 450 });
    await expect(target(page)).toHaveClass(/foe/);
    await expect(target(page).locator('.word')).toHaveText('Draugr Wight');
    await expect(target(page).locator('.level')).toHaveText('24');
    await expect(target(page).locator('.figures')).toHaveText('312 / 450');
    await expect(target(page).getByRole('meter')).toHaveAttribute('aria-valuenow', '312');

    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: false, seen: 0, word: '' });
    await expect(crosshair(page).locator('.tick')).toHaveCount(4);
    expect(await last(stage, 'rollover'), 'the crosshair is on nothing to use').toBeUndefined();
    await expect(prompt(page)).toHaveCount(0);

    expect(await stage.harness((h) => h.sent().filter((message) => message.channel !== 'core' && message.channel !== 'layout')), 'the page sends nothing but its room (layout.spec.js)').toEqual([]);
    expect(stage.errors).toEqual([]);
  });

  // Magelight hands a message to window[channel](text) when the page's window has a function of that name, and
  // to the page's listeners only when it has none. A channel named as one of the browser's own functions
  // ('prompt', 'find', 'open', 'close', 'print', 'alert') never reaches the page in the game; the fake bridge
  // delivers it all the same, so only this test sees it.
  test('every channel the page is sent reaches it in the game: none is named as a function of the window', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    const channels = await stage.harness((h) => [...new Set(h.log.filter((entry) => entry.way === 'toPage').map((entry) => entry.channel))]);
    const shadowed = await page.evaluate((list) => list.filter((channel) => typeof window[channel] === 'function'), channels);
    expect(shadowed).toEqual([]);
    expect(channels, 'the prompt\'s window was sent').toContain('rollover');
  });

  test('Frost Aperture at the lower left: feathered circular portrait with XP halo, stepped hairline bars, pre-reserved weapon strip', async ({ page }) => {
    await openStage(page, 'hud', 'typical');
    const box = async (name) => bar(page, name).boundingBox();
    const [health, magicka, stamina] = [await box('Health'), await box('Magicka'), await box('Stamina')];
    const aperture = await page.locator('.me .aperture').boundingBox();
    const unit = await page.locator('.unit').boundingBox();
    const { height, uf: u, u: ui } = units(page);
    expect(unit.x).toBeCloseTo(56 * u, 0);
    expect(unit.y + unit.height).toBeCloseTo(height - 56 * u, 0);
    // Circular portrait aperture (88u) at left, bars to its right.
    expect(aperture.width).toBeCloseTo(88 * ui, 0);
    expect(aperture.height).toBeCloseTo(88 * ui, 0);
    expect(aperture.x + aperture.width).toBeLessThan(health.x);
    // Name sits above the bars; level pip sits at the lower-right tangent of the portrait halo.
    const [name, pip] = [await page.locator('.me .name').boundingBox(), await page.locator('.me .pip').boundingBox()];
    expect(name.y + name.height).toBeLessThan(health.y);
    expect(pip.x + pip.width).toBeCloseTo(aperture.x + aperture.width, 0);
    expect(pip.y + pip.height).toBeCloseTo(aperture.y + aperture.height, 0);
    // Health spans 210uf; Magicka and Stamina step back to 174uf, flush at left, Health thicker.
    expect(health.width).toBeCloseTo(210 * u, 0);
    expect(magicka.width).toBeCloseTo(174 * u, 0);
    expect(stamina.width).toBeCloseTo(174 * u, 0);
    expect(magicka.x).toBeCloseTo(health.x, 0);
    expect(stamina.x).toBeCloseTo(health.x, 0);
    expect(health.y + health.height).toBeLessThan(magicka.y);
    expect(magicka.y + magicka.height).toBeLessThan(stamina.y);
    expect(health.height, 'health is the thickest').toBeGreaterThan(magicka.height);
    // Charges sit below Stamina, flush with the bars, clear of the screen's foot.
    const charge = await page.locator('.charge.left').boundingBox();
    expect(charge.y).toBeGreaterThan(stamina.y + stamina.height);
    expect(charge.x).toBeCloseTo(health.x, 0);
    expect(charge.y + charge.height).toBeLessThanOrEqual(height - 56 * u + 1);
  });

  test('Frost Aperture stays where it is as a weapon is put away and drawn: the kit strip keeps its room', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'bow');
    const kit = page.locator('.me .kit');
    await expect(kit).toBeVisible();
    const before = await page.locator('.me .aperture').boundingBox();
    const healthBefore = await bar(page, 'Health').boundingBox();
    await event(stage, 'sheathe');
    await expect(kit).toBeHidden();
    expect(await page.locator('.me .aperture').boundingBox()).toEqual(before);
    expect(await bar(page, 'Health').boundingBox()).toEqual(healthBefore);
    await event(stage, 'draw');
    await expect(kit).toBeVisible();
    expect(await page.locator('.me .aperture').boundingBox()).toEqual(before);
    expect(await bar(page, 'Health').boundingBox()).toEqual(healthBefore);
  });

  test('Chalkline: portrait-free editorial frame with gold XP rule, co-planar Magicka/Stamina, weapon icons and arrows', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'bow');
    await event(stage, 'styleChalkline', 'xpGain');
    expect(await last(stage, 'vitals')).toMatchObject({ style: 'chalkline', xp: 25 });
    await expect(page.locator('.me.chalkline')).toBeVisible();
    await expect(page.locator('.me .face')).toHaveCount(0);
    // Monogram has LV + level + name, and NO XP percentage text beside the name.
    await expect(page.locator('.me .lvl-tag')).toHaveText('LV 33');
    await expect(page.locator('.me .level')).toHaveText('33');
    await expect(page.locator('.me .name')).toHaveText('Vulkus');
    await expect(page.locator('.me .head')).not.toContainText('%');
    await expect(page.locator('.me .hp-figures')).toHaveText('260 / 260');
    // XP rule sits above Health; Magicka and Stamina are co-planar below Health.
    const xpBar = page.locator('.me [role=meter][aria-label="Experience"]');
    await expect(xpBar).toHaveAttribute('aria-valuenow', '25');
    const [xpBox, hpBox, mpBox, spBox] = [
      await xpBar.boundingBox(),
      await bar(page, 'Health').boundingBox(),
      await bar(page, 'Magicka').boundingBox(),
      await bar(page, 'Stamina').boundingBox(),
    ];
    expect(xpBox.y + xpBox.height).toBeLessThan(hpBox.y);
    expect(hpBox.y + hpBox.height).toBeLessThan(mpBox.y);
    expect(mpBox.y).toBeCloseTo(spBox.y, 0);
    expect(mpBox.x + mpBox.width).toBeLessThan(spBox.x);
    // Weapon charge uses bow icon (not L/R) and shifts red when <20%; arrows use arrow icon.
    await expect(page.locator('.charge.right img')).toHaveAttribute('src', /bow\.png$/);
    await expect(page.locator('.charge.right .share')).toHaveText('15%');
    await expect(page.locator('.charge.right')).toHaveClass(/low/);
    await expect(page.locator('.ammo img')).toHaveAttribute('src', /arrow\.png$/);
    await expect(page.locator('.ammo .ammo-name')).toHaveText('Steel Arrow');
    await expect(page.locator('.ammo .share')).toHaveText('34');
    // Zero vertical shift when sheathing/drawing.
    const before = await bar(page, 'Health').boundingBox();
    await event(stage, 'sheathe');
    await expect(page.locator('.ammo')).toBeHidden();
    await expect(page.locator('.charge.right')).toBeHidden();
    expect(await bar(page, 'Health').boundingBox()).toEqual(before);
    // Level-ready XP lights the XP rule and LV tag.
    await event(stage, 'xpReady');
    await expect(xpBar).toHaveAttribute('aria-valuenow', '100');
    await expect(page.locator('.me .xp-rule')).toHaveClass(/ready/);
    await expect(page.locator('.me .lvl-tag')).toHaveClass(/ready/);
    // Switching back to Frost Aperture restores portrait and full gold ring at 100% XP.
    await event(stage, 'styleFrost');
    await expect(page.locator('.me.frost')).toBeVisible();
    await expect(page.locator('.me .pip')).toHaveClass(/ready/);
    await expect(page.locator('.me .halo circle')).toHaveCount(2);
    expect(stage.errors).toEqual([]);
  });

  test('the bars are drawn always, full or not, in a fight or out of one', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    expect(await last(stage, 'vitals')).toEqual({
      health: { value: 260, max: 260 },
      magicka: { value: 160, max: 160 },
      stamina: { value: 190, max: 190 },
      raceId: 'KhajiitRace',
      level: 14,
      xp: 0,
      style: 'frost',
      name: 'Vulkus',
      file: 'Lodestar/portraits/vulkus-ee94684da3be4918.png',
    });
    for (const name of ['Health', 'Magicka', 'Stamina']) await expect(bar(page, name)).toBeVisible();
    await event(stage, 'hit');
    expect((await last(stage, 'vitals')).health).toEqual({ value: 200, max: 260 });
    await event(stage, 'rest', 'later');
    expect((await last(stage, 'vitals')).health, 'full, and still drawn').toEqual({ value: 260, max: 260 });
    await expect(bar(page, 'Health')).toBeVisible();
  });

  test('standing still: the bars fade slowly with the crosshair, and come back at once; a fight keeps them', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    const unit = page.locator('.unit');
    const settled = () =>
      unit.evaluate(async (element) => {
        await Promise.all(element.getAnimations().map((animation) => animation.finished));
        const style = getComputedStyle(element);
        return { opacity: Number(style.opacity), time: style.transitionDuration };
      });
    await event(stage, 'still');
    expect((await last(stage, 'vitals')).still).toBe(true);
    await expect(unit).toHaveClass(/resting/);
    expect(await settled()).toEqual({ opacity: 0, time: '1.6s, 1.6s' });
    await event(stage, 'moves');
    expect((await last(stage, 'vitals')).still).toBeUndefined();
    await expect(unit).not.toHaveClass(/resting/);
    expect(await settled()).toEqual({ opacity: 1, time: '0.34s, 0.62s' });

    await event(stage, 'combat', 'still');
    expect((await last(stage, 'vitals')).still, 'never still in a fight').toBeUndefined();
  });

  test("a weapon's charge and the arrows show only while the weapon is out; a charge nearly spent is red", async ({ page }) => {
    const stage = await openStage(page, 'hud', 'bow');
    expect(await last(stage, 'vitals')).toEqual({
      health: { value: 260, max: 260 },
      magicka: { value: 160, max: 160 },
      stamina: { value: 75, max: 190 },
      right: { value: 220, max: 1500, art: 'bow' },
      ammo: { name: 'Steel Arrow', count: 34 },
      raceId: 'WoodElfRace',
      level: 33,
      xp: 0,
      style: 'frost',
      name: 'Vulkus',
      file: 'Lodestar/portraits/vulkus-ee94684da3be4918.png',
    });
    await expect(page.locator('.charge.right .share')).toHaveText('15%');
    await expect(page.locator('.charge.right')).toHaveClass(/low/);
    await expect(page.locator('.ammo .ammo-name')).toHaveText('Steel Arrow');
    await expect(page.locator('.ammo .share')).toHaveText('34');

    await event(stage, 'shoot');
    await expect(page.locator('.ammo .share')).toHaveText('33');

    await event(stage, 'sheathe');
    const after = await last(stage, 'vitals');
    expect(after.right).toBeUndefined();
    expect(after.ammo).toBeUndefined();
    await expect(page.locator('.ammo')).toBeHidden();
    await expect(page.locator('.charge.right')).toBeHidden();
    await expect(bar(page, 'Stamina')).toBeVisible();
  });

  test('the prompt: the key, the deed, the name with its icon, and what the game says of the thing', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    expect(await last(stage, 'rollover')).toEqual({
      verb: 'Take',
      name: 'Skyforge Steel Sword',
      note: '',
      art: 'sword',
      crime: false,
      stats: [
        { art: 'damage', text: '11' },
        { art: 'weight', text: '9' },
        { art: 'value', text: '70' },
      ],
      facts: [],
      keys: ['KeyE'],
      pad: ['A'],
      device: 'keys',
    });
    await expect(prompt(page).locator('.label')).toHaveText('Take');
    await expect(prompt(page).locator('.name')).toHaveText('Skyforge Steel Sword');
    await expect(prompt(page).locator('.stats')).toHaveText(/11\s*9\s*70/);
    expect(await caps(page)).toEqual(['E']);
    expect(await last(stage, 'crosshair'), 'the crosshair is on something to use').toMatchObject({ on: true });
    await expect(crosshair(page)).toHaveClass(/\bon\b/);
    await expect(prompt(page).locator('.what img')).toHaveAttribute('src', /\/sword\.png$/);
  });

  test('a crime is red, a note is said quietly, a lock is named by its level', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({
      verb: 'Steal',
      name: 'Silver Ingot',
      crime: true,
      facts: [{ art: 'stolen', text: 'Owned by Adrianne Avenicci', tone: 'crime' }],
    });
    await expect(prompt(page)).toHaveClass(/crime/);
    await expect(prompt(page).locator('.fact')).toHaveClass(/is-crime/);

    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Search', name: 'Barrel', note: 'Empty', crime: false, stats: [] });
    await expect(prompt(page)).not.toHaveClass(/crime/);
    await expect(prompt(page).locator('.note')).toHaveText('Empty');
    await expect(prompt(page).locator('.stats')).toHaveCount(0);

    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Unlock', name: 'Strongbox', stats: [], facts: [{ art: 'locked', text: 'Locked · Adept', tone: 'warn' }] });
    await expect(prompt(page).locator('.fact img')).toHaveAttribute('src', /\/locked\.png$/);
    expect(await facts(page)).toEqual(['Locked · Adept']);

    // A number under a label of the game's own with no icon for its kind keeps the label.
    await event(stage, 'look', 'look', 'look', 'look');
    expect((await last(stage, 'rollover')).stats).toEqual([
      { art: '', text: 'Soul 0' },
      { art: 'weight', text: '0.5' },
      { art: 'value', text: '500' },
    ]);
  });

  test('a text with no deed and nothing to press is drawn as the name alone', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await event(stage, ...Array(10).fill('look'));
    expect(await last(stage, 'rollover')).toMatchObject({ verb: '', name: 'Dragonsreach', keys: [], pad: [] });
    await expect(prompt(page).locator('.name')).toHaveText('Dragonsreach');
    await expect(prompt(page).locator('.act')).toHaveCount(0);

    await event(stage, 'lookAway');
    expect(await last(stage, 'rollover')).toBeNull();
    await expect(prompt(page), 'the window fades out').toBeHidden();
    expect(await last(stage, 'crosshair')).toMatchObject({ on: false });
  });

  test('the prompt shows the keyboard key or the control of the pad, whichever is in use', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'pad');
    expect(await last(stage, 'rollover')).toMatchObject({ device: 'pad', keys: ['KeyE'], pad: ['A'] });
    expect(await caps(page)).toEqual(['A']);

    await event(stage, 'padOff');
    expect(await last(stage, 'rollover')).toMatchObject({ device: 'keys' });
    expect(await caps(page)).toEqual(['E']);
  });

  test('sneaking: the eye in place of the ticks, open as far as the game has its own, with the game\'s word', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'sneak');
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: true, seen: 0, word: 'Hidden' });
    await expect(crosshair(page).locator('.eye')).toBeVisible();
    await expect(crosshair(page).locator('.tick')).toHaveCount(0);
    await expect(crosshair(page).locator('.word')).toHaveText('Hidden');

    await event(stage, 'noticed');
    expect(await last(stage, 'crosshair')).toMatchObject({ seen: 0.37, word: 'Hidden' });
    await event(stage, 'noticed', 'noticed');
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: true, seen: 1, word: 'Detected' });
    await expect(crosshair(page)).toHaveClass(/found/);
    await expect(crosshair(page).locator('.word')).toHaveText('Detected');

    // The rollover stays while sneaking.
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Pickpocket', name: 'Nazeem', crime: true });

    await event(stage, 'stand');
    expect(await last(stage, 'crosshair')).toEqual({ on: true, sneak: false, seen: 0, word: '' });
    await expect(crosshair(page).locator('.tick')).toHaveCount(4);
  });

  test('the target: a foe under the crosshair first, then the foe struck last, then anyone else aimed at', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    expect(await last(stage, 'target')).toBeUndefined();
    await expect(target(page)).toHaveCount(0);

    // An elk: a name, and no health.
    await event(stage, 'aim', 'aim');
    expect(await last(stage, 'target')).toEqual({ name: 'Elk', tone: 'calm', art: '', level: 3 });
    await expect(target(page)).toHaveClass(/calm/);
    await expect(target(page).getByRole('meter')).toHaveCount(0);

    // The troll struck keeps the bar while the crosshair is still on the elk.
    await event(stage, 'strike');
    expect(await last(stage, 'target')).toEqual({ name: 'Frost Troll', tone: 'foe', art: '', level: 22, value: 390, max: 460 });
    await expect(target(page).locator('.word')).toHaveText('Frost Troll');

    // Five seconds with no further blow, and the elk has it again.
    await event(stage, 'later', 'later');
    expect(await last(stage, 'target')).toMatchObject({ name: 'Elk' });

    await event(stage, 'strike', 'aimAway');
    expect(await last(stage, 'target')).toMatchObject({ name: 'Frost Troll', value: 320 });
    await event(stage, 'kill');
    expect(await last(stage, 'target'), 'the dead have no bar').toBeNull();
    await expect(target(page)).toHaveCount(0);
  });

  test("a follower's bar is a friend's, with her health; a bystander's is a name", async ({ page }) => {
    const stage = await openStage(page, 'hud', 'follower');
    expect(await last(stage, 'target')).toEqual({ name: 'Lydia', tone: 'friend', art: 'follower', level: 22, value: 144, max: 381 });
    await expect(target(page)).toHaveClass(/friend/);
    await event(stage, 'aim');
    expect(await last(stage, 'target')).toEqual({ name: 'Whiterun Guard', tone: 'calm', art: 'guard', level: 20 });
    await event(stage, 'aim');
    expect(await last(stage, 'target'), 'a sliver of health is not drawn as none').toMatchObject({ name: 'Bandit Chief', tone: 'foe', value: 10, max: 489 });
  });

  test('whoever the prompt names is left to the prompt', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'named');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Talk', name: 'Ysolda' });
    expect(await last(stage, 'target')).toBeUndefined();
    await expect(target(page)).toHaveCount(0);

    // With the prompt switched off the game's own names her, and the target's bar still leaves her be.
    await event(stage, 'promptOff');
    expect(await last(stage, 'rollover')).toBeNull();
    expect(await last(stage, 'target')).toBeUndefined();
  });

  test('each part has a switch of its own', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'typical');
    await event(stage, 'look');
    await expect(prompt(page)).toBeVisible();

    await event(stage, 'vitalsOff');
    expect(await last(stage, 'vitals')).toBeNull();
    await expect(bar(page, 'Health')).toBeHidden();
    await expect(target(page)).toBeVisible();
    await expect(crosshair(page)).toBeVisible();

    await event(stage, 'targetOff');
    await expect(target(page)).toHaveCount(0);
    await event(stage, 'crosshairOff');
    await expect(crosshair(page)).toHaveCount(0);
    await expect(prompt(page), 'the prompt goes on without the crosshair').toBeVisible();
    expect(await up(stage)).toBe(true);

    await event(stage, 'promptOff');
    expect(await last(stage, 'rollover')).toBeNull();
    expect(await up(stage), 'with no part on the view is hidden').toBe(false);

    // With the crosshair and the prompt both off, what the game had said of its target is forgotten: the
    // prompt comes back with the next thing the crosshair is on.
    await event(stage, 'promptOn');
    expect(await last(stage, 'rollover')).toBeNull();
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Take', name: 'Ancient Nord Sword' });
    expect(await up(stage)).toBe(true);

    await event(stage, 'vitalsOn', 'targetOn', 'crosshairOn');
    await expect(bar(page, 'Health')).toBeVisible();
    await expect(target(page)).toBeVisible();
    await expect(crosshair(page)).toBeVisible();
  });

  test('every part switched off: the view never shows and nothing is sent', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'off');
    expect(await up(stage)).toBe(false);
    for (const channel of ['vitals', 'crosshair', 'rollover', 'target']) expect(await stage.harness((h, name) => h.received(name), channel)).toEqual([]);
    await event(stage, 'hit', 'look', 'strike');
    expect(await up(stage)).toBe(false);

    await event(stage, 'targetOn');
    expect(await up(stage)).toBe(true);
    expect(await last(stage, 'target')).toMatchObject({ name: 'Wolf', tone: 'foe' });
    expect(await last(stage, 'vitals')).toBeUndefined();
  });

  test('nothing is drawn while a menu is open, the game is paused or the HUD is off', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'menu');
    expect(await up(stage)).toBe(false);
    await event(stage, 'menuCloses');
    expect(await up(stage)).toBe(true);
    await expect(bar(page, 'Health')).toBeVisible();
    await expect(prompt(page).locator('.name')).toHaveText('Sweet Roll');

    for (const [off, on] of [
      ['menuOpens', 'menuCloses'],
      ['pause', 'resume'],
      ['hudOff', 'hudOn'],
    ]) {
      await event(stage, off);
      expect(await up(stage), off).toBe(false);
      for (const channel of ['vitals', 'crosshair', 'rollover']) expect(await last(stage, channel), `${off}: ${channel}`).toBeNull();
      await event(stage, on);
      expect(await up(stage), on).toBe(true);
      expect(await last(stage, 'vitals')).toMatchObject({ health: { value: 90, max: 260 } });
      expect(await last(stage, 'rollover')).toMatchObject({ name: 'Sweet Roll' });
    }
  });

  test('each part shows only in the HUD modes the game shows its own in', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'horse');
    // In the saddle the game keeps health, magicka and the enemy's bar, and puts the rest away.
    expect(await last(stage, 'vitals')).toEqual({ health: { value: 120, max: 260 }, magicka: { value: 40, max: 160 }, raceId: 'OrcRace', level: 45, xp: 0, style: 'frost', name: 'Vulkus', file: 'Lodestar/portraits/vulkus-ee94684da3be4918.png' });
    expect(await last(stage, 'target')).toMatchObject({ name: 'Wolf', tone: 'foe' });
    expect(await last(stage, 'crosshair')).toBeUndefined();
    expect(await last(stage, 'rollover')).toBeUndefined();

    await event(stage, 'dismount');
    expect(await last(stage, 'vitals')).toMatchObject({ stamina: { value: 60, max: 190 } });
    expect(await last(stage, 'crosshair')).toMatchObject({ on: true, sneak: false });
    expect(await last(stage, 'rollover')).toMatchObject({ name: 'Lavender' });
  });

  test('the game puts its crosshair away: the page draws none, and the prompt stays', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await event(stage, 'gameCrosshairOff');
    expect(await last(stage, 'crosshair')).toBeNull();
    await expect(crosshair(page)).toHaveCount(0);
    await expect(prompt(page)).toBeVisible();
    await event(stage, 'gameCrosshairOn');
    await expect(crosshair(page)).toBeVisible();
  });

  test('a state is sent only when it has changed', async ({ page }) => {
    await page.clock.install({ time: 0 });
    await page.clock.pauseAt(1000);
    const stage = await openStage(page, 'hud', 'typical');
    const count = () => stage.harness((h) => ['vitals', 'crosshair', 'rollover', 'target'].map((channel) => h.received(channel).length));
    expect(await count()).toEqual([1, 1, 0, 1]);
    await page.clock.runFor(1500);
    expect(await count(), 'thirty frames on, nothing more was sent').toEqual([1, 1, 0, 1]);
    await event(stage, 'hit');
    expect(await count()).toEqual([2, 1, 0, 1]);
  });

  test('standing still: the crosshair shrinks and fades slowly, and the first step brings it back at once', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    const aim = page.locator('.aim');
    const settledStyle = () =>
      aim.evaluate(async (element) => {
        await Promise.all(element.getAnimations().map((animation) => animation.finished));
        const style = getComputedStyle(element);
        return { opacity: Number(style.opacity), scale: new DOMMatrix(style.transform).a, time: style.transitionDuration };
      });
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: false, seen: 0, word: '' });
    expect(await settledStyle()).toMatchObject({ opacity: 1, scale: 1 });

    await event(stage, 'still');
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: false, seen: 0, word: '', still: true });
    await expect(aim).toHaveClass(/resting/);
    expect(await settledStyle()).toEqual({ opacity: 0, scale: 0.7, time: '1.6s, 1.6s' });
    expect(await up(stage), 'the view stays up: only the page fades it').toBe(true);

    await event(stage, 'moves');
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: false, seen: 0, word: '' });
    await expect(aim).not.toHaveClass(/resting/);
    expect(await settledStyle()).toEqual({ opacity: 1, scale: 1, time: '0.34s, 0.62s' });
    expect(stage.errors).toEqual([]);
  });

  test('standing still: a fight, sneaking or a drawn weapon keeps the crosshair', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    for (const [ready, done] of [
      ['combat', 'combatEnds'],
      ['draw', 'sheathe'],
      ['sneak', 'stand'],
    ]) {
      await event(stage, 'still', ready);
      expect((await last(stage, 'crosshair')).still, ready).toBeUndefined();
      await event(stage, 'still');
      expect((await last(stage, 'crosshair')).still, `${ready}: still is not still while ready`).toBeUndefined();
      await event(stage, done);
      expect((await last(stage, 'crosshair')).still, `after ${done} the hold starts over`).toBeUndefined();
      await event(stage, 'still');
      expect((await last(stage, 'crosshair')).still, done).toBe(true);
      await event(stage, 'moves');
    }
    await expect(page.locator('.aim')).not.toHaveClass(/resting/);
  });

  test('empty: with nothing known of the player there is the crosshair, and no bar', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'empty');
    expect(await up(stage)).toBe(true);
    expect(await last(stage, 'crosshair')).toEqual({ on: false, sneak: false, seen: 0, word: '' });
    for (const channel of ['vitals', 'rollover', 'target']) expect(await last(stage, channel)).toBeUndefined();
    await expect(page.getByRole('meter')).toHaveCount(0);
    await event(stage, 'hit', 'look', 'aim', 'strike', 'noticed', 'draw', 'shoot', 'swing');
    await expect(page.getByRole('meter')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('crosshair opacity defaults to 70% and follows the opacity sent by the plugin', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'empty');
    await expect(crosshair(page)).toHaveCSS('opacity', '0.7');
    await event(stage, 'crosshairDim');
    await expect(crosshair(page)).toHaveCSS('opacity', '0.35');
    await event(stage, 'crosshairFull');
    await expect(crosshair(page)).toHaveCSS('opacity', '1');
    expect(stage.errors).toEqual([]);
  });

  test('crosshair expands outward when targeting something and contracts when moving off target', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    const spread = () =>
      page.locator('.aim .crosshair').evaluate(async (el) => {
        await Promise.all(el.getAnimations({ subtree: true }).map((a) => a.finished));
        const n = el.querySelector('.tick.n').getBoundingClientRect();
        const s = el.querySelector('.tick.s').getBoundingClientRect();
        return s.bottom - n.top;
      });
    await expect(crosshair(page)).toHaveClass(/\bon\b/);
    const targeted = await spread();
    await event(stage, 'lookAway');
    await expect(crosshair(page)).not.toHaveClass(/\bon\b/);
    const idle = await spread();
    expect(targeted, 'targeted crosshair is larger than idle').toBeGreaterThan(idle);
    expect(stage.errors).toEqual([]);
  });

  test('prompt window opacity defaults to 30% for the background plate only, keeping text and icons fully opaque', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    const plate = page.locator('.say .back .plate');
    await settled(page);
    await expect(plate).toHaveCSS('opacity', '0.3');
    await expect(prompt(page)).toHaveCSS('opacity', '1');

    await event(stage, 'promptClear');
    await expect(plate).toHaveCSS('opacity', '0');
    await expect(prompt(page)).toHaveCSS('opacity', '1');

    await event(stage, 'promptFull');
    await expect(plate).toHaveCSS('opacity', '1');
    await expect(prompt(page)).toHaveCSS('opacity', '1');
    expect(stage.errors).toEqual([]);
  });

  test('stress: a maximum of nothing draws no bar, and numbers out of range are brought within it', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'stress');
    expect(await last(stage, 'vitals')).toEqual({
      health: { value: 1, max: 100000 },
      stamina: { value: 190, max: 190 },
      left: { value: 0, max: 3000, art: 'staff' },
      ammo: { name: 'Ancient Nord Arrow of the Unrelenting Storm and the Long Winter That Came After It, Blessed', count: 9999 },
      raceId: 'MyModdedElfRace',
      level: 2147483647,
      xp: 0,
      style: 'frost',
      name: 'Dovahkiin, Who Wears the Crown of the Long Winter',
      file: '',
    });
    await expect(bar(page, 'Magicka')).toHaveCount(0);
    await expect(page.locator('.charge.right')).toHaveCount(0);
    await expect(bar(page, 'Health')).toHaveAttribute('aria-valuenow', '1');
    // No picture yet: a person's silhouette; a long name whole on one line; a level past four figures is kept to them.
    await expect(page.locator('.me .silhouette')).toHaveCount(1);
    await expect(page.locator('.me .name')).toHaveText('Dovahkiin, Who Wears the Crown of the Long Winter');
    const plate = await page.locator('.me .name').evaluate((node) => ({ scroll: node.scrollWidth, client: node.clientWidth, tall: node.getBoundingClientRect().height, line: parseFloat(getComputedStyle(node).lineHeight) }));
    expect(plate.scroll).toBeLessThanOrEqual(plate.client);
    expect(plate.tall).toBeCloseTo(plate.line, 0);
    await expect(page.locator('.me .level')).toHaveText('9999');
    await expect(page.locator('.charge.left .share')).toHaveText('0%');

    // A foe with no maximum is drawn by name; one with no name is not drawn at all.
    await event(stage, 'aim');
    expect(await last(stage, 'target')).toEqual({ name: 'Nameless Thing', tone: 'foe', art: '', level: 0 });
    await expect(target(page).getByRole('meter')).toHaveCount(0);
    await expect(target(page).locator('.level'), 'no level').toHaveCount(0);
    await event(stage, 'aim');
    expect(await last(stage, 'target')).toBeNull();
    await event(stage, 'aim');
    expect(await last(stage, 'target')).toEqual({ name: 'Вьючная лошадь', tone: 'friend', art: 'horse', level: 1, value: 0, max: 120 });
    expect(stage.errors).toEqual([]);
  });

  test('stress: the longest names stay on the screen and off each other', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'stress');
    const { width, height } = page.viewportSize();
    for (const part of [target(page), prompt(page), page.locator('.unit')]) {
      const box = await part.boundingBox();
      expect(box.x).toBeGreaterThanOrEqual(0);
      expect(box.x + box.width).toBeLessThanOrEqual(width);
      expect(box.y + box.height).toBeLessThanOrEqual(height);
    }
    const [foe, say, unit, ammo] = [await target(page).boundingBox(), await prompt(page).boundingBox(), await page.locator('.unit').boundingBox(), await page.locator('.ammo').boundingBox()];
    expect(foe.y + foe.height, 'the target above the crosshair').toBeLessThan(height / 2 - 36);
    expect(unit.x + unit.width, 'the player clear of the prompt').toBeLessThan(say.x);
    expect(ammo.x + ammo.width, 'the arrows cut short within the player').toBeLessThanOrEqual(unit.x + unit.width);
    expect(await last(stage, 'rollover')).toMatchObject({
      verb: 'Steal',
      note: 'Stolen',
      crime: true,
      keys: ['KeyE', 'Enter'],
      stats: [
        { art: 'damage', text: '10000' },
        { art: 'weight', text: '12345.7' },
        { art: 'value', text: '1000000' },
      ],
      facts: [
        { art: 'enchanted', text: 'Enchanted', tone: '' },
        { art: 'stolen', text: 'Owned by Calixto Corrium, Curator of the House of Curiosities in Windhelm and Collector of Strange Things', tone: 'crime' },
      ],
    });
    expect(await caps(page)).toEqual(['E', 'Enter']);

    // Chalkline also keeps long names, clamped 9999 level, and long arrows inside the player box and clear of the prompt.
    await event(stage, 'styleChalkline');
    await expect(page.locator('.me.chalkline .level')).toHaveText('9999');
    const [chalkUnit, chalkAmmo] = [await page.locator('.unit').boundingBox(), await page.locator('.ammo').boundingBox()];
    expect(chalkUnit.x).toBeGreaterThanOrEqual(0);
    expect(chalkUnit.x + chalkUnit.width).toBeLessThan(say.x);
    expect(chalkAmmo.x + chalkAmmo.width).toBeLessThanOrEqual(chalkUnit.x + chalkUnit.width);
  });

  test('stress: a text the plugin does not understand is shown whole', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'stress');
    // More lines than a deed and a name, and markup that never closes.
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Unlock', name: "Strongbox Master <font color='#FF", crime: false });
    await expect(prompt(page).locator('.name')).toHaveText("Strongbox Master <font color='#FF");

    // Another alphabet, and signs that are not markup.
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Взять', name: 'Стальной меч & <щит>', stats: [{ art: 'weight', text: '0' }, { art: 'value', text: '0' }] });
    await expect(prompt(page).locator('.name')).toHaveText('Стальной меч & <щит>');

    // Nothing but space and a line break: no prompt.
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toBeNull();
    await expect(prompt(page)).toBeHidden();

    // One line: all name.
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: '', name: 'Activate' });

    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toMatchObject({ name: 'A & B <C>', note: 'x', stats: [{ art: '', text: 'Charge of the Uncommonly Long Label 3' }] });
    expect(stage.errors).toEqual([]);
  });

  test('from afar: the window names what the crosshair is on and says who they are, with no key until the player walks up', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'afar');
    expect(await last(stage, 'rollover')).toEqual({
      verb: '',
      name: 'Belethor',
      note: '',
      art: 'person',
      crime: false,
      stats: [],
      facts: [
        { art: 'level', text: 'Level 10 · Breton', tone: '' },
        { art: '', text: 'Friend', tone: 'friend' },
        { art: 'merchant', text: 'Merchant', tone: '' },
      ],
      keys: [],
      pad: [],
      device: 'keys',
    });
    await expect(prompt(page).locator('.name')).toHaveText('Belethor');
    expect(await facts(page)).toEqual(['Level 10 · Breton', 'Friend', 'Merchant']);
    await expect(prompt(page).locator('.act'), 'too far to use: no key').toHaveCount(0);
    expect(await last(stage, 'crosshair'), 'the game has nothing to activate yet').toMatchObject({ on: false });
    expect(await last(stage, 'target'), 'whom the window describes, the target\'s bar leaves to it').toBeUndefined();

    // Within the game's reach the same window carries its deed and key.
    await event(stage, 'approach');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Talk', name: 'Belethor', keys: ['KeyE'], pad: ['A'], facts: [{ text: 'Level 10 · Breton' }, { text: 'Friend' }, { text: 'Merchant' }] });
    await expect(prompt(page).locator('.act .label')).toHaveText('Talk');
    expect(await caps(page)).toEqual(['E']);
    expect(await last(stage, 'crosshair')).toMatchObject({ on: true });

    // Past twice the reach there is no window: it fades and is gone.
    await event(stage, 'backAway');
    expect(await last(stage, 'rollover')).toBeNull();
    await expect(page.locator('.say')).toHaveClass(/away/);
    await expect(page.locator('.say')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('from afar: each kind of thing says what is worth knowing of it', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'afar');
    const seen = async () => {
      const message = await last(stage, 'rollover');
      return message && { name: message.name, note: message.note, crime: message.crime, stats: message.stats.map((stat) => `${stat.art} ${stat.text}`), facts: message.facts.map((fact) => fact.text) };
    };
    const next = async () => {
      await event(stage, 'look');
      return seen();
    };

    expect(await next(), 'a load door, named by where it leads').toEqual({ name: 'Breezehome', note: '', crime: false, stats: [], facts: ['Locked · Apprentice', 'You have the key'] });
    expect(await next(), 'a chest').toEqual({ name: 'Chest', note: '', crime: true, stats: [], facts: ['Locked · Expert', 'Owned by Belethor'] });
    await expect(prompt(page)).toHaveClass(/crime/);
    expect(await next(), 'a sword, with its own numbers').toEqual({
      name: 'Steel Sword of Burning',
      note: '',
      crime: true,
      stats: ['damage 8', 'weight 10', 'value 345'],
      facts: ['Enchanted', 'Owned by Belethor'],
    });
    expect(await next(), 'a skill book').toEqual({ name: 'The Last Scabbard of Akrash', note: '', crime: false, stats: ['weight 1', 'value 50'], facts: ['Skill book · One-Handed', 'Unread'] });
    expect(await next(), 'a plant').toEqual({ name: 'Juniper', note: '', crime: false, stats: [], facts: ['Yields Juniper Berries'] });
    expect(await next(), 'a forge').toEqual({ name: 'Blacksmith Forge', note: '', crime: false, stats: [], facts: ['Make weapons and armor'] });
    expect(await next(), 'a trainer').toEqual({ name: 'Eorlund Gray-Mane', note: '', crime: false, stats: [], facts: ['Level 30 · Nord', 'Blacksmith', 'Trains Smithing up to 90'] });
    expect(await next(), "someone's bed").toEqual({ name: 'Bed', note: '', crime: true, stats: [], facts: ['Sleep or wait', 'Owned by Hulda'] });
    expect(await next(), 'a wolf, its race its name').toEqual({ name: 'Wolf', note: '', crime: false, stats: [], facts: ['Level 6', 'Hostile'] });
    await expect(prompt(page).locator('.fact').nth(1)).toHaveClass(/is-foe/);
    expect(await next(), 'a follower').toEqual({ name: 'Lydia', note: '', crime: false, stats: [], facts: ['Level 22 · Nord · Warrior', 'Follower', 'Essential'] });
    expect(await next(), 'a door past twice the reach: nothing').toBeNull();
    expect(await next(), 'a pile, counted').toEqual({ name: 'Iron Arrow', note: '12', crime: false, stats: ['damage 8', 'weight 0', 'value 1'], facts: [] });
    await expect(prompt(page).locator('.note')).toHaveText('12');
    expect(stage.errors).toEqual([]);
  });

  test('the window is read again while it stays up: a lock picked is gone from it', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'afar');
    await event(stage, 'look', 'look');
    expect((await last(stage, 'rollover')).facts.map((fact) => fact.text)).toEqual(['Locked · Expert', 'Owned by Belethor']);
    await event(stage, 'pickLock');
    expect((await last(stage, 'rollover')).facts).toEqual([{ art: 'stolen', text: 'Owned by Belethor', tone: 'crime' }]);
    expect(await facts(page)).toEqual(['Owned by Belethor']);
  });

  test("the window leaves a foe's bar be, and keeps a calm one's for itself", async ({ page }) => {
    const stage = await openStage(page, 'hud', 'afar');
    // The wolf: in the window, and a foe's bar all the same.
    await event(stage, ...Array(9).fill('look'));
    await event(stage, 'aim', 'aim');
    expect(await last(stage, 'rollover')).toMatchObject({ name: 'Wolf' });
    expect(await last(stage, 'target')).toMatchObject({ name: 'Wolf', tone: 'foe' });

    // Lydia: in the window, so no bar. Once the window is on something else, her bar comes back.
    await event(stage, 'look', 'aim');
    expect(await last(stage, 'rollover')).toMatchObject({ name: 'Lydia' });
    expect(await last(stage, 'target')).toBeNull();
    await event(stage, 'look');
    expect(await last(stage, 'rollover')).toBeNull();
    expect(await last(stage, 'target')).toMatchObject({ name: 'Lydia', tone: 'friend' });

    // With the prompt switched off nothing describes her: the bar stays.
    await event(stage, 'look', 'look', 'promptOff');
    expect(await last(stage, 'target')).toMatchObject({ name: 'Lydia' });
  });

  test('the window stands locked centered below the crosshair, with spacing beneath it, ignoring any saved arrange shift', async ({ page }) => {
    for (const viewport of [null, { width: 2560, height: 1440 }]) {
      if (viewport) await page.setViewportSize(viewport);
      for (const scenario of ['afar', 'loot', 'stress']) {
        await openStage(page, 'hud', scenario, { shift: JSON.stringify({ Prompt: [-300, -200] }) });
        await expect(prompt(page)).toBeVisible();
        await settled(page);
        const { width, height, u } = units(page);
        const label = `${scenario} ${width}`;
        const box = await prompt(page).boundingBox();
        const cross = await crosshair(page).boundingBox();
        // Centered horizontally under the crosshair, held by its top middle 56u below screen center.
        expect(box.x + box.width / 2, label).toBeCloseTo(width / 2, 0);
        expect(box.y, label).toBeCloseTo(height / 2 + 56 * u, 0);
        expect(box.width, label).toBeLessThanOrEqual(460 * u + 1);
        expect(box.width, label).toBeGreaterThanOrEqual(240 * u - 1);
        // Clear below the crosshair box, and within the screen vertically.
        expect(box.y, label).toBeGreaterThan(cross.y + cross.height + 10 * u);
        expect(box.y + box.height, label).toBeLessThan(height);
      }
    }
  });

  test('the window rises softly into place below the crosshair as it comes, and its lines settle in one after another', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await event(stage, 'lookAway');
    await expect(page.locator('.say')).toHaveCount(0);
    // Each animation at its first moment, and how long it waits to start.
    const start = await page.evaluate(async () => {
      window.__harness.event('look');
      await new Promise((done) => setTimeout(done, 0));
      const read = (selector) => {
        const element = document.querySelector(selector);
        const animation = element.getAnimations()[0];
        if (!animation) return null;
        animation.pause();
        animation.currentTime = 0;
        const style = getComputedStyle(element);
        const delay = animation.effect.getTiming().delay;
        const opacity = Number(style.opacity);
        const matrix = new DOMMatrixReadOnly(style.transform);
        animation.play();
        return { delay, opacity, x: matrix.m41, y: matrix.m42, scaleX: matrix.a };
      };
      return {
        window: read('.say .window'),
        what: read('.say .window > .now .what'),
        line: read('.say .window > .now .line'),
        stats: read('.say .window > .now .stats'),
        act: read('.say .window > .now .act'),
      };
    });
    const { u } = units(page);
    expect(start.window, 'the window fades in rising softly from below').toMatchObject({ delay: 0, opacity: 0, x: 0 });
    expect(start.window.y).toBeGreaterThan(5 * u);
    expect(start.what).toMatchObject({ opacity: 0, x: 0 });
    expect(start.what.y, 'a line rises into its place').toBeGreaterThan(0);
    expect(start.line.scaleX, 'the rule draws out').toBeLessThan(0.5);
    expect(start.what.delay).toBeLessThan(start.line.delay);
    expect(start.line.delay).toBeLessThan(start.stats.delay);
    expect(start.stats.delay).toBeLessThan(start.act.delay);
    expect(start.act.delay, 'and the last of them is in place soon after').toBeLessThan(300);
    await settled(page);
    await expect(prompt(page).locator('.name')).toHaveText('Skyforge Steel Sword');
    expect(stage.errors).toEqual([]);
  });

  test('on to another thing: the same window, the last words fading over the new while the plate grows or shrinks to them', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await settled(page);
    expect(await windowAfter(page, 'look')).toEqual({ same: true, away: false, now: ['Silver Ingot'], gone: ['Skyforge Steel Sword'], reshaping: true });
    await expect(page.locator('.say .window > .gone'), 'the last words are gone once faded').toHaveCount(0);
    await settled(page);
    // At rest the plate is the size of the words.
    const words = await prompt(page).boundingBox();
    const plate = await page.locator('.say .back').boundingBox();
    for (const side of ['x', 'y', 'width', 'height']) expect(plate[side], side).toBeCloseTo(words[side], 0);
    await expect(page.locator('.say .back > *')).toHaveClass(/crime/);
    expect(stage.errors).toEqual([]);
  });

  test('the same thing saying more of itself changes its words in place: the key comes as the player walks up', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'afar');
    await settled(page);
    await expect(prompt(page).locator('.act')).toHaveCount(0);
    expect(await windowAfter(page, 'approach')).toEqual({ same: true, away: false, now: ['Belethor'], gone: [], reshaping: true });
    await expect(prompt(page).locator('.act .label')).toHaveText('Talk');
    expect(stage.errors).toEqual([]);
  });

  test('a target that flickers: the window turns back rather than going and coming, and never shows stale words', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await settled(page);
    // Off: the window drifts out. On again before it is gone: it turns back, the same window with the same words.
    expect(await windowAfter(page, 'lookAway')).toMatchObject({ same: true, away: true, now: ['Skyforge Steel Sword'] });
    expect(await windowAfter(page, 'look')).toEqual({ same: true, away: false, now: ['Skyforge Steel Sword'], gone: [], reshaping: false });
    // Off and on to something else before it is gone: the new words come over the same window.
    expect(await windowAfter(page, 'lookAway', 'look', 'look')).toMatchObject({ same: true, away: false, now: ['Silver Ingot'], gone: ['Skyforge Steel Sword'] });
    // Through a run of things faster than words can fade: only the last is shown, and at most two fade.
    const run = await windowAfter(page, 'look', 'look', 'look', 'look', 'look');
    const message = await last(stage, 'rollover');
    expect(run.same).toBe(true);
    expect(run.now).toEqual([message.name]);
    expect(run.gone.length).toBeLessThanOrEqual(2);
    await expect(page.locator('.say .window > .face')).toHaveCount(1);
    await expect(page.locator('.say')).toHaveCount(1);
    await settled(page);
    expect(await page.locator('.say').evaluate((say) => Number(getComputedStyle(say).opacity))).toBe(1);
    await expect(prompt(page).locator('.name')).toHaveText(message.name);

    // Off for good: once it has faded it is gone, and the next thing has a window of its own, which comes in anew.
    await event(stage, 'lookAway');
    await expect(page.locator('.say')).toHaveCount(0);
    expect(await windowAfter(page, 'look')).toMatchObject({ same: false, away: false, gone: [] });
    expect(stage.errors).toEqual([]);
  });

  test('stress: a window keeps four lines, each on one line however long', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'stress');
    await event(stage, ...Array(6).fill('look'));
    const message = await last(stage, 'rollover');
    expect(message).toMatchObject({ verb: '', keys: [], pad: [] });
    expect(message.facts.map((fact) => fact.text)).toEqual([
      'Level 81 · Nord of the Old Blood Who Came Over the Sea of Ghosts · Battlemage',
      'Follower',
      'Court wizard · Spell vendor',
      'Trains Destruction up to 50',
    ]);
    const lines = prompt(page).locator('.fact');
    await expect(lines).toHaveCount(4);
    for (let at = 0; at < 4; at++) expect((await lines.nth(at).boundingBox()).height).toBeLessThan(40);
    expect(stage.errors).toEqual([]);
  });

  test('quick loot: with its panel up the prompt still names the Thief Cache but shows no key', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'quickloot');
    expect(await last(stage, 'rollover')).toMatchObject({ name: 'Thief Cache', keys: ['KeyE'], pad: ['A'] });
    await event(stage, 'lootPanel');
    expect(await last(stage, 'rollover')).toMatchObject({ verb: 'Search', name: 'Thief Cache', keys: [], pad: [] });
    await expect(prompt(page)).toContainText('Thief Cache');
    await expect.poll(() => caps(page)).toEqual([]);
    await event(stage, 'lootPanelGone');
    expect(await last(stage, 'rollover')).toMatchObject({ keys: ['KeyE'], pad: ['A'] });
    await expect.poll(() => caps(page)).toEqual(['E']);
  });
});

// What the stand-in sends on 'party' (the page's drawing of it is the follower frame's own spec).
test.describe('follower frame: the stand-in', () => {
  test('sends the first four followers, the player left out, rings only for those who are near', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    const message = await last(stage, 'party');
    expect(message.members.map((one) => one.name)).toEqual(['Kelsa', 'Vulkus', 'Meeko', 'Lydia']);
    expect(message.still).toBeUndefined();
    const [kelsa, vulkus, meeko, lydia] = message.members;
    expect(kelsa).toEqual({ id: 0x1001, name: 'Kelsa', file: 'Lodestar/portraits/kelsa-389fd227ec349de0.png', near: true, beast: false, raceId: 'NordRace', hp: 0.42, mp: 0.85 });
    expect(vulkus).toEqual({ id: 0x1002, name: 'Vulkus', file: 'Lodestar/portraits/vulkus-ee94684da3be4918.png', near: false, beast: false, raceId: 'NordRaceVampire' });
    expect(meeko).toMatchObject({ near: true, beast: true, file: '', hp: 1, mp: 0 });
    expect(lydia).toMatchObject({ near: true, hp: 1, mp: 1, file: kelsa.file });
  });

  test('keeps up to twenty followers (auto-switching above six to Chalkline), one alone, and sends nothing for the player alone', async ({ page }) => {
    let stage = await openStage(page, 'hud', 'party-many');
    const manyMsg = await last(stage, 'party');
    expect(manyMsg.members).toHaveLength(7);
    expect(manyMsg.style).toBe('chalkline');
    expect(manyMsg.members[1].name).toBe("Serana, Daughter of Coldharbour's Lord");
    expect(manyMsg.members[2].name).toBe("J'zargo <b>");
    stage = await openStage(page, 'hud', 'party-one');
    expect((await last(stage, 'party')).members).toHaveLength(1);
    stage = await openStage(page, 'hud', 'party-none');
    expect(await last(stage, 'party'), 'an empty text is sent only after a message').toBeUndefined();
  });

  test('follows the game: a hit, a spell, a follower out of reach and back, a new picture, a lost one', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    const member = async (name) => (await last(stage, 'party')).members.find((one) => one.name === name);
    await event(stage, 'followerHit');
    expect((await member('Kelsa')).hp).toBe(0.12);
    await event(stage, 'followerCasts');
    expect((await member('Lydia')).mp).toBe(0.6);
    await event(stage, 'followerAway');
    expect(await member('Lydia')).toEqual({ id: 0x1004, name: 'Lydia', file: 'Lodestar/portraits/kelsa-389fd227ec349de0.png', near: false, beast: false, raceId: 'ElinRace' });
    await event(stage, 'followerBack');
    expect((await member('Lydia')).near).toBe(true);
    await event(stage, 'newPicture');
    expect((await member('Lydia')).file).toBe('Lodestar/portraits/vulkus-ee94684da3be4918.png');
    await event(stage, 'pictureMissing');
    expect((await member('Kelsa')).file).toBe('Lodestar/portraits/gone-0.png');
  });

  test('accepts up to twenty followers (21st capped); the frame goes while a menu is open and comes back', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await event(stage, 'followerJoins');
    expect((await last(stage, 'party')).members).toHaveLength(5);
    await event(stage, 'menuOpens');
    expect(await last(stage, 'party'), 'TweenMode shows no health').toBeNull();
    await event(stage, 'followerLeaves', 'followerLeaves', 'menuCloses');
    expect((await last(stage, 'party')).members.map((one) => one.name)).toEqual(['Kelsa', 'Vulkus', 'Meeko']);
  });

  test('is quiet with the vitals, goes with its switch, and is served its pictures', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await event(stage, 'still');
    expect((await last(stage, 'party')).still).toBe(true);
    await event(stage, 'moves', 'followersOff');
    expect(await last(stage, 'party')).toBeNull();
    await event(stage, 'followersOn');
    expect((await last(stage, 'party')).still).toBeUndefined();
    // The page's root is Data\Magelight\Lodestar, so it reaches a picture at /portraits/, not at the file's own path.
    const picture = await page.request.get('/portraits/vulkus-ee94684da3be4918.png');
    expect(picture.headers()['content-type']).toBe('image/png');
    const raw = await page.request.get('/Lodestar/portraits/vulkus-ee94684da3be4918.png');
    expect(raw.headers()['content-type'] ?? '').not.toBe('image/png');
    // Followers the scenario lacks leave their events doing nothing.
    const alone = await openStage(page, 'hud', 'party-none');
    await event(alone, 'followerHit', 'followerCasts', 'followerAway', 'followerBack', 'newPicture', 'pictureMissing', 'pictureNone');
    expect(alone.errors).toEqual([]);
  });
});

// The follower frame as the page draws it: a column of unit frames at the left edge, between the notifications
// and the player's vitals, each a small card edged in silver, a square portrait of 76 over health and a
// slimmer magicka, and no name drawn: it is the card's name for the reader.
const cards = (page) => page.locator('.frame .unitframe');
const card = (page, name) => page.locator('.frame').getByRole('group', { name, exact: true });
const names = (page) => cards(page).evaluateAll((nodes) => nodes.map((node) => node.getAttribute('aria-label')));
const meter = (page, name, what) => page.locator(`.frame [role=meter][aria-label="${name} ${what}"]`);
// A box the page last sent as its room, by name.
const room = async (stage, name) => {
  const text = await stage.harness((h) => h.sent('layout').at(-1));
  return text ? JSON.parse(text).find((box) => box.name === name) : undefined;
};
// A promise to hold a picture's answer back with (page.route) until release().
const hold = () => {
  let release;
  const held = new Promise((done) => (release = done));
  return { held, release: () => release() };
};
// Every card's box on the screen, in full units.
const cardBoxes = (page) =>
  cards(page).evaluateAll((nodes) => {
    const uf = window.innerHeight / 1080;
    return nodes.map((node) => {
      const r = node.getBoundingClientRect();
      return { x: r.left / uf, y: r.top / uf, w: r.width / uf, h: r.height / uf };
    });
  });

test.describe('follower frame', () => {
  test('four unit frames, the player left out: Frost Aperture circular portraits with stepped hairlines, one away, the hound with no picture', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await expect(cards(page)).toHaveCount(4);
    expect(await names(page)).toEqual(['Kelsa', 'Vulkus', 'Meeko', 'Lydia']);
    await expect(card(page, 'Kelsa').locator('.name')).toHaveText('Kelsa');
    await expect(meter(page, 'Kelsa', 'health')).toHaveAttribute('aria-valuenow', '42');
    await expect(meter(page, 'Kelsa', 'magicka')).toHaveAttribute('aria-valuenow', '85');
    await event(stage, 'followerHit');
    await expect(meter(page, 'Kelsa', 'health')).toHaveAttribute('aria-valuenow', '12');

    // Away: dimmed, its picture grey, no bars read.
    await expect(card(page, 'Vulkus')).toHaveClass(/\baway\b/);
    await expect(card(page, 'Vulkus').locator('[role=meter]')).toHaveCount(0);
    await expect(card(page, 'Vulkus').locator('.portrait')).toHaveClass(/\bgrey\b/);
    await expect(card(page, 'Kelsa')).not.toHaveClass(/\baway\b/);

    // No picture yet: a beast's silhouette, with a thicker live health bar and no magicka bar.
    await expect(card(page, 'Meeko').locator('.silhouette.beast')).toHaveCount(1);
    await expect(card(page, 'Meeko').locator('img')).toHaveCount(0);
    await expect(meter(page, 'Meeko', 'health')).toHaveAttribute('aria-valuenow', '100');
    await expect(meter(page, 'Meeko', 'magicka')).toHaveCount(0);
    // Circular portrait (64u) on the left; health and slimmer stepped magicka hairlines to its right.
    const { u } = units(page);
    const picture = await card(page, 'Kelsa').locator('.portrait').boundingBox();
    const health = await meter(page, 'Kelsa', 'health').boundingBox();
    const magicka = await meter(page, 'Kelsa', 'magicka').boundingBox();
    expect(picture.width).toBeCloseTo(64 * u, 0);
    expect(picture.height).toBeCloseTo(64 * u, 0);
    expect(health.x).toBeGreaterThan(picture.x + picture.width);
    expect(health.y + health.height).toBeLessThan(magicka.y);
    expect(health.height).toBeGreaterThan(magicka.height);
    expect(magicka.x).toBeCloseTo(health.x, 0);
    expect(magicka.width).toBeLessThan(health.width);
    expect((await meter(page, 'Meeko', 'health').boundingBox()).height).toBeGreaterThan(health.height);
    // A picture is reached from the page's folder, not at the plugin's path.
    await expect(card(page, 'Kelsa').locator('.face img').first()).toHaveAttribute('src', '../../portraits/kelsa-389fd227ec349de0.png');
    expect(stage.errors).toEqual([]);
  });

  test('Chalkline follower frame: portrait-free editorial rows with 2px state spine, HP%, talking and away states', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await event(stage, 'followerChalkline');
    expect((await last(stage, 'party')).style).toBe('chalkline');
    await expect(cards(page)).toHaveCount(4);
    await expect(page.locator('.frame .unitframe.chalkline')).toHaveCount(4);
    await expect(page.locator('.frame .face')).toHaveCount(0);
    await expect(card(page, 'Kelsa').locator('.name')).toHaveText('Kelsa');
    await expect(card(page, 'Kelsa').locator('.stat')).toHaveText('42%');
    await expect(card(page, 'Vulkus')).toHaveClass(/\baway\b/);
    await expect(card(page, 'Vulkus').locator('.stat')).toHaveText('AWAY');
    await expect(card(page, 'Vulkus').locator('[role=meter]')).toHaveCount(0);
    await expect(meter(page, 'Meeko', 'health')).toHaveAttribute('aria-valuenow', '100');
    await expect(meter(page, 'Meeko', 'magicka')).toHaveCount(0);

    // Hit Kelsa into low HP and talk with Lydia.
    await event(stage, 'followerHit', 'lydiaComments');
    await expect(card(page, 'Kelsa')).toHaveClass(/\blowhp\b/);
    await expect(card(page, 'Kelsa').locator('.stat')).toHaveText('12%');
    await expect(card(page, 'Lydia')).toHaveClass(/\btalking\b/);

    // Switch back to Frost Aperture live.
    await event(stage, 'followerFrost');
    await expect(page.locator('.frame .unitframe.frost')).toHaveCount(4);
    await expect(card(page, 'Kelsa').locator('.face img').first()).toBeVisible();
    expect(stage.errors).toEqual([]);
  });

  test('in a conversation the frame stays, and the one the player talks with has a lit edge', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await expect(page.locator('.frame .talking')).toHaveCount(0);
    await event(stage, 'talkKelsa');
    const message = await last(stage, 'party');
    expect(message.members.filter((one) => one.talking).map((one) => one.name)).toEqual(['Kelsa']);
    await expect(cards(page)).toHaveCount(4);
    await expect(card(page, 'Kelsa')).toHaveClass(/\btalking\b/);
    await expect(page.locator('.frame .talking')).toHaveCount(1);
    expect(await last(stage, 'vitals'), "the player's bars go, as the game's do").toBeNull();
    await event(stage, 'talkEnds');
    await expect(page.locator('.frame .talking')).toHaveCount(0);
    expect((await last(stage, 'party')).members.some((one) => one.talking)).toBe(false);
  });

  test("a follower speaking a line of their own (an idle, a comment) is lit while it lasts, with no conversation", async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await event(stage, 'lydiaComments');
    expect((await last(stage, 'party')).members.filter((one) => one.talking).map((one) => one.name)).toEqual(['Lydia']);
    await expect(card(page, 'Lydia')).toHaveClass(/\btalking\b/);
    await expect(page.locator('.frame .talking')).toHaveCount(1);
    expect(await last(stage, 'vitals'), "the player's bars stay").not.toBeNull();
    await event(stage, 'lydiaDone');
    await expect(page.locator('.frame .talking')).toHaveCount(0);
  });

  test('the party channel reaches the page in the game: it is not named as a function of the window', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    const channels = await stage.harness((h) => [...new Set(h.log.filter((entry) => entry.way === 'toPage').map((entry) => entry.channel))]);
    expect(channels).toContain('party');
    const shadowed = await page.evaluate((list) => list.filter((channel) => typeof window[channel] === 'function'), channels);
    expect(shadowed).toEqual([]);
  });

  test('seven followers auto-switch Frost Aperture to single-column Chalkline; markup kept as words and long names stay uniform', async ({ page }) => {
    await openStage(page, 'hud', 'party-many');
    await expect(cards(page)).toHaveCount(7);
    await expect(page.locator('.frame .unitframe.chalkline')).toHaveCount(7);
    await expect(page.locator('.frame .lines')).toHaveCount(1);
    const { u } = units(page);
    expect((await names(page)).slice(0, 4)).toEqual(['Lydia', "Serana, Daughter of Coldharbour's Lord", "J'zargo <b>", 'Jenassa']);
    await expect(cards(page).nth(2).locator('b')).toHaveCount(0);
    // Single-column Chalkline keeps every row at 220u wide regardless of name length.
    const boxes = await cards(page).evaluateAll((nodes) => nodes.map((node) => node.getBoundingClientRect()).map((r) => ({ w: r.width, h: r.height })));
    for (const box of boxes) {
      expect(box.w).toBeCloseTo(220 * u, 0);
    }
  });

  test('six followers stay Frost Aperture, 7th auto-switches to Chalkline, 11th..20th split into 2x10 compact columns capped at 20', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    // 4 -> 6 followers: still Frost Aperture in 1 column.
    await event(stage, 'followerJoins', 'followerJoins');
    await expect(page.locator('.frame .unitframe.frost')).toHaveCount(6);
    await expect(page.locator('.frame .lines')).toHaveCount(1);

    // 7th follower joins: auto-switches to Chalkline (1 column, 220u).
    await event(stage, 'followerJoins');
    await expect(page.locator('.frame .unitframe.chalkline')).toHaveCount(7);
    await expect(page.locator('.frame .lines')).toHaveCount(1);

    // Grow to 21 followers: capped at 20 in 2 compact columns of 10 (172u each), clear of Notifications & Vitals.
    await event(stage, ...Array(14).fill('followerJoins'));
    await expect(cards(page)).toHaveCount(20);
    await expect(page.locator('.frame .unitframe.chalkline.compact')).toHaveCount(20);
    await expect(page.locator('.frame .lines')).toHaveCount(2);
    await expect(page.locator('.frame .lines').nth(0).locator('.unitframe')).toHaveCount(10);
    await expect(page.locator('.frame .lines').nth(1).locator('.unitframe')).toHaveCount(10);

    const vitals = await room(stage, 'Vitals');
    const frame = await room(stage, 'Follower frame');
    const boxes = await cardBoxes(page);
    const col1Bottom = boxes[9].y + boxes[9].h;
    const col2Bottom = boxes[19].y + boxes[19].h;
    expect(Math.abs(col1Bottom - col2Bottom), 'both columns align at bottom').toBeLessThan(1.5);
    expect(boxes[10].x, 'column 2 sits to the right of column 1').toBeGreaterThan(boxes[0].x + boxes[0].w);
    for (const box of boxes) {
      expect(box.y, 'below notifications').toBeGreaterThanOrEqual(56 + 3 * 96 * 0.8);
      expect(box.y + box.h, 'above vitals').toBeLessThanOrEqual(vitals.y);
      expect(box.x + box.w, 'inside follower room').toBeLessThanOrEqual(frame.x + frame.w + 1);
    }
    expect(stage.errors).toEqual([]);
  });

  test('no followers: no unit frame, and the channel says so with an empty text', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await expect(cards(page)).toHaveCount(4);
    await event(stage, 'followerLeaves', 'followerLeaves', 'followerLeaves', 'followerLeaves');
    expect(await last(stage, 'party')).toBeNull();
    await expect(cards(page)).toHaveCount(0);
    await openStage(page, 'hud', 'party-none');
    await expect(page.locator('.unit')).toBeVisible();
    await expect(cards(page)).toHaveCount(0);
  });

  test("a new picture takes the old one's place once it has loaded, never a blank between", async ({ page }) => {
    // Vulkus's picture, Lydia's new one, is held back a while, as a picture read from the disk for the first
    // time may be: the card must keep her old one meanwhile.
    let release;
    const held = new Promise((done) => (release = done));
    await page.route('**/portraits/vulkus-*.png', async (route) => {
      await held;
      await route.continue();
    });
    await openStage(page, 'hud', 'party');
    const lydia = card(page, 'Lydia');
    await expect.poll(() => lydia.locator('.face img').evaluateAll((imgs) => imgs.some((img) => img.complete && img.naturalWidth > 0))).toBe(true);
    await page.evaluate(() => {
      window.__watched = (async () => {
        const card = () => [...document.querySelectorAll('.frame .unitframe')].find((node) => node.getAttribute('aria-label') === 'Lydia');
        // The pictures drawn in the card: loaded, and neither hidden nor clear.
        const drawn = () =>
          [...(card()?.querySelectorAll('.face img') ?? [])].filter((img) => {
            const style = getComputedStyle(img);
            return img.complete && img.naturalWidth > 0 && style.visibility !== 'hidden' && style.display !== 'none' && Number(style.opacity) > 0;
          });
        let fewest = Infinity;
        window.__harness.event('newPicture');
        const start = performance.now();
        while (performance.now() - start < 6000) {
          const now = drawn();
          fewest = Math.min(fewest, now.length);
          if (now.length === 1 && now[0].getAttribute('src').endsWith('vulkus-ee94684da3be4918.png')) return { fewest, done: true };
          await new Promise((next) => requestAnimationFrame(next));
        }
        return { fewest, done: false };
      })();
    });
    await page.waitForTimeout(400);
    release();
    expect(await page.evaluate(() => window.__watched)).toEqual({ fewest: 1, done: true });
  });

  test('the first picture: the silhouette until it has loaded, never an empty disc', async ({ page }) => {
    const first = hold();
    await page.route('**/portraits/kelsa-*.png', async (route) => {
      await first.held;
      await route.continue();
    });
    await openStage(page, 'hud', 'party');
    const kelsa = card(page, 'Kelsa');
    await expect(kelsa.locator('.silhouette')).toHaveCount(1);
    await expect(kelsa.locator('.face img')).toHaveCount(1);
    await expect(kelsa.locator('.face img')).toBeHidden();
    first.release();
    await expect(kelsa.locator('.face img')).toBeVisible();
    await expect(kelsa.locator('.silhouette')).toHaveCount(0);
  });

  test('an older picture failing while the newest loads: the newest is drawn once it has', async ({ page }) => {
    // Lydia's first picture is still loading when she is given another; then the first fails.
    const first = hold();
    const next = hold();
    await page.route('**/portraits/kelsa-*.png', async (route) => {
      await first.held;
      await route.abort();
    });
    await page.route('**/portraits/vulkus-*.png', async (route) => {
      await next.held;
      await route.continue();
    });
    const stage = await openStage(page, 'hud', 'party');
    const lydia = card(page, 'Lydia');
    await expect(lydia.locator('.face img')).toHaveCount(1);
    await event(stage, 'newPicture');
    first.release();
    await expect(card(page, 'Kelsa').locator('.face img'), 'her own first picture failed: the silhouette').toHaveCount(0);
    await expect(lydia.locator('.silhouette')).toHaveCount(1);
    next.release();
    await expect(lydia.locator('.face img')).toBeVisible();
    await expect(lydia.locator('.face img')).toHaveAttribute('src', /vulkus-ee94684da3be4918\.png$/);
    await expect(lydia.locator('.silhouette')).toHaveCount(0);
  });

  test('a picture gone from the disk: the old one until the news fails, then the silhouette; tried again when given anew', async ({ page }) => {
    // The missing file is answered late, and later with a real picture, as after a retake under the same name.
    const gone = hold();
    let retaken = false;
    await page.route('**/portraits/gone-*.png', async (route) => {
      await gone.held;
      if (retaken) await route.fulfill({ path: fileURLToPath(new URL('../portraits/kelsa-389fd227ec349de0.png', import.meta.url)), contentType: 'image/png' });
      else await route.continue();
    });
    const stage = await openStage(page, 'hud', 'party');
    const kelsa = card(page, 'Kelsa');
    await expect(kelsa.locator('.face img')).toBeVisible();
    await event(stage, 'pictureMissing');
    await expect(kelsa.locator('.face img')).toHaveCount(2);
    await expect(kelsa.locator('.face img').first(), 'the old picture, while the new one is on its way').toBeVisible();
    gone.release();
    await expect(kelsa.locator('.silhouette')).toHaveCount(1);
    await expect(kelsa.locator('.silhouette')).not.toHaveClass(/\bbeast\b/);
    await expect(kelsa.locator('.face img')).toHaveCount(0);

    // Her next message (a hit) does not try the lost picture again: no <img> is made for it.
    await page.evaluate(() => {
      window.__made = 0;
      const face = [...document.querySelectorAll('.frame .unitframe')].find((node) => node.getAttribute('aria-label') === 'Kelsa').querySelector('.face');
      new MutationObserver((changes) => changes.forEach((change) => (window.__made += [...change.addedNodes].filter((node) => node.nodeName === 'IMG').length))).observe(face, { childList: true });
    });
    await event(stage, 'followerHit');
    await expect(meter(page, 'Kelsa', 'health')).toHaveAttribute('aria-valuenow', '12');
    await page.waitForTimeout(200);
    expect(await page.evaluate(() => window.__made)).toBe(0);

    // The same name given anew after none: tried again, and drawn.
    retaken = true;
    await event(stage, 'pictureNone');
    await expect(kelsa.locator('.silhouette')).toHaveCount(1);
    await event(stage, 'pictureMissing');
    await expect(kelsa.locator('.face img')).toBeVisible();
    await expect(kelsa.locator('.face img')).toHaveAttribute('src', '../../portraits/gone-0.png');
    await expect(kelsa.locator('.silhouette')).toHaveCount(0);
  });

  test('goes with its switch, fades with the vitals, and waits out a menu', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await event(stage, 'followersOff');
    await expect(cards(page)).toHaveCount(0);
    await event(stage, 'followersOn');
    await expect(cards(page)).toHaveCount(4);

    await event(stage, 'still');
    await expect(page.locator('.frame')).toHaveClass(/\bresting\b/);
    await expect(page.locator('.unit')).toHaveClass(/\bresting\b/);
    await event(stage, 'moves');
    await expect(page.locator('.frame')).not.toHaveClass(/\bresting\b/);

    await event(stage, 'menuOpens', 'followerJoins');
    await expect(cards(page)).toHaveCount(0);
    await event(stage, 'menuCloses');
    await expect(cards(page)).toHaveCount(5);
    expect(await names(page)).toEqual(['Kelsa', 'Vulkus', 'Meeko', 'Lydia', 'Recruit 5']);
  });

  test("its room at UI scale 0.8: anchored above the player's vitals, sizing up to 6 Frost rows or 2x10 Chalkline", async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await expect.poll(() => room(stage, 'Follower frame')).toBeTruthy();
    // { x: 48, y: 534.4, w: 304, h: 371.2 }: rounded outward by sendLayout -> { x: 48, y: 534, w: 304, h: 372 }.
    expect(await room(stage, 'Follower frame')).toEqual({ name: 'Follower frame', x: 48, y: 534, w: 304, h: 372 });
  });

  for (const scale of [0.8, 1.1]) {
    test(`at UI scale ${scale} no unit frame stands over the notifications' room or the vitals'`, async ({ page }) => {
      const stage = await openStage(page, 'hud', 'party', { scale: String(scale) });
      await expect.poll(() => page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue('--ls-scale').trim())).toBe(String(scale));
      await expect.poll(() => room(stage, 'Follower frame')).toBeTruthy();
      await expect(cards(page)).toHaveCount(4);
      await settled(page);
      const notifications = { y: 56, h: 3 * 96 * scale };
      const vitals = await room(stage, 'Vitals');
      const frame = await room(stage, 'Follower frame');
      const boxes = await cardBoxes(page);
      expect(boxes).toHaveLength(4);
      for (const box of boxes) {
        expect(box.y, 'below the notifications').toBeGreaterThanOrEqual(notifications.y + notifications.h);
        expect(box.y + box.h, 'above the vitals').toBeLessThanOrEqual(vitals.y);
        // Inside its own room, which hugs the group.
        expect(box.x).toBeGreaterThanOrEqual(frame.x);
        expect(box.y).toBeGreaterThanOrEqual(frame.y);
        expect(box.x + box.w).toBeLessThanOrEqual(frame.x + frame.w);
        expect(box.y + box.h).toBeLessThanOrEqual(frame.y + frame.h);
      }
      expect(frame.y, 'the room clear of the notifications').toBeGreaterThanOrEqual(Math.floor(notifications.y + notifications.h));
      expect(frame.y + frame.h, 'and of the vitals').toBeLessThanOrEqual(vitals.y + 1);
    });
  }

  test('grows upwards from the bottom slot as followers join', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'party');
    await expect(cards(page)).toHaveCount(4);
    const full = await cardBoxes(page);
    const bottomY = full[3].y;
    const slot3Y = full[2].y;

    // Leave down to 1 follower (Kelsa): she sits in the bottom slot (same y as the 4th card when full).
    await event(stage, 'followerLeaves', 'followerLeaves', 'followerLeaves');
    await expect(cards(page)).toHaveCount(1);
    const one = await cardBoxes(page);
    expect(Math.abs(one[0].y - bottomY)).toBeLessThan(1.5);

    // A second follower joins: Kelsa moves up one slot, and the new follower takes the bottom slot.
    await event(stage, 'followerJoins');
    await expect(cards(page)).toHaveCount(2);
    const two = await cardBoxes(page);
    expect(Math.abs(two[0].y - slot3Y)).toBeLessThan(1.5);
    expect(Math.abs(two[1].y - bottomY)).toBeLessThan(1.5);
  });
});

test.describe('oxygen meter and casting bar', () => {
  test('channels oxygen and casting never collide with browser window functions and register non-overlapping Arrange HUD rooms', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    const globals = await page.evaluate(() => ({ oxygen: typeof window.oxygen, casting: typeof window.casting }));
    expect(globals).toEqual({ oxygen: 'undefined', casting: 'undefined' });

    await expect.poll(() => room(stage, 'Oxygen')).toBeTruthy();
    const shoutRoom = await room(stage, 'Shout');
    const castingRoom = await room(stage, 'Casting');
    const oxygenRoom = await room(stage, 'Oxygen');
    expect(castingRoom.y + castingRoom.h).toBeLessThanOrEqual(shoutRoom.y);
    expect(oxygenRoom.y + oxygenRoom.h).toBeLessThanOrEqual(castingRoom.y);
    expect(stage.errors).toEqual([]);
  });

  test('oxygen bar renders diving, low-breath warning, waterbreathing, and hides cleanly', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');
    await event(stage, 'dive');
    const ox = page.locator('.breath .oxygen');
    await expect(ox).toBeVisible();
    await expect(ox.locator('.label')).toHaveText('BREATH');
    await expect(ox.locator('.sec')).toHaveText('21s');
    await expect(ox).not.toHaveClass(/is-low/);

    await event(stage, 'lowBreath');
    await expect(ox).toHaveClass(/is-low/);
    await expect(ox.locator('.label')).toHaveText('LOW BREATH');
    await expect(ox.locator('.sec')).toHaveText('5s');

    await event(stage, 'waterbreathing');
    await expect(ox).toHaveClass(/is-wb/);
    await expect(ox.locator('.label')).toHaveText('WATERBREATHING');
    await expect(ox.locator('.sec')).toHaveText('ENDLESS');

    await event(stage, 'surface');
    await expect(ox).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('casting bar renders spells, dual-cast ready, 3-word shouts, bow draw, and split-hand casts', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'road');

    await event(stage, 'castSpell');
    await expect(page.locator('.cast .meter')).toHaveCount(1);
    await expect(page.locator('.cast .meter')).toHaveClass(/tone-fire/);
    await expect(page.locator('.cast .label')).toHaveText('Fireball');
    await expect(page.locator('.cast .sec')).toHaveText('0.4s');

    await event(stage, 'castDual');
    await expect(page.locator('.cast .badge')).toHaveText('DUAL');
    await expect(page.locator('.cast .sec')).toHaveText('READY');
    await expect(page.locator('.cast .meter')).toHaveClass(/is-ready/);

    await event(stage, 'castShout');
    await expect(page.locator('.cast .seg')).toHaveCount(3);
    await expect(page.locator('.cast .word.lit')).toHaveCount(2);

    await event(stage, 'drawBow');
    await expect(page.locator('.cast .meter')).toHaveClass(/tone-bow/);
    await expect(page.locator('.cast .sec')).toHaveText('78%');

    await event(stage, 'castSplit');
    await expect(page.locator('.cast .meter')).toHaveCount(2);
    await expect(page.locator('.cast .meter').first()).toHaveClass(/is-slim/);

    await event(stage, 'castClear');
    await expect(page.locator('.cast')).toHaveCount(0);
    expect(stage.errors).toEqual([]);
  });

  test('world crosshair prompt renders themed LoreBox excerpt when present', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'loot');
    await expect(prompt(page).locator('.lore')).toHaveCount(0);
    await event(stage, 'promptLore');
    await expect(prompt(page).locator('.lore .lore-text')).toHaveText(/Daedric should always be worked on at night/);
    expect(stage.errors).toEqual([]);
  });

  test('TDM target lock reticle stays visible while center crosshair is hidden and respects settings toggle', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'typical');
    const lock = page.locator('.lock-at .target-lock');
    await expect(lock).toHaveCount(0);
    await expect(crosshair(page)).toHaveCount(1);

    // TDM locks onto a hostile enemy and hides Skyrim's center crosshair.
    await event(stage, 'tdmLock');
    await expect(crosshair(page)).toHaveCount(0);
    await expect(lock).toHaveCount(1);
    await expect(lock).toHaveClass(/foe/);
    const box1 = await lock.boundingBox();
    const { width, height } = page.viewportSize();
    expect(box1.x + box1.width / 2).toBeCloseTo(width * 0.58, 0);
    expect(box1.y + box1.height / 2).toBeCloseTo(height * 0.44, 0);

    // Switching targets moves the reticle and updates its tone.
    await event(stage, 'tdmSwitch');
    await expect(lock).toHaveCount(1);
    await expect(lock).toHaveClass(/friend/);
    const box2 = await lock.boundingBox();
    expect(box2.x + box2.width / 2).toBeCloseTo(width * 0.36, 0);

    // Turning the setting off hides the target lock reticle immediately; turning it back on restores it.
    await event(stage, 'targetLockSettingOff');
    await expect(lock).toHaveCount(0);
    await event(stage, 'targetLockSettingOn');
    await expect(lock).toHaveCount(1);

    // Unlocking removes the target lock reticle and brings the center crosshair back.
    await event(stage, 'tdmUnlock');
    await expect(lock).toHaveCount(0);
    await expect(crosshair(page)).toHaveCount(1);
    expect(stage.errors).toEqual([]);
  });

  test('TrueHUD special bar renders in Frost Aperture, Chalkline, and Target with color override and flash pulse', async ({ page }) => {
    const stage = await openStage(page, 'hud', 'typical');
    await expect(page.locator('.vital.special')).toHaveCount(0);
    await expect(target(page).locator('.special-bar')).toHaveCount(0);

    // Special bar appears when a TrueHUD mod reports non-resting value.
    await event(stage, 'specialBuild');
    const playerSpecial = page.locator('.me.frost .vital.special [role=meter]');
    const targetSpecial = target(page).locator('.special-bar [role=meter]');
    await expect(playerSpecial).toBeVisible();
    await expect(playerSpecial).toHaveAttribute('aria-valuenow', '42');
    await expect(playerSpecial).toHaveAttribute('aria-valuemax', '100');
    await expect(page.locator('.me.frost .vital.special .figures')).toHaveText('42 / 100');
    await expect(targetSpecial).toBeVisible();
    await expect(targetSpecial).toHaveAttribute('aria-valuenow', '65');
    await expect(targetSpecial).toHaveAttribute('aria-valuemax', '100');

    // Color override applies directly to bar fill.
    await event(stage, 'specialColor');
    await expect(playerSpecial.locator('.fill')).toHaveCSS('background-color', 'rgb(255, 51, 0)');
    await expect(targetSpecial.locator('.fill')).toHaveCSS('background-image', /rgb\(255,\s*51,\s*0\)/);

    // Flash pulse renders cleanly on both player and target special bars.
    await event(stage, 'specialFlash');
    await expect(playerSpecial.locator('.flash-pulse')).toHaveCount(1);
    await expect(targetSpecial.locator('.flash-pulse')).toHaveCount(1);

    // Chalkline also renders the special bar below the Magicka/Stamina pair.
    await event(stage, 'styleChalkline');
    const chalkSpecial = page.locator('.me.chalkline .vital.special [role=meter]');
    await expect(chalkSpecial).toBeVisible();
    await expect(chalkSpecial).toHaveAttribute('aria-valuenow', '42');
    await expect(chalkSpecial.locator('.fill')).toHaveCSS('background-color', 'rgb(255, 51, 0)');
    expect(stage.errors).toEqual([]);
  });
});
