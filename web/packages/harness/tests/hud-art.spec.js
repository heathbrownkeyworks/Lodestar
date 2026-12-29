// Which painted icon the HUD pages draw a thing with: a banner by its type and the name of its sound, an
// active effect by the game's numbers for it, a notification by the kind the plugin tells. No browser.
import { expect, test } from '@playwright/test';
import { art } from '../../ui/src/art.js';
import { artOf as bannerArt, used as bannerUsed } from '../../banners/src/art.js';
import { artOf as effectArt, used as effectUsed } from '../../effects/src/art.js';
import { artOf as noticeArt, used as noticeUsed } from '../../notifications/src/art.js';
import { used as survivalUsed } from '../../effects/src/survival.js';
import { placeArt } from '../../compass/src/marks.js';

const every = new Set(Object.values(art).flat());

test('every icon the three pages can ask for is one there is', () => {
  for (const name of [...bannerUsed, ...effectUsed, ...survivalUsed, ...noticeUsed]) expect(every.has(name), name).toBe(true);
});

test("every map marker type the compass can be told of is drawn with an icon there is, a hold's palace and city with their own", () => {
  for (let type = 0; type <= 65; type++) expect(every.has(placeArt(type)), `type ${type}: ${placeArt(type)}`).toBe(true);
  expect(placeArt(39)).toBe('map-palace-whiterun');
  expect(placeArt(40)).toBe('map-city-whiterun');
  expect(placeArt(52)).toBe('map-city-dawnstar');
});

test("a banner: its type decides first, then the word in its sound's name, and the star is left", () => {
  expect(bannerArt({ type: 1, sound: 'UISkillIncrease' })).toBe('skill-up');
  expect(bannerArt({ type: 2, sound: 'UILevelUp' })).toBe('level-up');
  expect(bannerArt({ type: 3, sound: 'UINewShoutLearned', dragon: 'FUS' })).toBe('word-of-power');
  expect(bannerArt({ type: 0, dragon: 'YOL' }), 'a word in the dragon tongue is a word of power').toBe('word-of-power');
  expect(bannerArt({ type: 1, sound: 'UIQuestFail' }), 'the type outranks the sound').toBe('skill-up');

  expect(bannerArt({ type: 0, sound: 'UIQuestStart' })).toBe('quest-started');
  expect(bannerArt({ type: 0, sound: 'UIQuestComplete' })).toBe('quest-completed');
  expect(bannerArt({ type: 0, sound: 'UIQuestFail' })).toBe('quest-failed');
  expect(bannerArt({ type: 0, sound: 'UIDiscoverLocation' })).toBe('location-discovered');
  expect(bannerArt({ type: 0, sound: 'UIDragonSoulAbsorbed' })).toBe('dragon-soul');
  expect(bannerArt({ type: 0, sound: 'uiquestcomplete' }), 'however the name is cased').toBe('quest-completed');

  for (const banner of [{ type: 0, sound: '' }, { type: 0, sound: 'UISomethingElse' }, { type: 0 }, {}, null, { sound: 7 }]) {
    expect(bannerArt(banner), JSON.stringify(banner)).toBe('lodestar');
  }
});

test('an effect: a disease and a poison by what cast them, then its archetype, what resists it, what it works on, its school', () => {
  const none = { from: -1, arch: -1, resist: -1, av: -1, school: -1 };
  expect(effectArt({ ...none, from: 1, av: 24 })).toBe('disease');
  expect(effectArt({ ...none, from: 5, resist: 40, av: 26, harm: true })).toBe('poison');

  expect(effectArt({ ...none, arch: 11, av: 54, school: 21 }), 'invisibility').toBe('eye');
  expect(effectArt({ ...none, arch: 12, school: 18 }), 'a light').toBe('torch');
  expect(effectArt({ ...none, arch: 18, school: 19 }), 'a summoned creature').toBe('summon');
  expect(effectArt({ ...none, arch: 36 }), 'beast form').toBe('werewolf');
  expect(effectArt({ ...none, arch: 46 }), 'vampire lord').toBe('vampire');
  expect(effectArt({ ...none, arch: 37 }), 'slow time').toBe('wait');

  expect(effectArt({ ...none, arch: 0, resist: 41, av: 24, harm: true }), 'what resists it outranks what it works on').toBe('fire');
  expect(effectArt({ ...none, arch: 0, resist: 43, av: 26, harm: true })).toBe('frost');
  expect(effectArt({ ...none, arch: 0, resist: 42, av: 25, harm: true })).toBe('shock');

  expect(effectArt({ ...none, arch: 34, av: 24 })).toBe('health');
  expect(effectArt({ ...none, arch: 34, av: 25 })).toBe('magicka');
  expect(effectArt({ ...none, arch: 34, av: 29 })).toBe('stamina');
  expect(effectArt({ ...none, arch: 34, av: 32 })).toBe('carry');
  expect(effectArt({ ...none, arch: 34, av: 39, school: 18 }), 'armour').toBe('ward');
  expect(effectArt({ ...none, arch: 0, av: 43 }), 'resist frost').toBe('frost');

  // A skill, by its own value, its modifier, its rate of advance and its power modifier.
  expect(effectArt({ ...none, av: 6 })).toBe('skill-one-handed');
  expect(effectArt({ ...none, av: 10 })).toBe('skill-smithing');
  expect(effectArt({ ...none, av: 23 })).toBe('skill-enchanting');
  expect(effectArt({ ...none, av: 96 })).toBe('skill-one-handed');
  expect(effectArt({ ...none, av: 113 })).toBe('skill-enchanting');
  expect(effectArt({ ...none, av: 114 + 9 })).toBe('skill-sneak');
  expect(effectArt({ ...none, av: 135 + 14 })).toBe('skill-destruction');

  expect(effectArt({ ...none, arch: 38, av: 1, school: 21 }), 'only its school places it').toBe('skill-illusion');

  expect(effectArt({ ...none, harm: false })).toBe('buff');
  expect(effectArt({ ...none, harm: true })).toBe('debuff');
  expect(effectArt({ ...none, av: 5, harm: false }), 'a value with no icon').toBe('buff');
  expect(effectArt({ ...none, av: 224 })).toBe('buff');
  expect(effectArt({ name: 'Old row', harm: true }), 'a row with no numbers at all').toBe('debuff');
  expect(effectArt(null)).toBe('buff');
});

test('a notification: an item added has the pouch, and every other line the lantern', () => {
  expect(noticeArt('added')).toBe('item-added');
  expect(noticeArt('removed')).toBe('info');
  expect(noticeArt('')).toBe('info');
  expect(noticeArt(undefined)).toBe('info');
});
