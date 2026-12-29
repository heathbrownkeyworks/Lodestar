// Writes ../skills.json, the fixture of the skills and perks menu (the game's StatsMenu). All of it is
// invented, not captured from the game: the 18 trees are unmodded Skyrim's, written from memory.
// Run from web/packages/harness: node fixtures/build/skills.mjs
// The same file every run: what varies comes from a seeded generator. The script stops, and writes nothing,
// when a tidy scenario breaks a rule of the game (see the check at the end).
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// ---- One perk, as the menu reads it ----

// A perk with all its ranks, at its place on the game's grid (x across, y up from the root). Each rank is
// [name, the skill level it needs, what it says]. Whether it is taken is added for each scenario.
const perk = (id, x, y, parents, ranks) => ({ id, x, y, parents, ranks: ranks.map(([name, level, description]) => ({ name, level, description })) });

// A perk of one rank.
const one = (name, level, description) => [[name, level, description]];
// A perk of several ranks under one name: the levels they need, and what the at-th says.
const ranked = (name, levels, say) => levels.map((level, at) => [name, level, say(at)]);
// The first perk of most trees: five ranks, at 0, 20, 40, 60 and 80, each worth 20% more.
const fifths = (name, say) => ranked(name, [0, 20, 40, 60, 80], (at) => say(20 * (at + 1)));

const forge = (what) => `Can create ${what} at forges, and improve them twice as much.`;
const more = ['extra', 'more', 'even more'];
const critical = (weapons) => (at) => `Attacks with ${weapons} have a ${10 + 5 * at}% chance of doing ${['', 'more ', 'even more '][at]}critical damage.`;

// The five perks of a school of magic that halve the cost of its spells.
const grades = ['Novice', 'Apprentice', 'Adept', 'Expert', 'Master'];
const half = (grade, school) => one(`${grade} ${school}`, grades.indexOf(grade) * 25, `Cast ${grade} level ${school} spells for half magicka.`);
const dual = (school) => one(`${school} Dual Casting`, 20, `Dual casting ${/^[AI]/.test(school) ? 'an' : 'a'} ${school} spell overcharges the effects into an even more powerful version.`);

// ---- The 18 trees of the unmodded game, laid out by hand to look something like their constellations ----

const trees = {
  // The anvil: light armors up the left, heavy up the right, both ways meet at Dragon Armor.
  Smithing: [
    perk(0, 5, 0, [], one('Steel Smithing', 0, forge('Steel armor and weapons'))),
    perk(1, 2.5, 1, [0], one('Elven Smithing', 30, forge('Elven armor and weapons'))),
    perk(2, 1.5, 2.5, [1], one('Advanced Armors', 50, forge('Scaled and Plate armor'))),
    perk(3, 2.5, 4, [2], one('Glass Smithing', 70, forge('Glass armor and weapons'))),
    perk(4, 7.5, 1, [0], one('Dwarven Smithing', 30, forge('Dwarven armor and weapons'))),
    perk(5, 8.5, 2.2, [4], one('Orcish Smithing', 50, forge('Orcish armor and weapons'))),
    perk(6, 8.5, 3.4, [5], one('Ebony Smithing', 80, forge('Ebony armor and weapons'))),
    perk(7, 7.5, 4.4, [6], one('Daedric Smithing', 90, forge('Daedric armor and weapons'))),
    perk(8, 5, 5, [3, 7], one('Dragon Armor', 100, forge('Dragon armor and Dragonbone weapons'))),
    perk(9, 5, 2, [0], one('Arcane Blacksmith', 60, 'You can improve magical weapons and armor.')),
  ],

  HeavyArmor: [
    perk(0, 5, 0, [], fifths('Juggernaut', (percent) => `Increases armor rating for Heavy Armor by ${percent}%.`)),
    perk(1, 3, 1.5, [0], one('Fists of Steel', 30, 'Unarmed attacks with Heavy Armor gauntlets do their armor rating in extra damage.')),
    perk(2, 2, 3, [1], one('Cushioned', 50, 'Half damage from falling if wearing all Heavy Armor: head, chest, hands, feet.')),
    perk(3, 2.5, 4.5, [2], one('Conditioning', 70, "Heavy Armor weighs nothing and doesn't slow you down when worn.")),
    perk(4, 6.5, 1.5, [0], one('Well Fitted', 30, '25% Armor bonus if wearing all Heavy Armor: head, chest, hands, feet.')),
    perk(5, 7.5, 3, [4], one('Tower of Strength', 50, '50% less stagger when wearing only Heavy Armor.')),
    perk(6, 7, 4.3, [5], one('Matching Set', 70, 'Additional 25% Armor bonus if wearing a matched set of Heavy Armor.')),
    perk(7, 6, 5.5, [6], one('Reflect Blows', 100, '10% chance to reflect melee damage back to the enemy while wearing all Heavy Armor: head, chest, hands, feet.')),
  ],

  Block: [
    perk(0, 5, 0, [], ranked('Shield Wall', [0, 20, 40, 60, 80], (at) => `Blocking is ${20 + 5 * at}% more effective.`)),
    perk(1, 2.5, 1.5, [0], one('Deflect Arrows', 30, 'Arrows that hit the shield do no damage.')),
    perk(2, 2, 3, [1], one('Elemental Protection', 50, 'Blocking with a shield reduces incoming fire, frost, and shock damage by 50%.')),
    perk(3, 3, 4.5, [2], one('Block Runner', 70, 'Able to move faster with a shield raised.')),
    perk(4, 7.5, 1.5, [0], one('Power Bash', 30, 'Able to do a power bash.')),
    perk(5, 8, 3, [4], one('Deadly Bash', 50, 'Bashing does five times more damage.')),
    perk(6, 7, 4.5, [5], one('Disarming Bash', 70, 'Chance to disarm when power bashing.')),
    perk(7, 5, 5.5, [3, 6], one('Shield Charge', 100, 'Sprinting with a shield raised knocks down most targets.')),
    perk(8, 5, 2, [0], one('Quick Reflexes', 30, "Time slows down if you are blocking during an enemy's power attack.")),
  ],

  TwoHanded: [
    perk(0, 5, 0, [], fifths('Barbarian', (percent) => `Two-Handed weapons do ${percent}% more damage.`)),
    perk(1, 5, 1.6, [0], one("Champion's Stance", 20, 'Power attacks with two-handed weapons cost 25% less stamina.')),
    perk(2, 1.5, 1.8, [0], ranked('Limbsplitter', [30, 60, 90], (at) => `Attacks with battle axes cause ${more[at]} bleeding damage.`)),
    perk(3, 3.2, 2.4, [0], ranked('Deep Wounds', [30, 60, 90], critical('greatswords'))),
    perk(4, 8, 2, [0], ranked('Skull Crusher', [30, 60, 90], (at) => `Attacks with warhammers ignore ${25 * (at + 1)}% of armor.`)),
    perk(5, 6.5, 3, [1], one('Devastating Blow', 50, 'Standing power attacks do 25% bonus damage with a chance to decapitate your enemies.')),
    perk(6, 4.2, 3.6, [1], one('Great Critical Charge', 50, 'Can do a two-handed power attack while sprinting that does double critical damage.')),
    perk(7, 5.5, 4.6, [5, 6], one('Sweep', 70, 'Sideways power attacks with two-handed weapons hit all targets in front of you.')),
    perk(8, 5.5, 5.8, [7], one('Warmaster', 100, 'Backwards power attack has a 25% chance to paralyze the target.')),
  ],

  OneHanded: [
    perk(0, 5, 0, [], fifths('Armsman', (percent) => `One-Handed weapons do ${percent}% more damage.`)),
    perk(1, 5, 1.6, [0], one('Fighting Stance', 20, 'Power attacks with one-handed weapons cost 25% less stamina.')),
    perk(2, 1, 1.8, [0], ranked('Hack and Slash', [30, 60, 90], (at) => `Attacks with war axes cause ${more[at]} bleeding damage.`)),
    perk(3, 2.6, 2.4, [0], ranked('Bone Breaker', [30, 60, 90], (at) => `Attacks with maces ignore ${25 * (at + 1)}% of armor.`)),
    perk(4, 7.4, 2.4, [0], ranked('Bladesman', [30, 60, 90], critical('swords'))),
    perk(5, 9, 1.8, [0], ranked('Dual Flurry', [30, 50], (at) => `Dual wielding attacks are ${[20, 35][at]}% faster.`)),
    perk(6, 9.2, 3.4, [5], one('Dual Savagery', 70, 'Dual wielding power attacks do 50% bonus damage.')),
    perk(7, 4, 3.4, [1], one('Savage Strike', 50, 'Standing power attacks do 25% bonus damage with a chance to decapitate your enemies.')),
    perk(8, 6, 3.4, [1], one('Critical Charge', 50, 'Can do a one-handed power attack while sprinting that does double critical damage.')),
    perk(9, 5, 5, [7, 8], one('Paralyzing Strike', 100, 'Backwards power attack has a 25% chance to paralyze the target.')),
  ],

  // Archery.
  Marksman: [
    perk(0, 5, 0, [], fifths('Overdraw', (percent) => `Bows do ${percent}% more damage.`)),
    perk(1, 3.5, 1.5, [0], one('Eagle Eye', 30, 'Pressing Block while aiming will zoom in your view.')),
    perk(2, 2, 2.8, [1], ranked('Steady Hand', [40, 60], (at) => `Zooming in with a bow slows time by ${[25, 50][at]}%.`)),
    perk(3, 4, 3, [1], one('Power Shot', 50, 'Arrows stagger all but the largest opponents 50% of the time.')),
    perk(4, 4.2, 4.4, [3], one('Quick Shot', 70, 'Can draw a bow 30% faster.')),
    perk(5, 6.8, 1.5, [0], ranked('Critical Shot', [30, 60, 90], (at) => [
      '10% chance of a critical hit that does extra damage.',
      '15% chance of a critical hit that does 25% more critical damage.',
      '20% chance of a critical hit that does 50% more critical damage.',
    ][at])),
    perk(6, 7.6, 3, [5], one("Hunter's Discipline", 50, 'Recover twice as many arrows from dead bodies.')),
    perk(7, 7, 4.4, [6], one('Ranger', 60, 'Able to move faster with a drawn bow.')),
    perk(8, 5.6, 5.6, [4, 7], one('Bullseye', 100, '15% chance of paralyzing the target for a few seconds.')),
  ],

  LightArmor: [
    perk(0, 5, 0, [], fifths('Agile Defender', (percent) => `Increase armor rating for Light armor by ${percent}%.`)),
    perk(1, 5, 1.5, [0], one('Custom Fit', 30, '25% Armor bonus if wearing all Light Armor: head, chest, hands, feet.')),
    perk(2, 3.2, 2.8, [1], one('Unhindered', 50, "Light Armor weighs nothing and doesn't slow you down when worn.")),
    perk(3, 3, 4.2, [2], one('Wind Walker', 60, 'Stamina regenerates 50% faster in all Light Armor: head, chest, hands, feet.')),
    perk(4, 7, 3.4, [1], one('Matching Set', 70, 'Additional 25% Armor bonus if wearing a matched set of Light Armor.')),
    perk(5, 5, 5.5, [3, 4], one('Deft Movement', 100, '10% chance of avoiding all damage from a melee attack while wearing all Light Armor: head, chest, hands, feet.')),
  ],

  Sneak: [
    perk(0, 5, 0, [], ranked('Stealth', [0, 20, 40, 60, 80], (at) => `You are ${20 + 5 * at}% harder to detect when sneaking.`)),
    perk(1, 3.2, 1.4, [0], one('Backstab', 30, 'Sneak attacks with one-handed weapons now do six times damage.')),
    perk(2, 2.2, 2.8, [1], one('Deadly Aim', 40, 'Sneak attacks with bows now do three times damage.')),
    perk(3, 1.6, 4.2, [2], one("Assassin's Blade", 50, 'Sneak attacks with daggers now do a total of fifteen times normal damage.')),
    perk(4, 6.6, 1.4, [0], one('Muffled Movement', 30, 'Noise from armor is reduced 50%.')),
    perk(5, 7.6, 2.6, [4], one('Light Foot', 40, "You won't trigger pressure plates.")),
    perk(6, 7.4, 3.9, [5], one('Silent Roll', 50, 'Sprinting while sneaking executes a silent forward roll.')),
    perk(7, 6.2, 4.8, [6], one('Silence', 70, 'Walking and running does not affect detection.')),
    perk(8, 4.8, 5.6, [7], one('Shadow Warrior', 100, 'Crouching stops combat for a moment and forces distant opponents to search for a target.')),
  ],

  Lockpicking: [
    perk(0, 5, 0, [], one('Novice Locks', 0, 'Novice locks are much easier to pick.')),
    perk(1, 5, 1.2, [0], one('Apprentice Locks', 25, 'Apprentice locks are much easier to pick.')),
    perk(2, 3, 2, [1], one('Quick Hands', 40, 'Able to pick locks without being noticed.')),
    perk(3, 1.8, 3.2, [2], one('Wax Key', 50, "Automatically gives you a copy of a picked lock's key if it has one.")),
    perk(4, 5.4, 2.5, [1], one('Adept Locks', 50, 'Adept locks are much easier to pick.')),
    perk(5, 7.4, 3, [4], one('Golden Touch', 60, 'Find more gold in chests.')),
    perk(6, 8.6, 4.1, [5], one('Treasure Hunter', 70, '50% greater chance of finding special treasure.')),
    perk(7, 5, 3.9, [4], one('Expert Locks', 75, 'Expert locks are much easier to pick.')),
    perk(8, 3.4, 4.6, [7], one('Locksmith', 80, 'Pick starts close to the lock opening position.')),
    perk(9, 2.4, 5.8, [8], one('Unbreakable', 100, 'Lockpicks never break.')),
    perk(10, 5.8, 5.4, [7], one('Master Locks', 100, 'Master locks are much easier to pick.')),
  ],

  Pickpocket: [
    perk(0, 5, 0, [], fifths('Light Fingers', (percent) => `Pickpocketing bonus of ${percent}%. Item weight and value reduce pickpocketing odds.`)),
    perk(1, 5, 1.4, [0], one('Night Thief', 30, '+25% chance to pickpocket if the target is asleep.')),
    perk(2, 2.6, 2.2, [1], one('Poisoned', 40, 'Silently harm enemies by placing poisons in their pockets.')),
    perk(3, 5, 2.9, [1], one('Cutpurse', 40, 'Pickpocketing gold is 50% easier.')),
    perk(4, 7.6, 2.4, [1], one('Extra Pockets', 50, 'Carrying capacity is increased by 100.')),
    perk(5, 3.4, 4, [3], one('Keymaster', 60, 'Pickpocketing keys almost always works.')),
    perk(6, 6.2, 4.2, [3], one('Misdirection', 70, 'Can pickpocket equipped weapons.')),
    perk(7, 6.6, 5.6, [6], one('Perfect Touch', 100, 'Can pickpocket equipped items.')),
  ],

  // Speech.
  Speechcraft: [
    perk(0, 5, 0, [], ranked('Haggling', [0, 20, 40, 60, 80], (at) => `Buying and selling prices are ${10 + 5 * at}% better.`)),
    perk(1, 3.4, 1.3, [0], one('Allure', 30, '10% better prices with the opposite sex.')),
    perk(2, 2.4, 2.5, [1], one('Merchant', 50, 'Can sell any type of item to any kind of merchant.')),
    perk(3, 2, 3.7, [2], one('Investor', 70, 'Can invest 500 gold with a shopkeeper to increase his available gold permanently.')),
    perk(4, 2.6, 4.9, [3], one('Fence', 90, 'Can barter stolen goods with any merchant you have invested in.')),
    perk(5, 4, 5.8, [4], one('Master Trader', 100, 'Every merchant in the world gains 1000 gold for bartering.')),
    perk(6, 6.6, 1.4, [0], one('Bribery', 30, 'Can bribe guards to ignore crimes.')),
    perk(7, 7.6, 2.8, [6], one('Persuasion', 50, 'Persuasion attempts are 30% easier.')),
    perk(8, 7.2, 4.2, [7], one('Intimidation', 70, 'Intimidation is twice as successful.')),
  ],

  Alchemy: [
    perk(0, 5, 0, [], fifths('Alchemist', (percent) => `Potions and poisons you make are ${percent}% stronger.`)),
    perk(1, 5, 1.3, [0], one('Physician', 20, 'Potions you mix that restore Health, Magicka or Stamina are 25% more powerful.')),
    perk(2, 6.8, 2.3, [1], one('Benefactor', 30, 'Potions you mix with beneficial effects have an additional 25% greater magnitude.')),
    perk(3, 3.2, 2.3, [1], one('Poisoner', 30, 'Poisons you mix are 25% more effective.')),
    perk(4, 7.4, 3.7, [2], ranked('Experimenter', [50, 70, 90], (at) => `Eating an ingredient reveals ${['first two effects', 'first three effects', 'all its effects'][at]}.`)),
    perk(5, 3, 3.6, [3], one('Concentrated Poison', 60, 'Poisons applied to weapons last for twice as many hits.')),
    perk(6, 1.6, 4.6, [5], one('Green Thumb', 70, 'Two ingredients are gathered from plants.')),
    perk(7, 5, 4.6, [4, 5], one('Snakeblood', 80, '50% resistance to all poisons.')),
    perk(8, 5, 5.9, [7], one('Purity', 100, 'All negative effects are removed from created potions, and all positive effects are removed from created poisons.')),
  ],

  Illusion: [
    perk(0, 5, 0, [], half('Novice', 'Illusion')),
    perk(1, 2.4, 1.4, [0], one('Animage', 20, 'Illusion spells now work on higher level animals.')),
    perk(2, 1.4, 2.8, [1], one('Kindred Mage', 40, 'All Illusion spells work on higher level people.')),
    perk(3, 1.8, 4.2, [2], one('Quiet Casting', 50, 'All spells you cast from any school of magic are silent to others.')),
    perk(4, 4.2, 1.8, [0], one('Hypnotic Gaze', 30, 'Calm spells now work on higher level opponents. Cumulative with Kindred Mage and Animage.')),
    perk(5, 3.8, 3.1, [4], one('Aspect of Terror', 50, 'Fear spells work on higher level opponents. Cumulative with Kindred Mage and Animage.')),
    perk(6, 4, 4.4, [5], one('Rage', 70, 'Frenzy spells work on higher level opponents. Cumulative with Kindred Mage and Animage.')),
    perk(7, 3.4, 5.6, [3, 6], one('Master of the Mind', 90, 'Illusion spells work on undead, daedra and automatons.')),
    perk(8, 6, 1.8, [0], dual('Illusion')),
    perk(9, 8, 1.2, [0], half('Apprentice', 'Illusion')),
    perk(10, 8.8, 2.6, [9], half('Adept', 'Illusion')),
    perk(11, 8.4, 4, [10], half('Expert', 'Illusion')),
    perk(12, 7.2, 5.2, [11], half('Master', 'Illusion')),
  ],

  Conjuration: [
    perk(0, 5, 0, [], half('Novice', 'Conjuration')),
    perk(1, 1.6, 1.2, [0], one('Mystic Binding', 20, 'Bound weapons do more damage.')),
    perk(2, 0.8, 2.6, [1], one('Soul Stealer', 30, 'Bound weapons cast Soul Trap on targets.')),
    perk(3, 1.2, 4, [2], one('Oblivion Binding', 50, 'Bound weapons will banish summoned creatures and turn raised ones.')),
    perk(4, 3.2, 2, [0], one('Necromancy', 40, 'Greater duration for reanimated undead.')),
    perk(5, 3.4, 3.8, [4], one('Dark Souls', 70, 'Reanimated undead have 100 points more health.')),
    perk(6, 5, 1.8, [0], ranked('Summoner', [30, 70], (at) => `Can summon atronachs or raise undead ${['twice', 'three times'][at]} as far away.`)),
    perk(7, 5.2, 3.2, [6], one('Atromancy', 40, 'Double duration for conjured Atronachs.')),
    perk(8, 5.2, 4.5, [7], one('Elemental Potency', 80, 'Conjured Atronachs are 50% more powerful.')),
    perk(9, 4.2, 5.7, [5, 8], one('Twin Souls', 100, 'You can have two atronachs or reanimated zombies.')),
    perk(10, 6.6, 2, [0], one('Conjuration Dual Casting', 20, 'Dual casting a Conjuration spell overcharges the spell, allowing it to last longer.')),
    perk(11, 8.4, 1.4, [0], half('Apprentice', 'Conjuration')),
    perk(12, 9.2, 2.8, [11], half('Adept', 'Conjuration')),
    perk(13, 8.8, 4.2, [12], half('Expert', 'Conjuration')),
    perk(14, 7.6, 5.4, [13], half('Master', 'Conjuration')),
  ],

  Destruction: [
    perk(0, 5, 0, [], half('Novice', 'Destruction')),
    perk(1, 1.4, 1.6, [0], ranked('Augmented Flames', [30, 60], (at) => `Fire spells do ${[25, 50][at]}% more damage.`)),
    perk(2, 0.8, 3.2, [1], one('Intense Flames', 50, 'Fire damage causes targets to flee if their health is low.')),
    perk(3, 3.2, 2.2, [0], ranked('Augmented Frost', [30, 60], (at) => `Frost spells do ${[25, 50][at]}% more damage.`)),
    perk(4, 3, 4, [3], one('Deep Freeze', 60, 'Frost damage paralyzes targets if their health is low.')),
    perk(5, 5, 2.4, [0], ranked('Augmented Shock', [30, 60], (at) => `Shock spells do ${[25, 50][at]}% more damage.`)),
    perk(6, 5, 4.2, [5], one('Disintegrate', 70, 'Shock damage disintegrates targets if their health is low.')),
    perk(7, 6.8, 1.8, [0], dual('Destruction')),
    perk(8, 6.8, 3.4, [7], one('Impact', 40, 'Most destruction spells will stagger an opponent when dual cast.')),
    perk(9, 8.4, 1.2, [0], half('Apprentice', 'Destruction')),
    perk(10, 9.6, 2.2, [9], one('Rune Master', 40, 'Can place runes five times farther away.')),
    perk(11, 8.6, 2.8, [9], half('Adept', 'Destruction')),
    perk(12, 8.4, 4.2, [11], half('Expert', 'Destruction')),
    perk(13, 7.4, 5.5, [12], half('Master', 'Destruction')),
  ],

  Restoration: [
    perk(0, 5, 0, [], half('Novice', 'Restoration')),
    perk(1, 1.6, 1.6, [0], one('Regeneration', 20, 'Healing spells cure 50% more.')),
    perk(2, 1.2, 3.4, [1], one('Necromage', 70, 'All spells are more effective against undead.')),
    perk(3, 3.2, 2.4, [0], one('Respite', 40, 'Healing spells also restore Stamina.')),
    perk(4, 5, 2.2, [0], ranked('Recovery', [30, 60], (at) => `Magicka regenerates ${[25, 50][at]}% faster.`)),
    perk(5, 5, 4.2, [4], one('Avoid Death', 90, 'Once a day, heals 250 points automatically if you fall below 10% health.')),
    perk(6, 6.4, 3, [0], one('Ward Absorb', 60, 'Wards recharge your magicka when hit with spells.')),
    perk(7, 7, 1.6, [0], dual('Restoration')),
    perk(8, 8.6, 1, [0], half('Apprentice', 'Restoration')),
    perk(9, 9.2, 2.5, [8], half('Adept', 'Restoration')),
    perk(10, 8.6, 4, [9], half('Expert', 'Restoration')),
    perk(11, 7.4, 5.3, [10], half('Master', 'Restoration')),
  ],

  Alteration: [
    perk(0, 5, 0, [], half('Novice', 'Alteration')),
    perk(1, 3, 1.2, [0], dual('Alteration')),
    perk(2, 5, 1.5, [0], half('Apprentice', 'Alteration')),
    perk(3, 2.6, 2.8, [2], ranked('Mage Armor', [30, 50, 70], (at) => `Protection spells like Stoneflesh are ${['twice', '2.5 times', 'three times'][at]} as strong if not wearing armor.`)),
    perk(4, 7.4, 2.6, [2], ranked('Magic Resistance', [30, 50, 70], (at) => `Blocks ${10 * (at + 1)}% of a spell's effects.`)),
    perk(5, 5, 3, [2], half('Adept', 'Alteration')),
    perk(6, 3.4, 4.2, [5], one('Stability', 70, 'Alteration spells have greater duration.')),
    perk(7, 5.4, 4.4, [5], half('Expert', 'Alteration')),
    perk(8, 7, 5, [7], one('Atronach', 100, 'Absorb 30% of the magicka of any spells that hit you.')),
    perk(9, 4.8, 5.8, [7], half('Master', 'Alteration')),
  ],

  Enchanting: [
    perk(0, 5, 0, [], fifths('Enchanter', (percent) => `New enchantments are ${percent}% stronger.`)),
    perk(1, 2.6, 1.4, [0], one('Fire Enchanter', 30, 'Fire enchantments on weapons and armor are 25% stronger.')),
    perk(2, 1.6, 2.8, [1], one('Frost Enchanter', 40, 'Frost enchantments on weapons and armor are 25% stronger.')),
    perk(3, 2, 4.2, [2], one('Storm Enchanter', 50, 'Shock enchantments on weapons and armor are 25% stronger.')),
    perk(4, 5.4, 2, [0], one('Insightful Enchanter', 50, 'Skill enchantments on armor are 25% stronger.')),
    perk(5, 5.8, 3.8, [4], one('Corpus Enchanter', 70, 'Health, magicka, and stamina enchantments on armor are 25% stronger.')),
    perk(6, 4.4, 5.6, [3, 5], one('Extra Effect', 100, 'Can put two enchantments on the same item.')),
    perk(7, 7.6, 1.4, [0], one('Soul Squeezer', 20, 'Soul gems provide extra magicka for recharging.')),
    perk(8, 8.4, 3, [7], one('Soul Siphon', 40, "Death blows to creatures, but not people, trap 5% of the victim's soul, recharging the weapon.")),
  ],

  // Dawnguard's tree of the Vampire Lord: no skill level under it, so every rank needs 0.
  VampirePerks: [
    perk(0, 5, 0, [], one('Power of the Grave', 0, '50 point bonus to health, magicka and stamina as a Vampire Lord.')),
    perk(1, 2.6, 1.4, [0], one('Detect All Creatures', 0, 'Night Power: Detect all creatures, even dwarven automatons.')),
    perk(2, 1.6, 2.9, [1], one('Mist Form', 0, 'Night Power: Transform into an invulnerable cloud of mist, while your health, magicka and stamina regenerate.')),
    perk(3, 1.8, 4.4, [2], one('Supernatural Reflexes', 0, 'Night Power: Everything slows down while you move faster.')),
    perk(4, 5, 1.6, [0], one('Blood Healing', 0, 'Killing a person with a power attack bite restores all your health.')),
    perk(5, 5, 3, [4], one('Unearthly Will', 0, 'Night Powers and Blood Magic cost 33% less.')),
    perk(6, 5.4, 4.4, [5], one('Poison Talons', 0, 'Melee attacks do 20 points of poison damage.')),
    perk(7, 5, 5.8, [6], one('Night Cloak', 0, 'In combat, you are surrounded by a cloud of bats that feed on enemies within melee range.')),
    perk(8, 7.4, 1.4, [0], one('Vampiric Grip', 0, "Blood Magic: Can pull a creature to you from a distance, and do choking damage once it's close.")),
    perk(9, 8.4, 2.9, [8], one('Summon Gargoyle', 0, 'Conjuration Power: Conjure a Gargoyle to fight for you.')),
    perk(10, 8.2, 4.4, [9], one('Corpse Curse', 0, 'Blood Magic: Paralyze your foe.')),
  ],
};

// The 18 skills in the game's own order across the sky: the warrior's six, the thief's, the mage's. Each is
// its actor value's name, the name the game prints, its group and the game's line about it.
const vanilla = [
  ['Smithing', 'Smithing', 'combat', 'The art of creating weapons and armor from raw materials, or improving non-magical weapons and armor.'],
  ['HeavyArmor', 'Heavy Armor', 'combat', 'Those trained to use Heavy Armor make more effective use of Iron, Steel, Dwarven, Orcish, Ebony, and Daedric armors.'],
  ['Block', 'Block', 'combat', "The art of blocking an enemy's blows with a shield or weapon. Blocking reduces the damage and staggering from physical attacks."],
  ['TwoHanded', 'Two-Handed', 'combat', 'The art of combat using two-handed weapons, such as greatswords, battle axes, and warhammers. Those trained in this skill deliver deadlier blows.'],
  ['OneHanded', 'One-Handed', 'combat', 'The art of combat using one-handed weapons, such as daggers, swords, maces, and war axes. Those trained in this skill deliver deadlier blows.'],
  ['Marksman', 'Archery', 'combat', 'An archer is trained in the use of bows and arrows. The greater the skill, the more deadly the shot.'],
  ['LightArmor', 'Light Armor', 'stealth', 'Those trained to use Light Armor make more effective use of Hide, Leather, Elven, and Glass armors.'],
  ['Sneak', 'Sneak', 'stealth', 'Sneaking is the art of moving unseen and unheard. Highly skilled sneaks can often hide in plain sight.'],
  ['Lockpicking', 'Lockpicking', 'stealth', 'The art of Lockpicking is used to open locked doors and containers faster and with fewer broken lockpicks.'],
  ['Pickpocket', 'Pickpocket', 'stealth', "The stealthy art of picking an unsuspecting target's pockets. A skilled pickpocket is less likely to be caught and is more likely to loot valuables."],
  ['Speechcraft', 'Speech', 'stealth', 'The skill of persuasion can be used to haggle with shopkeepers and to convince others to do as you ask.'],
  ['Alchemy', 'Alchemy', 'stealth', 'An alchemist can create magical potions and deadly poisons.'],
  ['Illusion', 'Illusion', 'magic', 'The School of Illusion involves manipulating the mind of the enemy. This skill makes it easier to cast spells like Fear, Charm, and Invisibility.'],
  ['Conjuration', 'Conjuration', 'magic', 'The School of Conjuration governs raising the dead or summoning creations from Oblivion. This skill makes it easier to cast spells like Soul Trap, Reanimation, and Conjure Atronach.'],
  ['Destruction', 'Destruction', 'magic', 'The School of Destruction involves the harnessing the energies of fire, frost, and shock. This skill makes it easier to cast spells like Fireball, Ice Spike, and Lightning Bolt.'],
  ['Restoration', 'Restoration', 'magic', 'The School of Restoration involves control over life forces. This skill makes it easier to cast spells like Healing, Turn Undead, and magical Wards.'],
  ['Alteration', 'Alteration', 'magic', 'The School of Alteration involves the manipulation of the physical world and its natural properties. This skill makes it easier to cast spells like Waterbreathing, magical protection, and Paralysis.'],
  ['Enchanting', 'Enchanting', 'magic', 'The more powerful the enchanter, the stronger the magic he can bind to his weapons and armor.'],
];

// ---- A character ----

// A seeded generator (mulberry32): the same numbers every run.
function seeded(seed) {
  let a = seed;
  return () => {
    a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const round = (value) => Math.round(value * 100) / 100;

// A tree with what a character has of it: `taken` is perk name: how many of its ranks, or 'all'.
function grown(id, taken = {}) {
  const tree = trees[id];
  if (taken !== 'all') {
    for (const name of Object.keys(taken)) if (!tree.some((node) => node.ranks[0].name === name)) throw new Error(`${id} has no perk called ${name}`);
  }
  return tree.map((node) => ({ ...node, ranks: node.ranks.map((rank, at) => ({ ...rank, taken: taken === 'all' || at < (taken[rank.name] ?? 0) })) }));
}

// The 18 skills of a character. `has` says for each its level, what is taken of its tree and, where they
// matter, `mod`, `legendary` and `progress`; the progress it does not say comes from random (none at 100).
function sheet(has, seed) {
  const random = seeded(seed);
  return vanilla.map(([id, name, group, description]) => {
    const { level, taken, legendary = 0, ...own } = has[id];
    const rolled = round(random());
    return { id, name, group, level, ...('mod' in own ? { mod: own.mod } : {}), progress: own.progress ?? (level >= 100 ? 0 : rolled), legendary, description, tree: grown(id, taken) };
  });
}

// A believable mid-game character: a level 23 Nord in heavy armor with sword and shield, who makes her own.
// 20 perks taken and 2 to spend. With those 2: Savage Strike, Fists of Steel and Elven Smithing can be taken
// now; Tower of Strength, Arcane Blacksmith and the fourth Armsman need a higher skill; Advanced Armors and
// Apprentice Locks have the level but need a perk under them first.
const warrior = {
  Smithing: { level: 52, taken: { 'Steel Smithing': 1, 'Dwarven Smithing': 1, 'Orcish Smithing': 1 } },
  HeavyArmor: { level: 48, taken: { Juggernaut: 3, 'Well Fitted': 1 } },
  // A curse takes 5 from Block.
  Block: { level: 41, mod: -5, taken: { 'Shield Wall': 3, 'Power Bash': 1, 'Quick Reflexes': 1 } },
  TwoHanded: { level: 24 },
  OneHanded: { level: 54, mod: 0, progress: 0.4, taken: { Armsman: 3, 'Fighting Stance': 1, Bladesman: 1 } },
  Marksman: { level: 27 },
  LightArmor: { level: 19 },
  Sneak: { level: 22 },
  Lockpicking: { level: 25 },
  Pickpocket: { level: 15 },
  // An Amulet of Dibella adds 15 to Speech.
  Speechcraft: { level: 30, mod: 15 },
  Alchemy: { level: 21 },
  Illusion: { level: 15 },
  Conjuration: { level: 17 },
  Destruction: { level: 26, taken: { 'Novice Destruction': 1 } },
  Restoration: { level: 28, taken: { 'Novice Restoration': 1, Regeneration: 1 } },
  Alteration: { level: 18 },
  Enchanting: { level: 23 },
};
const brynja = { name: 'Brynja', race: 'Nord', level: 23, progress: 0.62, levelUp: false, pending: 0, perkPoints: 2, dragonSouls: 3, health: 240, magicka: 110, stamina: 170 };

// The start of the game: a Nord's skills as the race gives them, nothing learned.
const prisoner = Object.fromEntries(
  vanilla.map(([id]) => [id, { level: { TwoHanded: 25, Smithing: 20, Block: 20, OneHanded: 20, LightArmor: 20, Speechcraft: 20 }[id] ?? 15, progress: 0 }]),
);

// A level 13 Khajiit thief with a bow: 12 perks taken, none to spend, two levels waiting.
const thief = {
  Smithing: { level: 18 },
  HeavyArmor: { level: 15 },
  Block: { level: 17 },
  TwoHanded: { level: 15 },
  OneHanded: { level: 29 },
  Marksman: { level: 38, taken: { Overdraw: 2, 'Eagle Eye': 1 } },
  LightArmor: { level: 33, taken: { 'Agile Defender': 2, 'Custom Fit': 1 } },
  Sneak: { level: 42, taken: { Stealth: 2, Backstab: 1, 'Muffled Movement': 1 } },
  Lockpicking: { level: 30, taken: { 'Novice Locks': 1, 'Apprentice Locks': 1 } },
  Pickpocket: { level: 28 },
  Speechcraft: { level: 22 },
  Alchemy: { level: 24 },
  Illusion: { level: 16 },
  Conjuration: { level: 15 },
  Destruction: { level: 15 },
  Restoration: { level: 19 },
  Alteration: { level: 15 },
  Enchanting: { level: 17 },
};

// A level 81 character: six skills at 100, two of them with every perk; three made legendary once, twice
// and three times and not yet far back up. 76 perks taken, 4 to spend. Extra Effect is reached by Corpus
// Enchanter alone, the right-hand one of its two ways.
const champion = {
  Smithing: { level: 100, taken: 'all' },
  HeavyArmor: { level: 100, taken: { Juggernaut: 5, 'Well Fitted': 1, 'Tower of Strength': 1, 'Matching Set': 1, 'Reflect Blows': 1 } },
  Block: { level: 100, taken: { 'Shield Wall': 5, 'Power Bash': 1, 'Deadly Bash': 1, 'Disarming Bash': 1, 'Quick Reflexes': 1 } },
  TwoHanded: { level: 47 },
  OneHanded: { level: 100, taken: 'all' },
  Marksman: { level: 31, legendary: 1 },
  LightArmor: { level: 38 },
  Sneak: { level: 19, legendary: 2 },
  Lockpicking: { level: 71 },
  Pickpocket: { level: 33 },
  Speechcraft: { level: 64, taken: { Haggling: 2 } },
  Alchemy: { level: 15, legendary: 3, progress: 0 },
  Illusion: { level: 41 },
  Conjuration: { level: 55 },
  Destruction: {
    level: 100,
    taken: { 'Novice Destruction': 1, 'Apprentice Destruction': 1, 'Adept Destruction': 1, 'Expert Destruction': 1, 'Master Destruction': 1, 'Destruction Dual Casting': 1, Impact: 1, 'Augmented Flames': 2, 'Intense Flames': 1 },
  },
  Restoration: { level: 78, taken: { 'Novice Restoration': 1, 'Apprentice Restoration': 1, 'Adept Restoration': 1, 'Expert Restoration': 1, Regeneration: 1, Recovery: 1 } },
  Alteration: { level: 62 },
  Enchanting: { level: 100, taken: { Enchanter: 5, 'Insightful Enchanter': 1, 'Corpus Enchanter': 1, 'Extra Effect': 1, 'Soul Squeezer': 1 } },
};

// ---- The stress scenario: a heavily modded game ----

// Any tree with some of it taken, by chance and by no rule: a perk may be taken with nothing under it.
const scattered = (tree, random) =>
  tree.map((node) => {
    const count = random() < 0.4 ? 1 + Math.floor(random() * node.ranks.length) : 0;
    return { ...node, ranks: node.ranks.map((rank, at) => ({ ...rank, taken: at < count })) };
  });

const arts = ['Pyromancy', 'Cryomancy', 'Electromancy', 'Runecraft', 'Elemental Fury', 'Spellblade Mastery', 'Battlemage Training', 'Arcane Channelling'];
const deeds = ['Conflagration', 'Cataclysm', 'Maelstrom', 'Immolation', 'Permafrost', 'Thunderhead', 'Annihilation', 'Devastation', 'Scorched Earth', 'Absolute Zero', 'Chain Reaction', 'Overload'];
const ends = ['the Thousand Burning Suns', 'the Howling Northern Wastes', 'the Unbound Storm Atronach', 'the Seventeenth Disputation', 'the College of Winterhold', 'the Last Dragon Priest', 'the Red Mountain Awakened', 'the Endless Night'];
const packs = ['Ordinator - Perks of Skyrim', 'Vokrii - Minimalistic Perks of Skyrim', 'Adamant - A Perk Overhaul', 'Path of Sorcery - Magic Perk Overhaul', 'SPERG - Skyrim Perk Enhancements and Rebalanced Gameplay'];
const sayings = [
  'Destruction spells are stronger for a while after this one hits.',
  'Targets that are on fire, frozen or shocked take more of the same until it ends.',
  'Costs less to cast when no armor is worn.',
  'Has a chance to do something no one asked for.',
  'Works on dragons, but only on Sundas.',
];

// A description of exactly `length` characters.
const wordy = (length) => `${'Fire, frost and shock spells do more of what they do, and for longer, when the caster stands still. '.repeat(Math.ceil(length / 100)).slice(0, length - 1)}.`;

// A tree the size of a perk overhaul's: 64 perks in eight rows over the root, on a grid about 13 wide and
// 9 tall, with all that a careless page would trip on.
function overhauled(random) {
  const pick = (list) => list[Math.floor(random() * list.length)];
  const whole = (most) => Math.floor(random() * most);
  const tree = [];
  for (let at = 0; at < 64; at += 1) {
    const row = at ? 1 + Math.floor((at - 1) / 8) : 0;
    const slot = (at - 1) % 8;
    const under = (shift) => 1 + (row - 2) * 8 + Math.min(7, Math.max(0, slot + shift));
    const parents = row === 0 ? [] : row === 1 ? [0] : [under(whole(3) - 1)];
    if (row > 1 && random() < 0.3) parents.push(under(whole(5) - 2));
    if (row > 2 && random() < 0.12) parents.push(1 + (row - 3) * 8 + whole(8));
    const count = at === 7 ? 10 : at % 9 === 4 ? 2 + whole(9) : at % 4 === 0 ? 2 + whole(2) : 1;
    const name = at % 7 === 3 ? pick(deeds) : `${pick(arts)}: ${pick(deeds)} of ${pick(ends)} [${pick(packs)}]`;
    tree.push(perk(at, at ? round(slot * 1.7 + random() * 1.1) : 6.5, at ? round(row - 0.2 + random() * 0.8) : 0, [...new Set(parents)],
      ranked(name, Array.from({ length: count }, (unused, rank) => Math.min(300, (row - 1) * 12 + Math.round((rank * 100) / count))), (rank) => `${pick(sayings)} Rank ${rank + 1} of ${count}.`)));
  }

  // A few descriptions far too long, and one in the game's markup.
  for (const at of [11, 29, 47]) tree[at].ranks[0].description = wordy(1500);
  tree[13].ranks[0].description = "Fire spells do <font color='#6B8E23'>green</font> damage.<br>A second line &amp; more: <font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>25</font>% stronger.";
  // Three parents, and two; two perks in exactly one place; a parent that is not there; two perks each
  // the other's parent; a perk with no name; a perk with no ranks.
  tree[30].parents = [20, 21, 22];
  tree[52].parents = [41, 43, 44];
  tree[36].parents = [27, 28];
  tree[21].x = tree[20].x;
  tree[21].y = tree[20].y;
  tree[33].parents = [24, 999];
  tree[26].parents = [27];
  tree[27].parents = [19, 26];
  tree[45].ranks = tree[45].ranks.slice(0, 1).map((rank) => ({ ...rank, name: '' }));
  tree[50].ranks = [];

  const taken = scattered(tree, random);
  // A rank some other condition holds back: a quest, a race.
  taken[40].ranks[0] = { ...taken[40].ranks[0], taken: false, locked: true };
  return taken;
}

// A small tree for a mod's own skill: each perk over one of the three before it.
function sapling(count, random) {
  const pick = (list) => list[Math.floor(random() * list.length)];
  const tree = [];
  for (let at = 0; at < count; at += 1) {
    const under = at ? tree[Math.max(0, at - 1 - Math.floor(random() * 3))] : null;
    const ranks = 1 + (random() < 0.3 ? Math.floor(random() * 4) : 0);
    const name = random() < 0.3 ? `${pick(deeds)} of ${pick(ends)} [${pick(packs)}]` : pick(deeds);
    tree.push(perk(at, under ? round(Math.min(10, Math.max(0, under.x + random() * 6 - 3))) : 5, under ? round(under.y + 0.9 + random() * 0.6) : 0, under ? [under.id] : [],
      ranked(name, Array.from({ length: ranks }, (unused, rank) => at * 8 + rank * 15), (rank) => `${pick(sayings)}${ranks > 1 ? ` Rank ${rank + 1} of ${ranks}.` : ''}`)));
  }
  return scattered(tree, random);
}

// The skills mods add: the id, the name as the mod prints it, and its group (some no group the menu knows,
// some none at all).
const custom = [
  ['CSF_Unarmed', '[Custom Skills] Unarmed Combat & Hand to Hand (Reforged, Legendary Edition)', 'combat'],
  ['CSF_Athletics', 'Athletics', 'combat'],
  ['CSF_Acrobatics', 'Acrobatics & Climbing (requires Skyclimb, EVG Traversal and a great deal of patience)', 'stealth'],
  ['CSF_Mysticism', 'Mysticism - A Magic Overhaul: the School of Mysticism Restored', 'magic'],
  ['CSF_Thaumaturgy', 'Thaumaturgy', 'magic'],
  ['HandToHand', 'Hand to Hand', 'combat'],
  ['CSF_Fishing', 'Fishing', 'crafting'],
  ['CSF_Cooking', 'Cooking, Brewing & Fine Dining (Gourmet - A Cooking Overhaul)', 'crafting'],
  ['CSF_Hunting', 'Hunterborn: Hunting, Skinning, Harvesting and Foraging', 'Survival'],
  ['CSF_Camping', 'Campfire: Camping & Survivalism', 'Survival'],
  ['CSF_Riding', 'Horsemanship', ''],
  ['CSF_BloodKnight', 'Sacrosanct - Vampires of Skyrim: Blood Knight', ''],
  ['CSF_Lycanthropy', 'Growl - Werebeasts of Skyrim: Lycanthropy', ''],
  ['CSF_Thuum', "Thu'um — the Way of the Voice (Thunderchild)", 'magic'],
  ['CSF_Bard', 'Bardic Performance: Lute, Flute, Drum & Song 🎵', 'stealth'],
  ['CSF_Nameless', '', 'stealth'],
  ['CSF_Faith', 'Wintersun - Faiths of Skyrim: Devotion', 'faith'],
  ['CSF_Mining', 'Mining & Prospecting', 'crafting'],
  ['CSF_Jewelry', 'Jewelcrafting (Gemstones Reforged v4.2.1b HOTFIX)', 'crafting'],
  ['CSF_Polearms', 'Polearms: Spears, Halberds, Pikes and Quarterstaves (Animated Armoury DAR)', 'combat'],
  ['CSF_Throwing', 'Thrown Weapons', 'combat'],
  ['CSF_Tinkering', 'Dwemer Tinkering & Automaton Engineering', 'Crafting'],
  ['CSF_Necromancy', 'Корона некроманта: Некромантия', 'magic'],
  ['CSF_Ninjutsu', '忍術 (Ninjutsu) 影の道', 'stealth'],
  ['CSF_Markup', "<font color='#FF0000'>Red</font> Magic & <b>Blood</b> Sorcery", 'magic'],
  ['CSF_Endless', `${'A skill whose name is a whole sentence that will not end '.repeat(4)}until here`],
  ['CSF_Trade', 'Trade & Barter: Caravans, Investments and the East Empire Company', 'COMBAT'],
  ['CSF_Luck', 'Luck'],
];

function modded() {
  const random = seeded(2511);
  const whole = (most) => Math.floor(random() * most);

  const skills = vanilla.map(([id, name, group, description]) => ({
    id,
    name,
    group,
    level: whole(301),
    ...(random() < 0.3 ? { mod: whole(401) - 200 } : {}),
    progress: round(random()),
    legendary: random() < 0.5 ? whole(251) : 0,
    description,
    tree: id === 'Destruction' ? overhauled(random) : id === 'Smithing' ? scattered(trees.Smithing.slice(0, 1), random) : scattered(trees[id], random),
  }));
  custom.forEach(([id, name, group], at) => {
    skills.push({
      id,
      name,
      ...(group === undefined ? {} : { group }),
      level: whole(301),
      progress: round(random()),
      legendary: random() < 0.2 ? whole(251) : 0,
      description: at % 9 === 5 ? wordy(900) : `Added by a mod. ${sayings[at % sayings.length]}`,
      tree: sapling(3 + ((at * 7) % 10), random),
    });
  });

  // The ends of the numbers, and what a mod may leave out or get wrong.
  const skill = (id) => skills.find((one) => one.id === id);
  skill('Smithing').level = 300;
  skill('Enchanting').legendary = 250;
  skill('CSF_Luck').level = -5;
  delete skill('CSF_Fishing').progress;
  skill('CSF_Riding').progress = -3;
  skill('CSF_Thaumaturgy').tree = [];
  delete skill('CSF_Throwing').tree;

  return {
    player: {
      name: "Ðǫvahkíín «Ysmir» the Ünyielding — 龍の子 <b>Dragonborn</b> & Thane of the Nine Holds ᚦᚢᚱᛋᚨ 🐉",
      race: 'Dremora (Playable) [Custom Races]',
      level: 65535,
      progress: 1.7,
      levelUp: false,
      pending: 0,
      perkPoints: 255,
      dragonSouls: 2147483647,
      health: 2147483640,
      magicka: 2147483640,
      stamina: 2147483640,
    },
    at: 'NoSuchSkill',
    skills,
  };
}

// ---- The scenarios ----

const typical = { player: brynja, at: 'OneHanded', skills: sheet(warrior, 23) };

const scenarios = {
  typical: { label: 'A level 23 Nord warrior-smith, two perks to spend', data: typical },
  fresh: {
    label: 'Level 1 at the start of the game: nothing learned, nothing to spend',
    data: {
      player: { name: 'Prisoner', race: 'Nord', level: 1, progress: 0, levelUp: false, pending: 0, perkPoints: 0, dragonSouls: 0, health: 100, magicka: 100, stamina: 100 },
      skills: sheet(prisoner, 1),
    },
  },
  levelUp: {
    label: 'A level 13 Khajiit thief with two levels waiting: the game puts its level-up menu up at once',
    data: {
      player: { name: "Ra'virr", race: 'Khajiit', level: 13, progress: 1, levelUp: true, pending: 2, perkPoints: 0, dragonSouls: 1, health: 150, magicka: 110, stamina: 160 },
      at: 'Sneak',
      skills: sheet(thief, 13),
    },
  },
  points: {
    label: 'The level 23 warrior-smith with nine perks to spend, last on Destruction',
    data: { player: { ...brynja, perkPoints: 9 }, at: 'Destruction', skills: sheet(warrior, 23) },
  },
  legendary: {
    label: 'Level 81: six skills at 100, two trees full, three skills made legendary and low again',
    data: {
      player: { name: 'Hakon One-Eye', race: 'Nord', level: 81, progress: 0.18, levelUp: false, pending: 0, perkPoints: 4, dragonSouls: 21, health: 500, magicka: 250, stamina: 350 },
      at: 'Smithing',
      skills: sheet(champion, 81),
    },
  },
  beast: {
    label: 'A Vampire Lord: one tree with no skill under it, three of eleven perks, one to spend',
    data: {
      player: { name: 'Ilse', race: 'Vampire Lord', level: 34, progress: 0.31, levelUp: false, pending: 0, perkPoints: 1, dragonSouls: 6, health: 390, magicka: 260, stamina: 240 },
      skills: [
        {
          id: 'VampirePerks',
          name: 'Vampire Lord',
          group: '',
          progress: 0.4,
          legendary: 0,
          description: 'Kills from the Drain Life spell or a bite power attack advance you towards your next perk. Each new perk requires a few more feedings.',
          tree: grown('VampirePerks', { 'Power of the Grave': 1, 'Blood Healing': 1, 'Detect All Creatures': 1 }),
        },
      ],
    },
  },
  empty: { label: 'No player and no skills: the game has nothing to say', data: {} },
  stress: {
    label: '46 skills of a heavily modded game: numbers at their ends, long and odd names, a 64-perk tree with every fault',
    data: modded(),
  },
};

const fixture = {
  menu: 'skills',
  invented: true,
  note: 'Invented data, not captured from the game. Written by fixtures/build/skills.mjs: change that, not this. Replace with a capture in phase 2.',
  scenarios,
};

// ---- The check: every scenario but stress keeps the game's rules, and stress has what it is for ----

const perks = (data) => (data.skills ?? []).reduce((sum, skill) => sum + (skill.tree ?? []).length, 0);

for (const [id, { data }] of Object.entries(scenarios)) {
  if (id === 'stress') continue;
  for (const skill of data.skills ?? []) {
    const broken = (why) => {
      throw new Error(`${id}, ${skill.id}: ${why}`);
    };
    const byId = new Map(skill.tree.map((node) => [node.id, node]));
    if (byId.size !== skill.tree.length) broken('two perks have one id');
    for (const node of skill.tree) {
      const [first] = node.ranks;
      if (!Number.isInteger(node.id)) broken(`the id ${node.id} is not a whole number`);
      for (const parent of node.parents) if (!byId.has(parent)) broken(`${first.name} names a parent, ${parent}, that is not there`);
      node.ranks.forEach((rank, at) => {
        if (!rank.taken) return;
        if (at && !node.ranks[at - 1].taken) broken(`rank ${at + 1} of ${rank.name} is taken without the one before it`);
        if (rank.level > (skill.level ?? Infinity)) broken(`rank ${at + 1} of ${rank.name} needs ${rank.level} and the skill is ${skill.level}`);
      });
      if (first.taken && node.parents.length && !node.parents.some((parent) => byId.get(parent).ranks[0].taken)) broken(`${first.name} is taken with no perk under it`);
    }
  }
}

const stress = scenarios.stress.data;
const big = stress.skills.find((skill) => skill.id === 'Destruction').tree;
if (Object.keys(scenarios).join() !== 'typical,fresh,levelUp,points,legendary,beast,empty,stress') throw new Error('the scenarios are not the eight the menu is tested with');
if ([...stress.player.name].length !== 90) throw new Error(`the stress name is ${[...stress.player.name].length} characters, not 90`);
if (stress.skills.length !== 46 || big.length !== 64) throw new Error(`stress has ${stress.skills.length} skills and ${big.length} perks of Destruction, not 46 and 64`);

// ---- The file ----

// The fixture as text: laid out by hand's rules, but a skill's own values on one line, and each perk of its
// tree on a line under it.
function text() {
  const lists = [];
  const laidOut = JSON.stringify(
    fixture,
    (name, value) => {
      if (name !== 'skills' || !Array.isArray(value)) return value;
      lists.push(value);
      return `@list${lists.length - 1}@`;
    },
    2,
  );
  const line = (skill, indent) => {
    let tree;
    const flat = JSON.stringify(skill, (name, value) => {
      if (name !== 'tree' || !Array.isArray(value) || !value.length) return value;
      tree = value;
      return '@tree@';
    });
    return tree ? flat.replace('"@tree@"', () => `[\n${tree.map((node) => `${indent}  ${JSON.stringify(node)}`).join(',\n')}\n${indent}]`) : flat;
  };
  return `${laidOut.replace(/^( *)(.*)"@list(\d+)@"/gm, (all, indent, before, at) => {
    const rows = lists[at].map((skill) => `${indent}  ${line(skill, `${indent}  `)}`);
    return `${indent}${before}[${rows.length ? `\n${rows.join(',\n')}\n${indent}` : ''}]`;
  })}\n`;
}

const written = text();
if (JSON.stringify(JSON.parse(written)) !== JSON.stringify(fixture)) throw new Error('the file as laid out does not read back as the fixture');
writeFileSync(fileURLToPath(new URL('../skills.json', import.meta.url)), written);
const counts = Object.entries(scenarios).map(([id, { data }]) => `${id} ${(data.skills ?? []).length}/${perks(data)}`);
console.log(`skills.json  ${(written.length / 1024).toFixed(0)} KB  skills/perks: ${counts.join(', ')}`);
