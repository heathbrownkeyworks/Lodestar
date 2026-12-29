// Which painted icon an active effect is drawn with. The plugin sends what the game holds about the effect
// that does not depend on its language, each as the game's own number:
//   from     what cast it: the spell type of its spell, potion or poison (MagicSystem::SpellType), -1 unknown
//   arch     the effect's archetype (EffectArchetypes::ArchetypeID), -1 none
//   resist   the actor value that resists it (ActorValue), -1 none
//   av       the actor value it works on (ActorValue), -1 none
//   school   the skill it belongs to, a school of magic for a spell (ActorValue), -1 none
//   harm     it works against the player
// The first of these that names an icon decides. An effect none of them places is drawn as a buff or a debuff.

// MagicSystem::SpellType
const kDisease = 1;
const kPoison = 5;

// EffectArchetypes::ArchetypeID
const byArchetype = {
  10: 'summon', // CommandSummoned
  11: 'eye', // Invisibility
  12: 'torch', // Light
  14: 'eye', // NightEye
  17: 'summon', // BoundWeapon
  18: 'summon', // SummonCreature
  19: 'eye', // DetectLife
  22: 'summon', // Reanimate
  26: 'werewolf', // WerewolfFeed
  36: 'werewolf', // Werewolf
  37: 'wait', // SlowTime
  46: 'vampire', // VampireLord
};

// The eighteen skills, in the order of their actor values (6 to 23), which is also the order of each skill's
// modifier (96 to 113), rate of advance (114 to 131) and power modifier (135 to 152).
const skills = [
  'skill-one-handed', 'skill-two-handed', 'skill-archery', 'skill-block', 'skill-smithing', 'skill-heavy-armor',
  'skill-light-armor', 'skill-pickpocket', 'skill-lockpicking', 'skill-sneak', 'skill-alchemy', 'skill-speech',
  'skill-alteration', 'skill-conjuration', 'skill-destruction', 'skill-illusion', 'skill-restoration', 'skill-enchanting',
];

// ActorValue: what resists an effect, or what it works on.
const byValue = {
  24: 'health', // Health
  25: 'magicka', // Magicka
  26: 'stamina', // Stamina
  27: 'health', // HealRate
  28: 'magicka', // MagickaRate
  29: 'stamina', // StaminaRate
  32: 'carry', // CarryWeight
  33: 'damage', // CriticalChance
  34: 'damage', // MeleeDamage
  35: 'damage', // UnarmedDamage
  39: 'ward', // DamageResist: armour
  40: 'poison', // PoisonResist
  41: 'fire', // ResistFire
  42: 'shock', // ResistShock
  43: 'frost', // ResistFrost
  44: 'ward', // ResistMagic
  45: 'disease', // ResistDisease
  54: 'eye', // Invisibility
  55: 'eye', // NightEye
  56: 'eye', // DetectLifeRange
  63: 'ward', // WardPower
  67: 'ward', // WardDeflection
  92: 'skill-sneak', // MovementNoiseMult
  134: 'health', // CombatHealthRegenMultiply
  154: 'damage', // AttackDamageMult
  155: 'health', // HealRateMult
  156: 'magicka', // MagickaRateMult
  157: 'stamina', // StaminaRateMult
};

function ofValue(value) {
  if (byValue[value]) return byValue[value];
  for (const first of [6, 96, 114, 135]) {
    if (value >= first && value < first + skills.length) return skills[value - first];
  }
  return '';
}

// row: one row of what the plugin sends on 'effects'.
export function artOf(row) {
  const number = (value) => (typeof value === 'number' ? value : -1);
  const from = number(row?.from);
  if (from === kDisease) return 'disease';
  if (from === kPoison) return 'poison';
  return (
    byArchetype[number(row?.arch)] ||
    ofValue(number(row?.resist)) ||
    ofValue(number(row?.av)) ||
    ofValue(number(row?.school)) ||
    (row?.harm ? 'debuff' : 'buff')
  );
}

// Every icon artOf can answer with, for the test that each is one there is a file for.
export const used = ['disease', 'poison', 'buff', 'debuff', ...Object.values(byArchetype), ...Object.values(byValue), ...skills];
