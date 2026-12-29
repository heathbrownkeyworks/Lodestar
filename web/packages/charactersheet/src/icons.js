// The mod's icon keys (iconKey of each row, from _Player.json's icon_string) name pictures in a Flash icon set that
// a page cannot draw (docs/design/12-character-sheet.md). Each is paired here with one of Lodestar's painted icons
// (ui/src/art.js). A key with no pair, and default_misc, are drawn as the line icon of a diamond.
import { art } from '@lodestar/ui/art';

const painted = new Set(Object.values(art).flat());

const pairs = {
  av_health: 'health',
  av_health_regen: 'health',
  av_combat_health_regen_mult: 'heal',
  av_magicka: 'magicka',
  av_magicka_regen: 'magicka',
  av_stamina: 'stamina',
  av_stamina_regen: 'stamina',
  av_armor: 'armor-rating',
  av_resist_damage: 'armor-rating',
  av_resist_fire: 'fire',
  av_resist_frost: 'frost',
  av_resist_shock: 'shock',
  av_resist_poison: 'poison',
  av_resist_magic: 'ward',
  av_absorb_chance: 'ward',
  av_damage: 'damage',
  av_damage_left: 'damage',
  av_melee_damage: 'damage',
  av_unarmed: 'damage',
  av_attack_damage_mult: 'damage',
  av_critical_chance: 'best',
  av_damage_arrow: 'arrow',
  av_bow_stagger: 'bow',
  av_bow_speed_bonus: 'bow',
  av_weapon_speed_mult: 'sword',
  av_carry_weight: 'carry',
  av_inventory_weight: 'weight',
  av_dragon_souls: 'dragon-soul',
  av_shout_recovery_mult: 'word-of-power',
  av_training: 'skill-up',
  av_speedmult: 'follow',
  av_movement_noise_mult: 'skill-sneak',
  av_onehanded: 'skill-one-handed',
  av_twohanded: 'skill-two-handed',
  av_archery: 'skill-archery',
  av_block: 'skill-block',
  av_smithing: 'skill-smithing',
  av_heavy_armor: 'skill-heavy-armor',
  av_light_armor: 'skill-light-armor',
  av_sneak: 'skill-sneak',
  av_lockpicking: 'skill-lockpicking',
  av_pickpocket: 'skill-pickpocket',
  av_alchemy: 'skill-alchemy',
  av_enchanting: 'skill-enchanting',
  av_alteration: 'skill-alteration',
  av_conjuration: 'skill-conjuration',
  av_destruction: 'skill-destruction',
  av_illusion: 'skill-illusion',
  av_restoration: 'skill-restoration',
};

// The painted icon for a row's icon key, or '' for none.
export function artOf(key) {
  const name = pairs[String(key ?? '').toLowerCase()];
  return name && painted.has(name) ? name : '';
}
