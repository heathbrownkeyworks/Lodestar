// Writes ../journal.json, the Journal's fixture: node fixtures/build/journal.mjs
// Every run writes the same file: what is random in the stress scenario comes from a generator with a fixed
// seed, and no clock is read. The data is invented, in the shape src/menus/journal.js says it reads.
import { writeFileSync } from 'node:fs';

// A generator of numbers from 0 up to 1 that gives the same ones every run (mulberry32).
function seeded(seed) {
  let a = seed;
  return () => {
    a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
const random = seeded(4201);
const below = (n) => Math.floor(random() * n);
const pick = (list) => list[below(list.length)];

const copy = (value) => JSON.parse(JSON.stringify(value));
const hex = (text) => Buffer.from(text, 'utf8').toString('hex').toUpperCase();
const two = (n) => String(n).padStart(2, '0');

// A save as the engine has it. kind: 'Save', 'Autosave' or 'Quicksave'. made: "YYYYMMDDhhmmss". more: what
// the fixture adds ({ warning }, { read: { corrupt: true } }, ...).
function save(who, kind, number, place, cell, played, made, level, more = {}) {
  const [hours, minutes] = [Math.floor(played / 60), played % 60];
  return {
    file: `${kind}${number}_${who.character}_0_${hex(who.name)}_${cell}_${String(hours).padStart(4, '0')}${two(minutes)}_${made}_${level}_1`,
    text: place,
    fileNum: kind === 'Save' ? number : kind === 'Autosave' ? 'AUTO' : 'QUICK',
    read: {
      name: who.name,
      raceName: who.raceName,
      level,
      playTime: `${String(hours).padStart(3, '0')}.${two(minutes)}.${two((number * 7) % 60)}`,
      dateString: `${Number(made.slice(4, 6))}/${Number(made.slice(6, 8))}/${made.slice(0, 4)} ${((Number(made.slice(8, 10)) + 11) % 12) + 1}:${made.slice(10, 12)} ${Number(made.slice(8, 10)) < 12 ? 'AM' : 'PM'}`,
    },
    ...more,
  };
}

const newestFirst = (saves) => saves.sort((a, b) => (a.made < b.made ? 1 : a.made > b.made ? -1 : 0)).map(({ made, ...rest }) => rest);

// An objective. state: 'done', 'failed', 'hidden' (yet to be given) or none; target: the game can show it on
// the map.
let targets = 0x000a1b00;
function objective(text, state, target = true) {
  return {
    text,
    completed: state === 'done',
    failed: state === 'failed',
    ...(target && state !== 'done' && state !== 'failed' ? { questTargetID: (targets += 3) } : {}),
    ...(state === 'hidden' ? { hidden: true } : {}),
  };
}

function quest(text, type, formID, active, completed, description, objectives) {
  return { text, formID, instance: 0, active, completed, type, description, objectives };
}

// The kinds of quest, by the game's numbers.
const MAIN = 1;
const COLLEGE = 2;
const THIEVES = 3;
const BROTHERHOOD = 4;
const COMPANIONS = 5;
const MISC = 6;
const DAEDRIC = 7;
const SIDE = 8;
const CIVIL_WAR = 9;
const DAWNGUARD = 10;
const DRAGONBORN = 11;

// ---------------------------------------------------------------------------------------------------------
// typical: a Nord some sixty hours in, with a house in Whiterun and every guild's door open.

const ragna = {
  name: 'Ragna',
  level: 27,
  progress: 0.62,
  date: "Loredas, 9:14 PM, 23rd of Sun's Dusk, 4E 201",
  raceName: 'Nord',
  location: 'Breezehome',
  cell: 'WhiterunBreezehome',
  played: 3672,
  character: '5A3C1F0E',
};
const darzhan = { name: "Dar'Zhan", raceName: 'Khajiit', character: '1B7E44A2' };
const elsinire = { name: 'Elsinire', raceName: 'High Elf', character: 'C09D3311' };

const typicalQuests = {
  showOnMap: true,
  miscShown: true,
  kept: { formID: 0x00021551, instance: 0 },
  list: [
    quest(
      'A Blade in the Dark',
      MAIN,
      0x0003372b,
      true,
      false,
      'Delphine, the innkeeper in Riverwood, is a member of the Blades. She took the Horn of Jurgen Windcaller from Ustengrav to draw me out. She believes the dragons are not just coming back, but being brought back to life, and that the next will rise from the burial mound near Kynesgrove.',
      [
        objective('Talk to Delphine in Riverwood', 'done'),
        objective('Locate the dragon burial site', 'done'),
        objective('Kill the dragon Sahloknir'),
        objective('Talk to Delphine', 'hidden'),
      ],
    ),
    quest(
      'Under Saarthal',
      COLLEGE,
      0x0001f251,
      false,
      false,
      "Tolfdir has taken the College's newest apprentices to the excavation at Saarthal. Deep in the ruin I found an amulet set into a wall, and taking it sprang a trap. A member of the Psijic Order then appeared to me alone, and warned that something dangerous has been set in motion.",
      [
        objective('Meet Tolfdir outside Saarthal', 'done'),
        objective('Follow Tolfdir', 'done'),
        objective('Find Arniel Gane', 'done'),
        objective('Search for magical artifacts (4/4)', 'done'),
        objective('Use the Saarthal Amulet to escape the trap', 'done'),
        objective('Tell Tolfdir about the vision', 'done'),
        objective('Find the danger within Saarthal'),
        objective('Talk to the Arch-Mage', 'hidden'),
      ],
    ),
    quest(
      'Loud and Clear',
      THIEVES,
      0x00021551,
      true,
      false,
      "Brynjolf has sent me to Goldenglow Estate, where the wood elf Aringoth has stopped paying the Guild its due. Maven Black-Briar wants him taught a lesson: I am to burn three of the estate's beehives, no more, and clear out the safe in the main house. Vex knows a way in through the old sewer.",
      [
        objective('Speak to Vex about Goldenglow Estate', 'done'),
        objective('(Optional) Enter Goldenglow using the sewer', 'done'),
        objective('Burn three bee hives (1/3)'),
        objective("Clear out Aringoth's safe"),
        objective('Return to Brynjolf', 'hidden'),
      ],
    ),
    quest(
      'Proving Honor',
      COMPANIONS,
      0x0001cef6,
      false,
      false,
      'Skjor says it is time for my Trial. A scholar has told the Companions where a fragment of Wuuthrad, the axe of Ysgramor, can be found. Farkas will come along as my Shield-Sibling, to see whether I am worthy of the Circle.',
      [objective('Speak to Farkas', 'done'), objective('Retrieve the fragment'), objective('Return to Jorrvaskr', 'hidden')],
    ),
    quest(
      'With Friends Like These...',
      BROTHERHOOD,
      0x0001ea51,
      false,
      false,
      'I woke in an abandoned shack to find a woman named Astrid watching me from the rafters. She leads the Dark Brotherhood, and the old woman I killed in Riften was a contract that was rightfully theirs. I owe her a kill. One of three bound captives has a contract out on them, and I am to choose who dies.',
      [objective('Speak with Astrid', 'done'), objective('Kill one of the captives', undefined, false), objective('Speak with Astrid', 'hidden')],
    ),
    quest(
      'The Black Star',
      DAEDRIC,
      0x00028ad6,
      true,
      false,
      "Aranea Ienith, the priestess at the Shrine of Azura, says the Daedric Prince has chosen me as her champion. I am to find an elven enchanter in a fortress 'endangered by water yet untouched by it', who can turn the brightest star as black as night. That sounds like Winterhold.",
      [
        objective("Find the elven mage from Aranea's vision", 'done'),
        objective('Speak to Nelacar', 'done'),
        objective("Find Azura's Star"),
        objective('Bring the Star to Aranea or Nelacar', 'hidden'),
      ],
    ),
    quest(
      'In My Time Of Need',
      SIDE,
      0x000d9508,
      false,
      false,
      "Alik'r warriors are searching Whiterun for a Redguard woman. Saadia, who serves drinks at the Bannered Mare, says they are assassins sent by the Aldmeri Dominion because she spoke out against it in Hammerfell. Their leader, Kematu, is hiding somewhere outside the city, and one of his men sits in the Dragonsreach dungeon.",
      [
        objective('Find the Redguard woman', 'done'),
        objective('Speak with Saadia', 'done'),
        objective("Talk to the Alik'r prisoner", 'done'),
        objective('Kill Kematu'),
        objective('Return to Saadia', 'hidden'),
      ],
    ),
    quest(
      'The Blessings of Nature',
      SIDE,
      0x0001f7a4,
      false,
      false,
      "The Gildergreen in Whiterun's Wind District was struck by lightning and is dying. Danica Pure-Spring of the Temple of Kynareth thinks sap from its parent tree, the Eldergleam, could revive it, but only Nettlebane, a blade kept by the hagravens of Orphan Rock, can cut the Eldergleam's bark. A pilgrim named Maurice asked to travel to the sanctuary with me.",
      [
        objective('Retrieve Nettlebane', 'done'),
        objective('Bring Nettlebane to Danica', 'done'),
        objective('(Optional) Follow Maurice', 'failed'),
        objective('Retrieve Eldergleam sap'),
        objective('Return to Danica', 'hidden'),
      ],
    ),
    quest(
      'The Jagged Crown',
      CIVIL_WAR,
      0x000e2d29,
      false,
      false,
      'Galmar Stone-Fist believes the Jagged Crown, the crown of the ancient High Kings, lies with King Borgas in Korvanjund. Ulfric means to have it before the Imperials do. I am to meet Galmar and his men outside the ruin.',
      [
        objective('Talk to Galmar', 'done'),
        objective('Meet Galmar outside Korvanjund'),
        objective('Retrieve the Jagged Crown', 'hidden'),
        objective('Deliver the crown to Ulfric Stormcloak', 'hidden'),
      ],
    ),
    quest(
      'Dawnguard',
      DAWNGUARD,
      0x02002f65,
      false,
      false,
      'I have heard that the Dawnguard, an old order of vampire hunters, is being re-formed at a fort in the canyon southeast of Riften, and that they will take anyone willing to fight.',
      [objective('Speak to the leader of the Dawnguard')],
    ),
    quest(
      'Dragonborn',
      DRAGONBORN,
      0x04017f8e,
      false,
      false,
      'I was attacked by cultists who called me a false Dragonborn. The orders they carried came from someone named Miraak, and they arrived on a ship out of Raven Rock, on the island of Solstheim.',
      [objective('Find out who sent the cultists', 'done'), objective('Travel to Solstheim')],
    ),
    quest(
      'The Golden Claw',
      SIDE,
      0x00039f1b,
      false,
      true,
      "Bandits stole a golden ornament in the shape of a dragon's claw from Lucan Valerius of the Riverwood Trader, and made for Bleak Falls Barrow. I took it from the thief Arvel the Swift, learned what it opens, and brought it back to Lucan.",
      [objective('Retrieve the Golden Claw', 'done'), objective('Find the secret of Bleak Falls Barrow', 'done'), objective('Bring the claw to Lucan', 'done')],
    ),
    quest(
      'The Horn of Jurgen Windcaller',
      MAIN,
      0x000242ba,
      false,
      true,
      'The Greybeards set me a last trial: to bring them the Horn of Jurgen Windcaller, their founder, from his tomb in Ustengrav. The horn was gone. In its place was a note asking me to rent the attic room at the Sleeping Giant Inn in Riverwood.',
      [
        objective('Retrieve the Horn of Jurgen Windcaller', 'done'),
        objective('Meet with whoever took the horn', 'done'),
        objective('Return the horn to Arngeir', 'done'),
      ],
    ),
    quest(
      'The Way of the Voice',
      MAIN,
      0x0002610c,
      false,
      true,
      'The Greybeards summoned me to High Hrothgar, on the slopes of the Throat of the World. They tested my Voice, taught me the second word of Unrelenting Force, and showed me how to sprint on the wind.',
      [
        objective('Speak to the Greybeards', 'done'),
        objective('Demonstrate your "Unrelenting Force" Shout (3/3)', 'done'),
        objective('Speak to Arngeir', 'done'),
      ],
    ),
    quest(
      'Dragon Rising',
      MAIN,
      0x0002610d,
      false,
      true,
      "A dragon attacked the Western Watchtower. I went with Irileth and the Whiterun guard to kill it, and when it died I took something from it. The guards say I am Dragonborn. Jarl Balgruuf has made me Thane of Whiterun.",
      [objective('Meet Irileth near the Western Watchtower', 'done'), objective('Kill the dragon', 'done'), objective('Report back to Jarl Balgruuf', 'done')],
    ),
    quest(
      'Bleak Falls Barrow',
      MAIN,
      0x000229f3,
      false,
      true,
      "Farengar Secret-Fire, the Jarl's court wizard, asked me to bring him the Dragonstone, a tablet said to map the dragon burial sites of Skyrim, from the depths of Bleak Falls Barrow.",
      [objective('Retrieve the Dragonstone', 'done'), objective('Deliver the Dragonstone to Farengar', 'done')],
    ),
    quest(
      'Before the Storm',
      MAIN,
      0x0002bf9b,
      false,
      true,
      'Riverwood lies undefended against the dragon that burned Helgen. I carried word to Jarl Balgruuf in Whiterun, who sent a detachment of guards.',
      [objective('Talk to the Jarl of Whiterun', 'done')],
    ),
    quest(
      'Unbound',
      MAIN,
      0x0003372a,
      false,
      true,
      'I was caught crossing the border and sent to Helgen for execution with Ulfric Stormcloak and his men. A dragon attacked before the axe fell, and I escaped through the keep.',
      [objective('Make your way to the Keep', 'done'), objective('Escape Helgen', 'done')],
    ),
    quest(
      'Take Up Arms',
      COMPANIONS,
      0x0001cef5,
      false,
      true,
      'Kodlak Whitemane, Harbinger of the Companions, let me try my arm against Vilkas in the yard behind Jorrvaskr. I am a whelp of the Companions now, and Farkas showed me where I sleep.',
      [objective('Speak to Kodlak Whitemane', 'done'), objective('Train with Vilkas', 'done'), objective("Give Vilkas' sword to Eorlund", 'done'), objective('Follow Farkas to your quarters', 'done')],
    ),
    quest(
      'First Lessons',
      COLLEGE,
      0x0001f24f,
      false,
      true,
      'Faralda let me cross the bridge to the College of Winterhold once I had shown her a spell. Mirabelle Ervine showed me the grounds, and Tolfdir taught his first lesson on wards.',
      [objective('Tour the College of Winterhold', 'done'), objective("Listen to Tolfdir's lecture", 'done')],
    ),
    quest(
      'A Chance Arrangement',
      THIEVES,
      0x0001f330,
      false,
      true,
      "A man named Brynjolf in Riften's market asked me to lift Madesi's silver ring and plant it on Brand-Shei while he held the crowd's attention.",
      [objective('Meet Brynjolf during daytime', 'done'), objective("Steal Madesi's ring", 'done'), objective("Plant Madesi's ring", 'done'), objective('Speak to Brynjolf', 'done')],
    ),
    quest(
      'Innocence Lost',
      BROTHERHOOD,
      0x0001ea50,
      false,
      true,
      'A boy in Windhelm, Aventus Aretino, was trying to summon the Dark Brotherhood. He took me for an assassin, and asked me to kill Grelod the Kind, who runs Honorhall Orphanage in Riften. I did.',
      [objective('Talk to Aventus Aretino', 'done'), objective('Kill Grelod the Kind', 'done'), objective('Tell Aventus Aretino that Grelod is dead', 'done')],
    ),
    quest(
      'Delayed Burial',
      MISC,
      0x0009f84a,
      false,
      true,
      "Cicero's wagon had lost a wheel on the road north of Whiterun, with his mother's coffin aboard. I talked the farmer Vantus Loreius into mending it.",
      [objective('Convince Loreius to fix the wheel', 'done'), objective('Talk to Cicero', 'done')],
    ),
  ],
  misc: [
    { text: 'Deliver Frost Salts to Farengar Secret-Fire', formID: 0x000b8c2d, instance: 0, active: true, completed: false, failed: false, questTargetID: 0x000a2c01 },
    { text: 'Bring one Mammoth Tusk to Ysolda', formID: 0x000b8c31, instance: 0, active: true, completed: false, failed: false, questTargetID: 0x000a2c04 },
    { text: "Find Queen Freydis's Sword for Oengul War-Anvil", formID: 0x000b8c44, instance: 0, active: false, completed: false, failed: false, questTargetID: 0x000a2c07 },
    { text: 'Kill the bandit leader located at Valtheim Towers', formID: 0x000b8c52, instance: 0, active: true, completed: false, failed: false, questTargetID: 0x000a2c0a },
    { text: 'Speak to the Jarl of Falkreath', formID: 0x000b8c60, instance: 0, active: false, completed: false, failed: false, questTargetID: 0x000a2c0d },
    { text: 'Visit the museum in Dawnstar', formID: 0x000b8c71, instance: 0, active: false, completed: false, failed: false, questTargetID: 0x000a2c10 },
    { text: 'Visit the Shrine of Azura', formID: 0x000b8c80, instance: 0, active: false, completed: true, failed: false },
    { text: 'Talk to Aventus Aretino', formID: 0x000b8c8e, instance: 0, active: false, completed: true, failed: false },
  ],
  waiting: [
    quest(
      'Diplomatic Immunity',
      MAIN,
      0x000242af,
      true,
      false,
      'Delphine has a plan to get me inside the Thalmor Embassy near Solitude, where Elenwen is hosting one of her parties. Her contact, a wood elf named Malborn, will smuggle in whatever gear I cannot do without.',
      [objective('Meet Delphine in Riverwood')],
    ),
    quest(
      'A Night To Remember',
      DAEDRIC,
      0x0001bb9b,
      false,
      false,
      'A man named Sam Guevenne has challenged me to a drinking contest, with a staff as the prize.',
      [objective('Win the drinking contest', undefined, false)],
    ),
  ],
};

const stat = (text, value) => ({ text, value });
const typicalStats = {
  categories: [
    {
      text: 'General',
      stats: [
        stat('Locations Discovered', 143),
        stat('Dungeons Cleared', 31),
        stat('Days Passed', 98),
        stat('Hours Slept', 212),
        stat('Hours Waiting', 57),
        stat('Standing Stones Found', 6),
        stat('Gold Found', 48213),
        stat('Most Gold Carried', 17640),
        stat('Chests Looted', 388),
        stat('Skill Increases', 412),
        stat('Skill Books Read', 19),
        stat('Food Eaten', 164),
        stat('Training Sessions', 22),
        stat('Books Read', 87),
        stat('Horses Owned', 1),
        stat('Houses Owned', 1),
        stat('Stores Invested In', 0),
        stat('Barters', 301),
        stat('Persuasions', 14),
        stat('Bribes', 2),
        stat('Intimidations', 5),
        stat('Diseases Contracted', 4),
        stat('Days as a Vampire', 0),
        stat('Days as a Werewolf', 0),
        stat('Necks Bitten', 0),
        stat('Vampirism Cures', 1),
        stat('Werewolf Transformations', 0),
        stat('Mauls', 0),
      ],
    },
    {
      text: 'Quest',
      stats: [
        stat('Quests Completed', 42),
        stat('Misc Objectives Completed', 66),
        stat('Main Quests Completed', 6),
        stat('Side Quests Completed', 17),
        stat('The Companions Quests Completed', 1),
        stat('College of Winterhold Quests Completed', 1),
        stat("Thieves' Guild Quests Completed", 2),
        stat('The Dark Brotherhood Quests Completed', 2),
        stat('Civil War Quests Completed', 1),
        stat('Daedric Quests Completed', 2),
        stat('Dawnguard Quests Completed', 0),
        stat('Dragonborn Quests Completed', 0),
        stat('Questlines Completed', 0),
      ],
    },
    {
      text: 'Combat',
      stats: [
        stat('People Killed', 271),
        stat('Animals Killed', 133),
        stat('Creatures Killed', 58),
        stat('Undead Killed', 204),
        stat('Daedra Killed', 9),
        stat('Automatons Killed', 12),
        stat('Favorite Weapon', 'Skyforge Steel Greatsword'),
        stat('Critical Strikes', 96),
        stat('Sneak Attacks', 71),
        stat('Backstabs', 8),
        stat('Weapons Disarmed', 3),
        stat('Brawls Won', 4),
        stat('Bunnies Slaughtered', 11),
      ],
    },
    {
      text: 'Magic',
      stats: [
        stat('Spells Learned', 23),
        stat('Favorite Spell', 'Healing'),
        stat('Favorite School', 'Restoration'),
        stat('Dragon Souls Collected', 5),
        stat('Words Of Power Learned', 11),
        stat('Words Of Power Unlocked', 5),
        stat('Shouts Learned', 7),
        stat('Shouts Unlocked', 4),
        stat('Shouts Mastered', 1),
        stat('Times Shouted', 139),
        stat('Favorite Shout', 'Unrelenting Force'),
      ],
    },
    {
      text: 'Crafting',
      stats: [
        stat('Soul Gems Used', 14),
        stat('Souls Trapped', 22),
        stat('Magic Items Made', 9),
        stat('Weapons Improved', 37),
        stat('Weapons Made', 48),
        stat('Armor Improved', 29),
        stat('Armor Made', 61),
        stat('Potions Mixed', 84),
        stat('Potions Used', 176),
        stat('Poisons Mixed', 12),
        stat('Poisons Used', 7),
        stat('Ingredients Harvested', 932),
        stat('Ingredients Eaten', 55),
        stat('Nirnroots Found', 9),
        stat('Wings Plucked', 41),
      ],
    },
    {
      text: 'Crime',
      stats: [
        stat('Total Lifetime Bounty', 3140),
        stat('Largest Bounty', 1090),
        stat('Locks Picked', 118),
        stat('Pockets Picked', 16),
        stat('Items Pickpocketed', 21),
        stat('Times Jailed', 1),
        stat('Days Jailed', 3),
        stat('Fines Paid', 2),
        stat('Jail Escapes', 0),
        stat('Items Stolen', 147),
        stat('Assaults', 6),
        stat('Murders', 2),
        stat('Horses Stolen', 1),
        stat('Trespasses', 9),
        stat('Eastmarch Bounty', 0),
        stat('Falkreath Bounty', 0),
        stat('Haafingar Bounty', 0),
        stat('Hjaalmarch Bounty', 0),
        stat('The Pale Bounty', 0),
        stat('The Reach Bounty', 0),
        stat('The Rift Bounty', 40),
        stat('Tribal Orcs Bounty', 0),
        stat('Whiterun Bounty', 0),
        stat('Winterhold Bounty', 0),
      ],
    },
  ],
};

const contentWarning = 'This save relies on content that is no longer present. Some objects may no longer be available. Continue Loading?';

const typicalSaves = newestFirst([
  { made: '20261121201327', ...save(ragna, 'Autosave', 1, 'Breezehome', 'WhiterunBreezehome', 3672, '20261121201327', 27) },
  { made: '20261121200410', ...save(ragna, 'Quicksave', 0, 'Whiterun', 'WhiterunOrigin', 3663, '20261121200410', 27) },
  { made: '20261121194502', ...save(ragna, 'Save', 58, 'Dragonsreach', 'WhiterunDragonsreach', 3644, '20261121194502', 27) },
  { made: '20261120231850', ...save(ragna, 'Save', 57, 'Skyrim', 'KynesgroveExterior01', 3581, '20261120231850', 26) },
  { made: '20261120220015', ...save(ragna, 'Autosave', 2, 'Ustengrav', 'Ustengrav01', 3530, '20261120220015', 26) },
  { made: '20261120213344', ...save(ragna, 'Save', 56, 'Ustengrav Depths', 'Ustengrav02', 3497, '20261120213344', 26) },
  { made: '20261118190122', ...save(ragna, 'Save', 55, 'High Hrothgar', 'HighHrothgar', 3212, '20261118190122', 24) },
  { made: '20261117224730', ...save(ragna, 'Save', 54, 'Sleeping Giant Inn', 'RiverwoodSleepingGiantInn', 3105, '20261117224730', 24) },
  { made: '20261115213009', ...save(ragna, 'Autosave', 3, 'Riften', 'RiftenOrigin', 2890, '20261115213009', 22) },
  { made: '20261115204418', ...save(ragna, 'Save', 53, 'Goldenglow Estate', 'GoldenglowEstate01', 2861, '20261115204418', 22, { warning: contentWarning }) },
  { made: '20261112181533', ...save(ragna, 'Save', 52, 'Hall of the Elements', 'WinterholdCollegeHallOfTheElements', 2440, '20261112181533', 20) },
  { made: '20261108220956', ...save(ragna, 'Save', 41, 'Jorrvaskr', 'WhiterunJorrvaskr', 1806, '20261108220956', 16) },
  { made: '20261102195712', ...save(ragna, 'Save', 30, 'Bleak Falls Barrow', 'BleakFallsBarrow01', 371, '20261102195712', 6, { read: { corrupt: true }, shot: false }) },
  { made: '20261101172203', ...save(ragna, 'Save', 1, 'Helgen Keep', 'HelgenKeep01', 9, '20261101172203', 1) },
  { made: '20261119222114', ...save(darzhan, 'Save', 12, 'The Ragged Flagon', 'RiftenRaggedFlagon', 742, '20261119222114', 9) },
  { made: '20261119214001', ...save(darzhan, 'Autosave', 1, 'Riften', 'RiftenOrigin', 721, '20261119214001', 9) },
  { made: '20261114163322', ...save(darzhan, 'Save', 3, 'Riverwood', 'RiverwoodOrigin', 96, '20261114163322', 3) },
  { made: '20260914230551', ...save(elsinire, 'Save', 203, 'Apocrypha', 'DLC2Apocrypha01', 11344, '20260914230551', 61) },
  { made: '20260830211207', ...save(elsinire, 'Save', 150, 'Castle Volkihar', 'DLC1VampireCastleGuildhall', 8125, '20260830211207', 48) },
]);

const check = (text, ID, value, more = {}) => ({ text, movieType: 2, ID, value, ...more });
const slider = (text, ID, value, more = {}) => ({ text, movieType: 0, ID, value, ...more });
const steps = (text, ID, value, options, more = {}) => ({ text, movieType: 1, ID, value, options, ...more });

const difficulty = ['$Very Easy', '$Easy', '$Normal', '$Hard', '$Very Hard', '$Legendary'];
const saveOnPause = ['$5 Mins', '$10 Mins', '$15 Mins', '$30 Mins', '$45 Mins', '$60 Mins', '$Disabled'];
const survivalQuestion = 'Survival Mode makes Skyrim a harsher land: you must eat, sleep and keep warm, and fast travel is disabled. Do you want to change this setting?';

const typicalSettings = [
  {
    text: '$Gameplay',
    entries: [
      check('$Invert Y', 1, 0, { defaultVal: 0 }),
      slider('$Look Sensitivity', 2, 0.35, { defaultVal: 0.3 }),
      check('$Vibration', 3, 1, { defaultVal: 1, disabled: true }),
      check('$360 Controller', 4, 0),
      check('$SaveGameMissingCreationsCheck', 5, 1, { defaultVal: 1 }),
      check('$Survival Mode', 6, 0, { asks: survivalQuestion }),
      steps('$Difficulty', 7, 3, difficulty, { defaultVal: 2 }),
      check('$Show Floating Markers', 8, 1, { defaultVal: 1 }),
      check('$Save on Rest', 9, 1, { defaultVal: 1 }),
      check('$Save on Wait', 10, 0, { defaultVal: 1 }),
      check('$Save on Travel', 11, 1, { defaultVal: 1 }),
      steps('$Save on Pause', 12, 2, saveOnPause, { defaultVal: 1 }),
      // The game gives this one no id on a PC, and the movie takes it out.
      { text: '$Use Kinect Commands', movieType: 2 },
    ],
  },
  {
    text: '$Display',
    entries: [
      slider('$Brightness', 20, 0.5, { defaultVal: 0.5 }),
      slider('$HUD Opacity', 21, 0.9, { defaultVal: 1 }),
      slider('$Actor Fade', 22, 0.6, { defaultVal: 0.5 }),
      slider('$Item Fade', 23, 0.4, { defaultVal: 0.5 }),
      slider('$Object Fade', 24, 0.55, { defaultVal: 0.5 }),
      slider('$Grass Fade', 25, 0.45, { defaultVal: 0.5 }),
      slider('$Shadow Fade', 26, 0.35, { defaultVal: 0.5 }),
      slider('$Light Fade', 27, 0.7, { defaultVal: 0.5 }),
      slider('$Specularity Fade', 28, 0.55, { defaultVal: 0.5 }),
      slider('$Tree LOD Fade', 29, 0.8, { defaultVal: 0.5 }),
      check('$Crosshair', 30, 1, { defaultVal: 1 }),
      check('$Dialogue Subtitles', 31, 1, { defaultVal: 0 }),
      check('$General Subtitles', 32, 0, { defaultVal: 0 }),
      slider('$DDOF Intensity', 33, 0.5, { defaultVal: 0.5 }),
    ],
  },
  {
    text: '$Audio',
    entries: [
      slider('$Master', 40, 1, { defaultVal: 1 }),
      slider('Effects', 41, 0.8, { defaultVal: 1 }),
      slider('Footsteps', 42, 0.6, { defaultVal: 1 }),
      slider('Music', 43, 0.45, { defaultVal: 1 }),
      slider('Voice', 44, 1, { defaultVal: 1 }),
    ],
  },
];

// A binding: the action's name for the game, in the player's language when that differs, and what is bound.
const binding = (text, buttonName, more = {}) => ({ text, buttonName, ...more });
const inOrder = (rows) => rows.map((row, sortIndex) => ({ ...row, sortIndex }));

const keyboardControls = inOrder([
  binding('Forward', 'W'),
  binding('Back', 'S'),
  binding('Strafe Left', 'A'),
  binding('Strafe Right', 'D'),
  binding('Left Attack/Block', 'Mouse2', { name: 'Left Hand' }),
  binding('Right Attack/Block', 'Mouse1', { name: 'Right Hand' }),
  binding('Activate', 'E'),
  binding('Ready Weapon', 'R', { name: 'Ready/Sheathe' }),
  binding('Tween Menu', 'Tab', { name: 'Character Menu' }),
  binding('Toggle POV', 'F'),
  binding('Jump', 'Space'),
  binding('Sprint', 'R-Alt', { defaultButton: 'L-Alt' }),
  binding('Shout', 'Z', { name: 'Shout/Power' }),
  binding('Sneak', 'L-Ctrl'),
  binding('Run', 'L-Shift'),
  binding('Toggle Always Run', 'CapsLock'),
  binding('Auto-Move', 'C'),
  binding('Favorites', 'Q'),
  binding('Hotkey1', '1', { name: 'Hotkey 1' }),
  binding('Hotkey2', '2', { name: 'Hotkey 2' }),
  binding('Hotkey3', '3', { name: 'Hotkey 3' }),
  binding('Hotkey4', '4', { name: 'Hotkey 4' }),
  binding('Hotkey5', '5', { name: 'Hotkey 5' }),
  binding('Hotkey6', '6', { name: 'Hotkey 6' }),
  binding('Hotkey7', '7', { name: 'Hotkey 7' }),
  binding('Hotkey8', '8', { name: 'Hotkey 8' }),
  binding('Quicksave', 'F5'),
  binding('Quickload', 'F9'),
  binding('Wait', 'Y', { defaultButton: 'T' }),
  binding('Journal', 'J'),
  binding('Pause', 'Esc', { fixed: true }),
  binding('Quick Inventory', 'I'),
  binding('Quick Magic', 'P'),
  binding('Quick Stats', '', { defaultButton: 'Slash' }),
  binding('Quick Map', 'M'),
]);

const gamepadControls = inOrder([
  binding('Move', '360_LS', { fixed: true }),
  binding('Look', '360_RS', { fixed: true }),
  binding('Left Attack/Block', '360_LT', { name: 'Left Hand' }),
  binding('Right Attack/Block', '360_RT', { name: 'Right Hand' }),
  binding('Activate', '360_A'),
  binding('Ready Weapon', '360_X', { name: 'Ready/Sheathe' }),
  binding('Tween Menu', '360_B', { name: 'Character Menu' }),
  binding('Toggle POV', '360_R3'),
  binding('Jump', '360_Y'),
  binding('Sprint', '360_LB'),
  binding('Shout', '360_RB', { name: 'Shout/Power' }),
  binding('Sneak', '360_L3'),
  binding('Favorites', '360_DPAD_UP'),
  binding('Wait', '360_Back'),
  binding('Journal', '360_Start', { fixed: true }),
]);

const skills = [
  ['Alchemy', 'An alchemist brews potions and poisons at an alchemy lab. Eat an ingredient to learn its first effect.'],
  ['Alteration', 'The School of Alteration bends the physical world: armour of oak, stone and ebony for the flesh, light in dark places, breath under water.'],
  ['Archery', 'Bows and crossbows strike from afar. Hold the attack to draw fully, and strike unseen for a great deal more damage.'],
  ['Block', 'Block with a shield or a two-handed weapon to turn aside much of a blow. A bash staggers the one it lands on.'],
  ['Conjuration', 'A conjurer raises the dead and calls creatures and weapons out of Oblivion, and binds souls to gems.'],
  ['Destruction', 'The School of Destruction turns fire, frost and shock on an enemy. Fire burns on, frost takes Stamina, shock takes Magicka.'],
  ['Enchanting', 'Disenchant a magic item at an arcane enchanter to learn its enchantment, then lay it on another item with a filled soul gem.'],
  ['Heavy Armor', 'Iron, steel, dwarven, orcish, ebony, dragonplate and daedric armour turn the most damage and weigh the most.'],
  ['Illusion', 'An illusionist works on the mind: calm, fear, fury, courage, and the arts of going unseen and unheard.'],
  ['Light Armor', 'Hide, leather, elven, scaled, glass and dragonscale armour weigh little and leave more Stamina for fighting.'],
  ['Lockpicking', 'Turn the pick, then the lock. A pick that is far from the sweet spot breaks quickly.'],
  ['One-Handed', 'Swords, war axes, maces and daggers. A weapon in each hand strikes fast but cannot block.'],
  ['Pickpocket', 'Sneak up behind someone and activate them to look in their pockets. Heavier and dearer things are harder to take.'],
  ['Restoration', 'The School of Restoration heals, wards against spells and turns the undead.'],
  ['Smithing', 'Forge arms and armour at a forge, sharpen weapons at a grindstone and temper armour at a workbench.'],
  ['Sneak', 'Move unseen and unheard. The eye on the crosshair opens as you are noticed.'],
  ['Speech', 'A silver tongue buys low and sells high, and persuades, bribes or frightens people into helping.'],
  ['Two-Handed', 'Greatswords, battleaxes and warhammers hit hardest and slowest of all.'],
];

const typicalHelp = {
  topics: [
    { index: 0, text: 'Combat', body: 'Press [Ready Weapon] to draw or sheathe your weapons and spells.\n\nUse [Right Attack/Block] to attack with your right hand, and [Left Attack/Block] to block, or to attack with whatever is in your left hand. Hold an attack to make a power attack, which uses Stamina.\n\nWhen your Health is low, back away and heal. Enemies who are badly hurt may run, or beg for mercy.' },
    { index: 1, text: 'Sprinting', body: 'Hold [Sprint] to sprint. Sprinting uses Stamina, and you cannot sprint when you carry more than you can bear.' },
    { index: 2, text: 'Sneaking', body: 'Press [Sneak] to crouch and move quietly. An eye on the crosshair shows how close you are to being noticed.\n\nAn attack on an enemy who has not noticed you does extra damage. Daggers, bows and light footwear all help.' },
    { index: 3, text: 'Shouts', body: 'A Shout is made of up to three Words of Power, found on ancient walls across Skyrim. A word must be unlocked with the soul of a dragon before it can be used.\n\nPress [Shout] to use the first word of the Shout you have ready. Hold it longer for the second and third.' },
    { index: 4, text: 'Favorites', body: 'In the Items and Magic menus, press [Toggle POV] to mark something as a favorite.\n\nPress [Favorites] during play to open the Favorites menu without leaving the game. Hold [Hotkey1] to [Hotkey8] over a favorite to bind it to that key.' },
    { index: 5, text: 'Lockpicking', body: 'Move the pick, then press [Forward] to turn the lock. If the lock stops turning, ease off before the pick snaps and try another place.\n\nHarder locks have a smaller place where they open.' },
    { index: 6, text: 'Crime and Punishment', body: 'If you are seen breaking the law you earn a bounty in that hold. Guards will try to arrest you: you can pay the fine, go to jail, or resist.\n\nTime in jail costs you progress toward your next skill levels. Killing every witness removes the bounty.' },
    { index: 7, text: 'Leveling', body: 'You gain experience as your skills increase. When the bar fills, open the Skills menu to choose more Magicka, Health or Stamina, and a perk.\n\nSleeping in a bed makes skills improve faster for a time.' },
    { index: 8, text: 'Skills', body: skills.map(([name, what]) => `${name}\n${what}`).join('\n\n') },
    { index: 9, text: 'Waiting', body: 'Press [Wait] to let time pass. You cannot wait while enemies are near, while trespassing or while taking damage.' },
    { index: 10, text: 'Saving', body: 'Press [Quicksave] to save where you stand, and [Quickload] to go back to that save. The game also saves when you rest, wait and travel, if the settings say so.' },
    { index: 11, text: 'Followers', body: 'Some people will travel with you if asked. A follower carries what you give them, fights beside you and can be told to wait or to do something by holding [Activate] on them.' },
    { index: 12, text: 'Horses', body: 'Buy a horse at a stable outside most cities. Press [Activate] to mount, [Sprint] to gallop and [Sneak] to dismount.\n\nA horse you own waits where you leave it and travels with you when you fast travel.' },
    { index: 13, text: 'Fast Travel', body: 'Open the map with [Quick Map] and choose a place you have already discovered to travel there. Time passes as it would on the road.\n\nYou cannot fast travel indoors, while enemies are near, or in [Creation Club] Survival Mode.' },
    { index: 14, text: 'Diseases', body: 'Animals, traps and the undead carry diseases, each of which weakens you in its own way. A shrine or a Cure Disease potion will cure them.\n\nSanguinare Vampiris, left three days, becomes vampirism.' },
    { index: 15, text: '$HelpTopicSurvival', title: '$HelpTopicSurvival', body: 'In Survival Mode you must eat, sleep and keep warm. Hunger, fatigue and cold each lower one of Health, Magicka and Stamina until they are dealt with.' },
  ],
  buttons: {},
};

// The Lodestar Settings page's panel (LodestarSettings.cpp, SettingsStore::Panel): every surface in the order
// main.cpp adds them, each with its switch first ("enabled") and its own settings after, and Core's theme. The
// Tab menu and the Journal have none: off, each would take away the way back. The values are the defaults.
const on = (section, title, fields = []) => ({ section, title, fields: [{ key: 'enabled', label: 'Enabled', value: true }, ...fields] });
const ms = (key, label, value, min, max, step) => ({ key, label, min, max, step, unit: 'ms', value });
const typicalLodestar = [
  { section: 'core', title: 'Lodestar', fields: [{ key: 'theme', label: 'Theme', choices: [{ value: 'skyrim', label: 'Skyrim' }], value: 'skyrim' }] },
  on('notifications', 'Notifications', [
    ms('holdMs', 'A line stays', 5000, 500, 60000, 250),
    ms('openMs', 'The first lines coming in', 620, 0, 3000, 20),
    ms('closeMs', 'The last lines leaving', 560, 0, 3000, 20),
    ms('rowInMs', 'A line arriving', 240, 0, 2000, 20),
    ms('rowOutMs', 'A line leaving', 200, 0, 2000, 20),
    ms('moveMs', 'Lines closing up', 240, 0, 2000, 20),
    { key: 'maxRows', label: 'Most lines at once', min: 1, max: 3, step: 1, unit: '', value: 3 },
  ]),
  on('subtitles', 'Subtitles'),
  on('banners', 'Banners'),
  on('effects', 'Active effects', [{ key: 'showBelow', label: 'Show once this little is left (0: always)', min: 0, max: 3600, step: 10, unit: 's', value: 180 }]),
  on('widgets', "HUD widgets in Lodestar's look"),
  on('vitals', 'Health, magicka and stamina'),
  on('followers', 'Follower frame'),
  on('compass', 'Compass', [
    { key: 'details', label: 'Show what you face', value: true },
    { key: 'height', label: 'Height arrow', value: true },
    { key: 'questLabel', label: 'Quest marker shows', choices: [{ value: 'objective', label: 'The objective' }, { value: 'target', label: 'Who or where' }], value: 'objective' },
    { key: 'undiscovered', label: 'Undiscovered places', choices: [{ value: 'shown', label: 'Shown' }, { value: 'unknown', label: 'As "?"' }, { value: 'hidden', label: 'Hidden' }], value: 'shown' },
    { key: 'foes', label: 'Enemy markers', value: true },
    { key: 'inside', label: 'City places from outside', value: true },
    { key: 'clock', label: 'Clock and date', value: true },
  ]),
  on('tracker', 'Quest tracker'),
  on('crosshair', 'Crosshair and stealth'),
  on('prompt', 'Activation prompt'),
  on('target', 'Target bar'),
  // The defaults are quick loot's stand-in's (src/menus/quickloot.js kSettings). The two keys are a kind of
  // their own: Accept on one waits for a press.
  on('quickloot', 'FastLoot', [
    { key: 'inCombat', label: 'Show in combat', value: true },
    { key: 'whenEmpty', label: 'Show when empty', value: false },
    { key: 'thirdPerson', label: 'Show in third person', value: true },
    { key: 'mounted', label: 'Show on horseback', value: false },
    { key: 'bodies', label: 'Dead people', value: true },
    { key: 'animals', label: 'Dead animals and creatures', value: true },
    { key: 'dragons', label: 'Dead dragons', value: true },
    {
      key: 'anchor',
      label: 'Stands at',
      choices: [
        ['topLeft', 'Top left'], ['top', 'Top'], ['topRight', 'Top right'],
        ['left', 'Left'], ['center', 'Middle'], ['right', 'Right'],
        ['bottomLeft', 'Bottom left'], ['bottom', 'Bottom'], ['bottomRight', 'Bottom right'],
      ].map(([value, label]) => ({ value, label })),
      value: 'center',
    },
    { key: 'offsetX', label: 'Moved across', min: -960, max: 960, step: 10, unit: 'px', value: 370 },
    { key: 'offsetY', label: 'Moved down', min: -540, max: 540, step: 10, unit: 'px', value: -35 },
    { key: 'scale', label: 'Size', min: 0.5, max: 2, step: 0.1, unit: '×', value: 1 },
    { key: 'opacity', label: 'Opacity', min: 0, max: 100, step: 5, unit: '%', value: 100 },
    { key: 'emptyOpacity', label: 'Opacity when empty', min: 0, max: 100, step: 5, unit: '%', value: 30 },
    { key: 'minRows', label: 'Fewest rows', min: 0, max: 20, step: 1, unit: '', value: 0 },
    { key: 'maxRows', label: 'Most rows', min: 1, max: 20, step: 1, unit: '', value: 7 },
    {
      key: 'columns',
      label: 'Columns',
      choices: [
        { value: 'vwr', label: 'Value, Weight, V/W' },
        { value: 'vrw', label: 'Value, V/W, Weight' },
        { value: 'vw', label: 'Value, Weight' },
        { value: 'none', label: 'None' },
      ],
      value: 'vwr',
    },
    {
      key: 'sort',
      label: 'Order',
      choices: [
        { value: 'default', label: 'Gold, quest items, most valuable' },
        { value: 'value', label: 'Most valuable' },
        { value: 'ratio', label: 'Most value per weight' },
        { value: 'weight', label: 'Lightest' },
        { value: 'name', label: 'Name' },
      ],
      value: 'default',
    },
    { key: 'keyTakeAll', label: 'Take All key', kind: 'key', value: 'KeyR' },
    { key: 'keySearch', label: 'Search key', kind: 'key', value: 'KeyQ' },
  ]),
  on('nameplates', 'Nameplates', [{ key: 'walls', label: 'Hide behind walls', value: true }]),
  on('favorites', 'Favorites menu'),
  on('inventory', 'Inventory'),
  on('magic', 'Magic'),
  on('container', 'Container'),
  on('barter', 'Barter'),
  on('gift', 'Gift'),
  on('crafting', 'Crafting'),
  on('message', 'Message boxes'),
  on('uiext', 'UIExtensions menus'),
  on('sleep', 'Waiting and sleeping'),
  on('training', 'Training'),
  on('levelup', 'Level up'),
  on('racemenu', 'Character (RaceMenu)'),
  on('skills', 'Skills and perks'),
  on('dialogue', 'Dialogue'),
  on('map', 'Map'),
  on('mainmenu', 'Main menu'),
  on('loading', 'Loading screens', [{ key: 'hideGameText', label: "Hide the game's level meter and tip", value: true }]),
  // Unit frames (Portraits.cpp): always on, so no switch. A group with an action field (kind "action": no value, a
  // button labelled by `act`), shown only while frames is "portraits" (shownWhen).
  {
    section: 'portraits',
    title: 'Unit frames',
    fields: [
      { key: 'frames', label: 'Show', choices: [{ value: 'portraits', label: 'Portraits' }, { value: 'simple', label: 'Simple' }], value: 'portraits' },
      { key: 'retake', label: 'Retake portraits', kind: 'action', act: 'Retake', shownWhen: { key: 'frames', value: 'portraits' } },
    ],
  },
];

// The stress panel: the typical one with a part another plugin added that no page names, a setting with no
// value, and a number whose name is long.
const stressLodestar = [
  ...typicalLodestar,
  on('modded', 'A part of Lodestar added by a plugin no page knows, with a name long enough to need two lines', [
    { key: 'nothing', label: 'A setting that has no value' },
    { key: 'distance', label: 'How far away a thing may be before it is no longer drawn at all', min: 0, max: 100000, step: 500, unit: 'units', value: 25000 },
  ]),
];

const typicalSystem = {
  mcm: true,
  onPC: true,
  batch: 30,
  clock: '20261121201400',
  shut: { save: false, load: false, settings: false, controls: false, quit: false },
  own: { saves: true, settings: true, controls: true, help: true },
  saves: typicalSaves,
  settings: typicalSettings,
  controls: { device: 'keyboard', keyboard: keyboardControls, gamepad: gamepadControls, reserved: ['Esc', 'Tilde', 'F12'] },
  help: typicalHelp,
  lodestar: typicalLodestar,
};

const typical = {
  tab: 0,
  tabsDisabled: false,
  closeKeys: ['KeyJ'],
  translations: {
    $MISCELLANEOUS: 'Miscellaneous',
    $SaveGameMissingCreationsCheck: 'Missing Creations Warning',
    '$DDOF Intensity': 'Depth of Field',
    '$360 Controller': 'Controller',
    $HelpTopicSurvival: 'Survival Mode',
  },
  player: ragna,
  quests: typicalQuests,
  stats: typicalStats,
  system: typicalSystem,
};

// ---------------------------------------------------------------------------------------------------------
// empty: a new game, in the cart to Helgen. Nothing done, nothing saved, and what the game may leave out
// is left out.

const empty = {
  tab: 0,
  tabsDisabled: false,
  player: { name: 'Prisoner', level: 1, raceName: 'Nord', location: 'Skyrim', cell: 'HelgenExterior', played: 4, character: 'A0B1C2D3' },
  quests: {
    showOnMap: true,
    miscShown: true,
    list: [],
    misc: [],
    waiting: [
      quest('Unbound', MAIN, 0x0003372a, true, false, 'I was caught crossing the border and sent to Helgen for execution, in a cart with Ulfric Stormcloak and his men.', [
        objective('Make your way to the Keep'),
      ]),
    ],
  },
  stats: {
    categories: typicalStats.categories.map((category) => ({
      text: category.text,
      // The game has counted no magic yet in this one, and gives the category no stats.
      stats: category.text === 'Magic' ? [] : category.stats.map(({ text, value }) => (typeof value === 'number' ? { text, value: 0 } : { text })),
    })),
  },
  system: {
    mcm: false,
    onPC: true,
    batch: 30,
    clock: '20261122090000',
    saves: [],
    settings: copy(typicalSettings).map((category) => ({
      ...category,
      entries: category.entries.map((entry) => ({ ...entry, value: entry.defaultVal ?? entry.value })),
    })),
    controls: {
      device: 'keyboard',
      keyboard: keyboardControls.map(({ defaultButton, ...row }) => ({ ...row, buttonName: defaultButton ?? row.buttonName })),
      gamepad: gamepadControls,
    },
    help: { topics: typicalHelp.topics.slice(0, 4).map(({ index, text, body }) => ({ index, text, body })) },
    lodestar: typicalLodestar,
  },
};

// ---------------------------------------------------------------------------------------------------------
// stress: a save of many hundred hours on a long load order. Everything is long, and much is odd.

const longName = 'Hrothmund Red-Snow the Unyielding, Thane of the Nine Holds, Harbinger, Arch-Mage, Listener and Guildmaster';

const sentences = [
  'The Jarl would not hear of it until the snows had closed the pass, and by then the garrison at the fort had gone a month without word.',
  'An old Nord at the inn swears the barrow was sealed in the time of the Dragon Cult, and that whatever was shut in there was not meant to be let out.',
  'I am to carry the letter by hand, show it to no one, and burn it if the Thalmor so much as look at me.',
  "The College's records say only that the staff was 'lost', which among mages can mean stolen, sold, hidden or eaten.",
  'Three farms along the White River have been raided since Last Seed, each on a night when both moons were dark.',
  'The Khajiit caravan will be camped outside the walls until Morndas, and after that I will have to chase them halfway to Markarth.',
  'Whoever built the mechanism wanted it found: the Dwemer do not leave a lever in plain sight by accident.',
  'She paid in advance, in old Imperial septims with the face of Tiber Septim worn nearly smooth.',
  'The court wizard thinks it is a matter for the Vigilants of Stendarr, and the Vigilants think it is a matter for someone expendable.',
  'If the Greybeards are right, the Word carved there has not been spoken aloud since the Dragon War.',
  'The steward wants it done quietly, the housecarl wants it done quickly, and the Jarl has not been told at all.',
  'There is a draugr at the bottom of that crypt with a name, a crown and a great many reasons to stay where he is.',
  'I was promised a share of whatever is in the vault, which is how I know there is nothing in the vault.',
  'The ship leaves Windhelm at dawn with or without me, and Gjalund is not a man who waits.',
  'The priestess says the shrine must be cleansed before Sun’s Dawn, when the Daedric Prince’s summoning day comes round.',
  'Somebody has been leaving nightshade on the doorstep of the Hall of the Dead, one blossom each night, and Andurs has stopped sleeping.',
];
const markup = [
  "<font color='#FF0000'>This line is red in the game's own Journal.</font> This one is not.",
  'The note reads: <i>"Bring the <b>Elder Scroll</b> to &lt;Alias=Location&gt; before <Global=DaysLeft> days have passed."</i>',
  'Objective text with an unfilled tag: <Alias.ShortName=QuestGiver> wants <Global=Count>/<Global=Total> of them.<br>And a line break tag.',
  '[pagebreak]\n\\n A literal backslash-n, a tab\there, and a non-breaking space.',
  'Ærlig talt: «Þat var ekki ek» — sagði hún — „ich weiß es nicht“, 黒檀の刃, Довакин, التنين, 🐉🗡️, é (combining), ​(zero width).',
];
const paragraphs = (count, withMarkup) =>
  Array.from({ length: count }, (_, i) => (withMarkup && i === 1 ? pick(markup) : Array.from({ length: 2 + below(4) }, () => pick(sentences)).join(' '))).join('\n\n');

const verbs = ['Kill', 'Find', 'Rescue', 'Deliver', 'Steal', 'Recover', 'Investigate', 'Escort', 'Clear out', 'Speak to', 'Destroy', 'Collect'];
const things = [
  'the bandit leader',
  'the Forsworn Briarheart',
  'the giant',
  "Queen Freydis's Sword",
  'the dragon',
  'the vampire master',
  'the Dwemer centurion dynamo core',
  'the stolen shipment of Black-Briar Reserve',
  'the missing apprentice',
  'the Helm of Winterhold',
  'ten nirnroot',
  'the letter from the East Empire Company',
];
const places = [
  'Bleak Falls Barrow',
  'Valtheim Towers',
  'Broken Oar Grotto',
  'Blackreach',
  'the Ratway Warrens',
  'Labyrinthian',
  'Mzulft',
  'Druadach Redoubt',
  'Northwatch Keep',
  'the Soul Cairn',
  'Tel Mithryn',
  'the Forgotten Vale',
];
const oddNames = [
  'The Extraordinarily Long and Winding Tale of the Courier Who Carried a Letter from Solitude to Riften by Way of Every Hold Capital, Two Giant Camps and a Dragon Lair, and Back Again (Part 37 of 112)',
  "<font color='#a00000'>The Blood Matron's</font> Bargain",
  'Ærlig & Björk — «Vinterblót» · „Þorri“',
  'ドラゴンボーンの帰還 — 第三章',
  'عودة التنين',
  '🐉 Dragon Rising, Again 🐉',
  '$MQ101_QUEST_NAME',
  'Supercalifragilisticexpialidocious_Quest_Editor_ID_That_Was_Never_Given_A_Proper_Name_By_Its_Author_And_Has_No_Spaces_Anywhere_In_It_At_All_0x0500ABCD',
  'Tabs\tand\ttabs',
  '   ',
  '',
  'A name\nwith a line break in it',
  "Robert'); DROP TABLE Quests;--",
  '&lt;Alias=Hold&gt; Bounty &amp; Reward',
  'null',
];

const stressQuests = { showOnMap: true, miscShown: false, kept: { formID: 0x05000800 + 219, instance: 0 }, list: [], misc: [], waiting: [] };
for (let i = 0; i < 420; i += 1) {
  const completed = i % 5 >= 2;
  const many = i % 7 === 3;
  const count = i % 23 === 11 ? 0 : many ? 15 + below(26) : 1 + below(5);
  const done = completed ? count : below(count);
  const objectives = Array.from({ length: count }, (_, at) => {
    const state = at < done ? (below(9) === 0 ? 'failed' : 'done') : !completed && at > done + 2 ? 'hidden' : undefined;
    const text =
      at % 13 === 12
        ? ''
        : at % 11 === 10
          ? `${pick(verbs)} ${pick(things)} in ${pick(places)}, and then, once that is done and not before, return by way of ${pick(places)} and ${pick(places)} to tell everyone who asked, in the order in which they asked, what became of it (${at}/${count})`
          : `${pick(verbs)} ${pick(things)} in ${pick(places)}${at % 4 === 1 ? ` (${below(9)}/${9 + below(90)})` : ''}`;
    return objective(text, state, at % 3 !== 2);
  });
  const text = i % 9 === 4 ? oddNames[((i - 4) / 9) % oddNames.length] : `${pick(verbs)} ${pick(things)} in ${pick(places)}${i % 6 === 0 ? ` (${i})` : ''}`;
  const q = {
    text,
    // Every sixth is another instance of the quest before it, as the game's repeating quests are.
    formID: 0x05000800 + (i % 6 === 5 ? i - 1 : i),
    instance: i % 6 === 5 ? 1 + (i % 4) : 0,
    active: !completed && i % 3 === 0,
    completed,
    type: i % 15, // 12 to 14 are kinds the page has no name for
    description: paragraphs(i % 10 === 7 ? 9 : 1 + below(4), i % 11 === 5),
    objectives,
  };
  // What a mod's quest may come without.
  if (i % 37 === 30) delete q.type;
  if (i % 41 === 20) delete q.instance;
  if (i % 43 === 21) delete q.objectives;
  if (i % 47 === 23) delete q.description;
  stressQuests.list.push(q);
}
for (let i = 0; i < 160; i += 1) {
  stressQuests.misc.push({
    text: i % 17 === 9 ? `${pick(verbs)} ${pick(things)} for the steward of whichever hold it was that asked, who has since been replaced, exiled or eaten, in ${pick(places)}, ${pick(places)} or ${pick(places)}` : `${pick(verbs)} ${pick(things)} in ${pick(places)}`,
    // Two objectives of one quest now and then.
    formID: 0x05010000 + (i % 10 === 9 ? i - 1 : i),
    instance: 0,
    active: i % 4 === 0,
    completed: i % 6 === 5,
    failed: i % 29 === 28,
    ...(i % 5 === 4 ? {} : { questTargetID: 0x05020000 + i }),
  });
}
// The two objectives of one quest are tracked together.
for (const second of stressQuests.misc.filter((_, i) => i % 10 === 9)) {
  second.active = stressQuests.misc.find((other) => other.formID === second.formID).active;
}

const modStats = Array.from({ length: 80 }, (_, i) => {
  const value = [2147483647, -1, 0.30000000000000004, 1e21, '', 'A value that is a sentence, because some mod thought a stat was a good place to keep its settings', 0, 123456789012, true, 3.5][i % 10];
  return stat(i % 8 === 3 ? `ModStat_${i}_Untranslated_Key_With_No_Spaces_In_It_Whatsoever_And_A_Long_Tail` : `Times ${pick(things)} was mentioned near ${pick(places)}`, value);
});
const stressStats = {
  categories: typicalStats.categories.map((category, at) => ({
    text: at === 5 ? 'Crime, Punishment, Bounties, Fines and Other Misunderstandings with the Hold Guard' : category.text,
    stats: [
      ...category.stats.map(({ text, value }) => stat(text, typeof value === 'number' ? value * 37 + 1009 : `${value} of the Nine Holds, Reforged and Renamed`)),
      ...(at === 0 ? modStats : []),
      ...(at === 2 ? [stat('Favorite Weapon (Left Hand, When Dual Wielding, On Horseback)', "Hrothmund's Extremely Long-Named Ebony War Axe of the Blessed and Unrelenting Northern Wind")] : []),
    ],
  })),
};

const stressPlayer = {
  name: longName,
  level: 252,
  progress: 1.3,
  date: 'Middas, 12:59 AM, 28th of Evening Star (The Old Life Festival, by the reckoning of the Imperial Geographic Society), 4E 1201',
  raceName: 'Nord (Vampire Lord, Werewolf)',
  location: 'The Forgotten Vale, Inner Sanctum of Auri-El, Chantry of the Arch-Curate Vyrthur (Upper Balcony)',
  cell: 'DLC1_Forgotten_Vale_Inner_Sanctum',
  played: 599999,
  character: 'FFFF0001',
};

const stressCharacters = [
  stressPlayer,
  { name: "J'zargo-ri Dar'Khaj the Extremely Long-Named Moon Sugar Merchant of Senchal, Late of Elsweyr", raceName: 'Khajiit', character: '0BADF00D' },
  { name: 'Ælfhild Þórsdóttir', raceName: 'Nord', character: '11110002' },
  { name: '龍の子', raceName: 'ハイエルフ', character: '11110003' },
  { name: 'محارب', raceName: 'Redguard', character: '11110004' },
  { name: 'A', raceName: 'Argonian', character: '11110005' },
  { name: 'Dovahkiin 🐉', raceName: 'Dark Elf', character: '11110006' },
  { name: "Robert'); DROP TABLE Saves;--", raceName: 'Breton', character: '11110007' },
  { name: '<b>Bold</b> & <i>Italic</i>', raceName: '<Race>', character: '11110008' },
  { name: 'Zero​Width', raceName: 'Wood Elf', character: '11110009' },
  { name: 'Prisoner', raceName: 'Orc', character: '1111000A' },
  { name: 'Prisoner', raceName: 'Imperial', character: '1111000B' },
];
const stressPlaces = [
  ['Skyrim', 'Tamriel'],
  ['Blackreach', 'Blackreach'],
  ['Breezehome', 'WhiterunBreezehome'],
  ['Sovngarde', 'Sovngarde'],
  [stressPlayer.location, stressPlayer.cell],
  ["The Midden Dark, beneath the College of Winterhold, by the Atronach Forge (don't touch the gauntlet)", 'WinterholdCollegeMiddenDark'],
  ['Windhelm, Palace of the Kings Upstairs', 'WindhelmPalaceOfTheKingsUpstairs'],
  ['', 'aaaUnnamedCell'],
  ['ソルスセイム', 'DLC2SolstheimWorld'],
  ['Apocrypha', 'DLC2_Apocrypha_Untold_Legends'],
];

const stressSaves = [];
let numbered = 0;
for (let i = 0; i < 340; i += 1) {
  const who = i < 130 || i % 3 === 0 ? stressCharacters[0] : stressCharacters[1 + (i % (stressCharacters.length - 1))];
  const [place, cell] = stressPlaces[(i * 7 + below(3)) % stressPlaces.length];
  // Newest first: a save every few hours back from the 20th of Sun's Dusk.
  const hoursBack = i * 5 + below(4);
  const day = 20 - Math.floor(hoursBack / 24) % 20;
  const month = 11 - Math.floor(hoursBack / 480);
  const made = `2026${two(month)}${two(day)}${two(23 - (hoursBack % 24))}${two(below(60))}${two(below(60))}`;
  const played = Math.max(1, (who === stressCharacters[0] ? stressPlayer.played : 40000) - i * 113);
  const level = who === stressCharacters[0] ? Math.max(1, 252 - Math.floor(i / 2)) : 1 + ((i * 13) % 80);
  const kind = i % 9 === 0 ? 'Autosave' : i % 31 === 5 ? 'Quicksave' : 'Save';
  const number = kind === 'Save' ? 5000 - (numbered += 1) * 3 : kind === 'Autosave' ? 1 + (i % 3) : 0;
  let one = save(who, kind, number, place, cell, played, made, level);
  if (i % 53 === 17) one = { ...one, read: { corrupt: true }, shot: false };
  else if (i % 61 === 40) one = { ...one, read: { obsolete: true }, shot: false };
  else if (i % 47 === 9) one.warning = contentWarning;
  // A save named in the console: its file's name tells nothing.
  if (i % 44 === 21) one = { ...one, file: ['before alduin', 'test', 'coc qasmoke backup (do not delete!!)', 'ｆｕｌｌ　ｗｉｄｔｈ'][Math.floor(i / 44) % 4], character: who.character, fileNum: 9000 + i };
  // One whose file was renamed from another save's: the game reads what the name does not say.
  if (i === 6) one.read = { ...one.read, name: 'Somebody Else Entirely', level: 80 };
  stressSaves.push(one);
}

const stressSettings = [
  {
    text: '$Gameplay',
    entries: [
      ...copy(typicalSettings[0].entries),
      check('A setting whose label a translation made far longer than the menu was drawn for: Missing Creations Warning on Load, Save and Autosave', 100, 1, { defaultVal: 0 }),
      steps('Difficulty of the Second Kind (a mod)', 101, 9, ['Novice', 'Apprentice', 'Adept', 'Expert', 'Master', 'A choice with a very long name that will not fit between the two arrows of the control by any means'], { defaultVal: 0 }),
      steps('Choices the game gave none of', 102, 0, []),
      steps('One choice only', 103, 0, ['The only one']),
      slider('A slider the game gave 170%', 104, 1.7, { defaultVal: 0.5 }),
      slider('A slider the game gave less than nothing', 105, -0.25),
      check('A check the game gave 7', 106, 7),
      check('A check the game gave true', 107, true, { defaultVal: false }),
      { text: 'A setting with no kind of control', ID: 108, value: 1 },
      check('<font color="#ff0000">Markup</font> &amp; entities in a label 🐉 黒檀', 109, 0, { disabled: true }),
      check('', 110, 0),
      ...Array.from({ length: 40 }, (_, i) => check(`Mod toggle ${i + 1}: ${pick(verbs)} ${pick(things)}`, 200 + i, i % 2, { disabled: i % 9 === 8 })),
    ],
  },
  {
    text: '$Display',
    entries: [...copy(typicalSettings[1].entries).map((entry, i) => ({ ...entry, disabled: i % 4 === 3 })), ...Array.from({ length: 30 }, (_, i) => slider(`ENB passthrough ${i + 1}`, 300 + i, ((i * 7) % 21) / 20, { defaultVal: 0.5 }))],
  },
  {
    text: '$Audio',
    entries: [
      slider('$Master', 40, 0.05, { defaultVal: 1 }),
      ...Array.from({ length: 48 }, (_, i) =>
        slider(i % 6 === 2 ? `AudioCategory_Mod_${i}_With_An_Editor_ID_For_A_Name_Because_Nobody_Wrote_One_For_It` : `${['Effects', 'Footsteps', 'Music', 'Voice', 'Ambient', 'Weather'][i % 6]} (${pick(places)})`, 400 + i, ((i * 3) % 21) / 20, { defaultVal: 1 }),
      ),
    ],
  },
];

const stressKeys = ['NumPadEnter', 'R-Ctrl', 'Mouse5', 'Mouse8', 'F13', 'ScrollLock', 'A key with a name that is longer than the column it is shown in', '', 'ß', 'PrintSrcn'];
const stressControls = {
  device: 'keyboard',
  keyboard: inOrder([
    ...keyboardControls.map(({ sortIndex, ...row }) => row),
    ...Array.from({ length: 60 }, (_, i) =>
      binding(`ModEvent_${i}_${pick(verbs).replace(/ /g, '')}`, stressKeys[i % stressKeys.length], {
        ...(i % 5 === 0 ? {} : { name: i % 7 === 3 ? `A very long name for a control that a mod added: ${pick(verbs)} ${pick(things)} in ${pick(places)}` : `${pick(verbs)} ${pick(things)}` }),
        fixed: i % 11 === 10,
      }),
    ),
  ]),
  gamepad: inOrder([...gamepadControls.map(({ sortIndex, ...row }) => row), ...Array.from({ length: 12 }, (_, i) => binding(`ModPadEvent_${i}`, i % 3 ? '360_DPAD_DOWN' : '', { name: `Pad action ${i + 1}` }))]),
  reserved: ['Esc', 'Tilde', 'F12'],
};

const brackets = [
  'A control the game knows: [Sprint]. One it does not: [Teleport]. Empty brackets: []. An open one that never closes: [Activate',
  'Two together: [Jump][Sneak]. Nested: [[Ready Weapon]]. Unbound: [Quick Stats]. Not a control at all: [1/3] and [sic].',
  '    ',
  '\tA line that starts with a tab and ends with spaces.   ',
  "<font color='#FF0000'>Markup, were the field's plain text to keep any:</font> &lt;b&gt;bold&lt;/b&gt; &amp; <i>italic</i>.",
];
const stressHelp = {
  topics: [
    ...Array.from({ length: 140 }, (_, i) => ({
      // The game's own order, which is not the movie's.
      index: (i * 37) % 140,
      text:
        i % 20 === 7
          ? `$HELP_TOPIC_${i}`
          : i % 15 === 4
            ? `${pick(things)}: everything the Imperial Geographic Society has seen fit to print about it, with corrections`
            : `${['Alchemy', 'Blocking', 'Cooking', 'Dragons', 'Enchanting', 'Followers', 'Guilds', 'Horses', 'Jail', 'Marriage', 'Mining', 'Shouts', 'Smithing', 'Werewolves'][i % 14]} ${1 + Math.floor(i / 14)}`,
      ...(i % 6 === 1 ? { title: `${pick(verbs)} ${pick(things)}`.toUpperCase() } : {}),
      body: i === 3 ? '' : i === 5 ? Array.from({ length: 400 }, (_, line) => `${line + 1}. ${pick(sentences)}${line % 9 === 0 ? ' Press [Activate].' : ''}`).join('\n') : `${paragraphs(1 + below(6), false)}\r\n\r\n${brackets[i % brackets.length]}`,
    })),
    { index: 140, text: 'A title and no text', title: 'A title and no text', body: '' },
  ],
  buttons: { 'Creation Club': 'F1' },
};

const stress = {
  tab: 0,
  tabsDisabled: false,
  closeKeys: ['KeyJ', 'F1', 'NumpadAdd'],
  translations: { $MISCELLANEOUS: 'Miscellaneous Objectives (and Other Errands)', '$DDOF Intensity': 'Depth of Field', $HELP_TOPIC_7: 'A topic the game translated' },
  player: stressPlayer,
  quests: stressQuests,
  stats: stressStats,
  system: {
    mcm: true,
    onPC: true,
    batch: 30,
    clock: '20261121000000',
    allRow: true,
    saves: stressSaves,
    settings: stressSettings,
    controls: stressControls,
    help: stressHelp,
    lodestar: stressLodestar,
  },
};

// ---------------------------------------------------------------------------------------------------------
// States worth seeing on their own, each the typical game with one thing changed.

const tabsDisabled = { ...copy(typical), tab: 2, tabsDisabled: true };
tabsDisabled.system.shut.save = true;

const statsTab = { ...copy(typical), tab: 1 };

const gamesOwn = { ...copy(typical), tab: 2 };
gamesOwn.system.own = { saves: false, settings: false, controls: false, help: false };

const fixture = {
  menu: 'journal',
  invented: true,
  note: 'Invented data, not captured from the game. Written by fixtures/build/journal.mjs: change that and run it. Replace with a capture in phase 2.',
  scenarios: {
    typical: { label: 'Level 27, sixty hours in: every questline begun', data: typical },
    empty: { label: 'A new game: no quests, no saves, nothing counted', data: empty },
    stress: { label: '420 quests, 340 saves, long names, odd characters, missing fields', data: stress },
    tabsDisabled: { label: 'The game has shut every tab but System, and saving', data: tabsDisabled },
    statsTab: { label: 'Opened on General Stats, where it was closed last', data: statsTab },
    gamesOwn: { label: "A movie Lodestar does not know: saves, settings, controls and help are the game's own Journal's", data: gamesOwn },
  },
};

// Short values on one line, long ones a member to a line: the file can be read and compared.
function written(value, indent = '') {
  const flat = JSON.stringify(value);
  if (flat.length <= 150 || typeof value !== 'object' || value === null) return flat;
  const inner = `${indent}  `;
  if (Array.isArray(value)) return `[\n${value.map((item) => inner + written(item, inner)).join(',\n')}\n${indent}]`;
  return `{\n${Object.entries(value)
    .map(([name, member]) => `${inner}${JSON.stringify(name)}: ${written(member, inner)}`)
    .join(',\n')}\n${indent}}`;
}

writeFileSync(new URL('../journal.json', import.meta.url), `${written(fixture)}\n`);
