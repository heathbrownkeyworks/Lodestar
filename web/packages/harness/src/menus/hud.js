// The plugin's side of the HUD in play (src/surfaces/hud), for the harness: the player's bars, the crosshair,
// the activation prompt, the target's bar and the followers' frame. Five surfaces share the one view "hud",
// each with a channel of its own ('vitals', 'crosshair', 'rollover', 'target', 'party': the prompt's is not
// 'prompt', which Magelight would hand to the browser's own window.prompt). Once a frame each reads the game
// and sends its whole state as JSON when that has changed, and an empty text when it has nothing to draw or is
// switched off. The view is shown while any channel has something. The page sends nothing.
// The scenario's data:
//   settings   which parts are on: { vitals, crosshair, prompt, target, followers }, each { enabled } (default on)
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   paused     true starts with the game paused
//   player     { health, magicka, stamina: { value, max } as the game holds them; raceId (the race's editor
//              ID), level; name and file (their portrait, under Data\Magelight; '' for none yet), by default
//              Vulkus and his Phase 1 picture; combat, sneaking, drawn (a weapon is out), pad (a pad is in
//              use); left, right:
//              { value, max, art } the charge of the weapon in that hand and its kind's icon; ammo: { name,
//              count } with a bow or crossbow out }
//   eye        the game's own stealth meter: { frame, frames, word }, and steps: [{ frame, word }] the
//              'noticed' event goes through
//   things     what the crosshair can be on, each as the game tells its movie and holds it:
//              { text, nameOnly, button, activate, weight, cost, field: { label, value }, kind ('weapon',
//              'ammo', 'armor': what the field's icon goes by), art (the icon of its kind), crime,
//              name (its own name, or a load door's destination: what the window is headed with from afar),
//              count (a pile's), distance (from the player; within the game's reach when left out),
//              actor (the index in actors of who it is), facts (what the plugin reads of it, as
//              HudFacts::Seen: { kind, level, race, role, hostile, follower, spouse, essential, protect,
//              standing, services, trains, trainsTo, lock, haveKey, crime, owner, enchanted, read, skill,
//              spell, known, yields, harvested, bench }) }
//   look       the index in things of what the crosshair is on (none when left out)
//   pickLength the game's activation reach (fActivatePickLength, default 180): the window reaches twice it
//   actors     who is about: { name, hostile, teammate, level, health, max, art, dead }
//   aimed      { actor, named }: the actor the crosshair is on, and whether they are also what it would
//              activate (the prompt names them)
//   struck     the index in actors of the foe the player struck last, a moment ago
//   party      who is in the party, the player first (form 20): { form, name, file (their portrait, as the
//              plugin gives it: Lodestar/portraits/<name>.png, empty before the first picture), nearby (loaded),
//              raceId (the race's editor ID), beast (a race without ActorTypeNPC), health, magicka:
//              { value, max } }. The first four after the
//              player are drawn (FollowerRules::Message); health and magicka are sent only while nearby
//   shout      { left, total }: the player's voice is coming back, left seconds of total to go (the game's
//              voiceRecoveryTime, and what it was when the player last shouted); none when it is back
//   still      true starts with the player standing still (core/Stillness.h): the crosshair's message says
//              still. In combat, sneaking or with a weapon out the player is never still
import { layoutHeard } from './shared/layout.js';

// The parts, as the settings and the switches name them, and the channel each is sent on (Stage.cpp).
const kParts = ['vitals', 'crosshair', 'targetlock', 'prompt', 'target', 'followers', 'shout', 'oxygen', 'casting'];
const kChannelOf = { vitals: 'vitals', crosshair: 'crosshair', targetlock: 'targetlock', prompt: 'rollover', target: 'target', followers: 'party', shout: 'shout', oxygen: 'oxygen', casting: 'casting' };
const kPlayer = 20; // the player's form ID, 0x14 (FollowerRules::kPlayer)
const kFrostMost = 6; // Frost Aperture shows up to 6 portraits; above that auto-switches to Chalkline
const kMost = 20; // followers drawn at most (FollowerRules::kMost: 2 columns of 10 in Chalkline)
const kFrame = 50; // ms between reads: the plugin reads every frame
const kFought = 5; // seconds the foe struck last keeps the bar (Target.cpp)
const kReadyFor = 2; // seconds the shout's gauge is told the voice is back before it is sent nothing

// The HUD modes in which the game shows each of its own pieces (HudRules::Shows). No mode known counts as "All".
const kModes = {
  health: ['StealthMode', 'Swimming', 'HorseMode', 'WarHorseMode'],
  magicka: ['StealthMode', 'Swimming', 'HorseMode', 'WarHorseMode'],
  stamina: ['StealthMode', 'Swimming', 'WarHorseMode'],
  left: ['StealthMode', 'Swimming'],
  right: ['StealthMode', 'Swimming', 'WarHorseMode'],
  ammo: ['StealthMode', 'Swimming', 'WarHorseMode'],
  crosshair: ['Favor', 'Swimming', 'WarHorseMode'],
  stealth: ['Favor', 'StealthMode'],
  rollover: ['Favor', 'Swimming', 'StealthMode'],
  enemy: ['Favor', 'StealthMode', 'Swimming', 'HorseMode', 'WarHorseMode'],
};
const shows = (piece, mode) => !mode || mode === 'All' || kModes[piece].includes(mode);

// HudRules::Rounded: whole numbers, the value within the maximum, a sliver never rounded down to nothing.
function rounded(value, max) {
  if (!isFinite(value) || !isFinite(max) || max < 0.5) return { value: 0, max: 0 };
  const top = Math.round(Math.min(max, 1e9));
  return { value: Math.min(Math.ceil(Math.min(Math.max(value, 0), top)), top), max: top };
}

// HudRules::XpPercent: 0..100 whole percent, hitting 100 only at/above threshold.
function xpPercent(xp) {
  if (typeof xp === 'number') return isFinite(xp) ? Math.min(100, Math.max(0, Math.round(xp))) : 0;
  if (!xp || !isFinite(xp.value) || !isFinite(xp.max) || xp.max <= 0 || xp.value <= 0) return 0;
  if (xp.value >= xp.max) return 100;
  return Math.min(99, Math.max(0, Math.floor((xp.value / xp.max) * 100 + 0.5)));
}

// FollowerRules::Share: the part of the most that is left, to two places, a sliver never rounded down to nothing.
function share(value, max) {
  if (!isFinite(value) || !isFinite(max) || max <= 0) return 0;
  const fraction = Math.min(Math.max(value / max, 0), 1);
  const near = Math.round(fraction * 100) / 100;
  return fraction > 0 && near === 0 ? 0.01 : near;
}

// HudRules::Figure: to so many places at most, with no zeros trailing.
function figure(value, places) {
  if (typeof value !== 'number' || !isFinite(value)) return '';
  const text = value.toFixed(places).replace(/(\.\d*?)0+$/, '$1').replace(/\.$/, '');
  return text === '-0' ? '0' : text;
}

// HudRules::Seen: how far open the eye is, from the frame the game's own stands on.
function seen(frame, frames) {
  if (!isFinite(frame) || !isFinite(frames) || frames < 2) return 0;
  return Math.round(Math.min(Math.max((frame - 1) / (frames - 1), 0), 1) * 100) / 100;
}

// HudRules::CrimeRed: a font tag's colour is a crime's when its red is well above its green and blue.
function crimeRed(attributes) {
  const hex = /#([0-9a-fA-F]{6})/.exec(attributes);
  if (!hex) return false;
  const [red, green, blue] = [0, 2, 4].map((at) => parseInt(hex[1].slice(at, at + 2), 16));
  return red >= 0x99 && red >= 2 * green && red >= 2 * blue;
}

// HudRules::SplitPrompt: the game's text for what the crosshair is on, taken apart. Markup is dropped and its
// text kept; what cannot be read as markup stays as written.
function splitPrompt(text, nameOnly) {
  const named = { '&lt;': '<', '&gt;': '>', '&amp;': '&', '&quot;': '"', '&apos;': "'", '&nbsp;': ' ' };
  let tinted = false;
  let lines = [''];
  for (let at = 0; at < text.length; ) {
    const letter = text[at];
    if (letter === '<') {
      const end = text.indexOf('>', at);
      const word = /^\/?([A-Za-z]+)/.exec(text.slice(at + 1));
      if (end >= 0 && word) {
        const name = word[1].toLowerCase();
        if (name === 'br') lines.push('');
        else if (name === 'font') {
          const attributes = text.slice(at + 1 + word[0].length, end);
          if (attributes.toLowerCase().includes('color') && crimeRed(attributes)) tinted = true;
        }
        at = end + 1;
        continue;
      }
    } else if (letter === '&') {
      const entity = Object.keys(named).find((one) => text.startsWith(one, at));
      if (entity) {
        lines[lines.length - 1] += named[entity];
        at += entity.length;
        continue;
      }
    } else if (letter === '\n') {
      lines.push('');
      at++;
      continue;
    } else if (letter === '\r') {
      at++;
      continue;
    }
    lines[lines.length - 1] += letter;
    at++;
  }
  const trim = (line) => line.replace(/^[ \t]+|[ \t]+$/g, '');
  lines = lines.map(trim).filter(Boolean);
  const prompt = { verb: '', name: '', note: '', tinted };
  if (!lines.length) return prompt;
  if (!nameOnly && lines.length > 1) prompt.verb = lines.shift();
  prompt.name = lines.join(' ');
  if (prompt.name.length > 3 && prompt.name.endsWith(')')) {
    const open = prompt.name.lastIndexOf(' (');
    if (open > 0 && open + 3 < prompt.name.length) {
      prompt.note = prompt.name.slice(open + 2, -1);
      prompt.name = trim(prompt.name.slice(0, open));
    }
  }
  return prompt;
}

// HudFacts: the lines of the prompt's window for what the plugin read of a thing, four at most.
const kLocks = ['Novice', 'Apprentice', 'Adept', 'Expert', 'Master', 'Requires a key'];
const kBenches = {
  forge: ['forge', 'Make weapons and armor'],
  smelter: ['smelter', 'Smelt ore into ingots'],
  tanningRack: ['tanning-rack', 'Make leather and strips'],
  cookingPot: ['cooking-pot', 'Cook food'],
  grindstone: ['grindstone', 'Improve weapons'],
  workbench: ['workbench', 'Improve armor'],
  enchanter: ['enchanter', 'Enchant items, learn enchantments'],
  alchemyLab: ['alchemy-lab', 'Mix potions and poisons'],
  other: ['forge', 'Craft here'],
};
const kStandings = {
  lover: ['Lover', 'friend'],
  ally: ['Ally', 'friend'],
  confidant: ['Confidant', 'friend'],
  friend: ['Friend', 'friend'],
  rival: ['Rival', 'warn'],
  foe: ['Enemy', 'warn'],
  enemy: ['Enemy', 'warn'],
  archnemesis: ['Enemy', 'warn'],
};
function factLines(seen, name) {
  const lines = [];
  const add = (art, text, tone = '') => text && lines.push({ art, text, tone });
  const lock = () => {
    const word = kLocks[seen.lock];
    if (typeof seen.lock !== 'number' || !word) return;
    add('locked', `Locked · ${word}`, 'warn');
    if (seen.haveKey) add('cat-keys', 'You have the key', 'good');
  };
  const owner = (deed) => seen.crime && add('stolen', seen.owner ? `Owned by ${seen.owner}` : deed, 'crime');
  switch (seen.kind) {
    case 'person':
    case 'creature': {
      let who = `Level ${seen.level > 0 ? seen.level : 1}`;
      if (seen.race && seen.race !== name) who += ` · ${seen.race}`;
      if (seen.follower && seen.role && seen.role !== seen.race) who += ` · ${seen.role}`;
      add('level', who);
      if (seen.hostile) add('', 'Hostile', 'foe');
      else if (seen.spouse) add('follower', 'Spouse', 'friend');
      else if (seen.follower) add('follower', 'Follower', 'friend');
      else if (kStandings[seen.standing]) add('', ...kStandings[seen.standing]);
      add('merchant', (seen.services ?? []).slice(0, 2).join(' · '));
      if (seen.trains && seen.trainsTo > 0) add('trainer', `Trains ${seen.trains} up to ${seen.trainsTo}`);
      if (seen.follower && (seen.essential || seen.protect)) add('', seen.essential ? 'Essential' : 'Protected', 'mute');
      break;
    }
    case 'corpse':
      add('', 'Dead', 'mute');
      break;
    case 'door':
      lock();
      owner('Private');
      break;
    case 'container':
      lock();
      owner('Owned: taking is stealing');
      break;
    case 'item':
      if (seen.enchanted) add('enchanted', 'Enchanted');
      owner('Owned: taking is stealing');
      break;
    case 'book':
      if (seen.spell) {
        add('spell-tome', `Teaches ${seen.spell}`);
        if (seen.known) add('', 'Already known', 'mute');
      } else if (seen.skill && !seen.read) add('skill-up', `Skill book · ${seen.skill}`, 'good');
      if (seen.read) add('read', 'Read', 'mute');
      else add('new', 'Unread', 'good');
      owner('Owned: taking is stealing');
      break;
    case 'plant':
      if (seen.yields) add('cat-ingredients', `Yields ${seen.yields}`);
      if (seen.harvested) add('', 'Harvested', 'mute');
      owner('Owned: picking is stealing');
      break;
    case 'station':
      if (kBenches[seen.bench]) add(...kBenches[seen.bench]);
      owner('Owned: using it is a crime');
      break;
    case 'bed':
      add('sleep', 'Sleep or wait');
      owner('Owned: sleeping is a crime');
      break;
    case 'activator':
      owner('Owned: using it is a crime');
      break;
  }
  return lines.slice(0, 4);
}

// HudRules::Choose: a foe under the crosshair, then the foe struck last, then anyone else aimed at whom the
// prompt does not name already.
function choose(aimed, aimedIsFoe, aimedIsNamed, fought) {
  if (aimed && aimedIsFoe) return 'aimed';
  if (fought) return 'fought';
  return aimed && !aimedIsNamed ? 'aimed' : 'nobody';
}

export default {
  title: 'HUD in play',
  page: 'hud',
  kind: 'hud',

  start(data, game) {
    const player = { combat: false, sneaking: false, drawn: false, pad: false, ...data.player };
    const eye = { frame: 1, frames: 100, word: '', steps: [], ...data.eye };
    const things = data.things ?? [];
    const actors = data.actors ?? [];
    const entered = ['All']; // the HUD modes entered and not left: the last is in force
    if (data.hud?.mode && data.hud.mode !== 'All') entered.push(data.hud.mode);
    let visible = data.hud?.visible !== false;
    let paused = data.paused === true;
    let look = typeof data.look === 'number' ? data.look : -1;
    // HudFacts::Reach: the game's activation reach, and the window's, twice it.
    const pickLength = data.pickLength > 0 ? data.pickLength : 180;
    const near = (thing) => !!thing && (typeof thing.distance !== 'number' || thing.distance <= pickLength);
    const sighted = (thing) => !!thing && typeof thing.distance === 'number' && thing.distance >= 0 && thing.distance <= 2 * pickLength;
    let described = -1; // the index in actors of whoever the prompt's window describes (HudLook::Described)
    let aimed = data.aimed ? { named: false, ...data.aimed } : null;
    let struck = typeof data.struck === 'number' ? data.struck : -1;
    let crosshairEnabled = true; // the game's SetCrosshairEnabled
    let crosshairOpacity = null; // null = default 70% (omitted in message unless set by setting/event)
    let targetLockSetting = data.settings?.crosshair?.targetLock !== false;
    let targetLockState = data.targetLock ?? null; // { id, x, y, s, t } when TDM target lock is active
    let promptOpacity = typeof data.settings?.prompt?.opacity === 'number' ? data.settings.prompt.opacity : null; // null = default 30% (omitted in message unless set by setting/event)
    let vitalsStyle = data.settings?.vitals?.style === 'chalkline' ? 'chalkline' : 'frost';
    let followerStyle = data.settings?.followers?.style === 'chalkline' ? 'chalkline' : 'frost';
    let heard = true; // the game has told its movie of the crosshair's target since the tap went in
    let step = 0;
    let skipped = 0; // seconds the 'later' event has passed
    const clock = () => performance.now() / 1000 + skipped;
    let struckAt = clock();
    // Stillness::Watch, as the harness has it: the 'still' event stands for the hold of quiet seconds. Being
    // ready for a fight (combat, sneaking, a weapon out) ends it, and the hold starts over after.
    let quiet = data.still === true;

    // The stage the four share (Stage.cpp): what each draws now, what the page has, and the view.
    const on = Object.fromEntries(kParts.map((part) => [part, data.settings?.[part]?.enabled !== false]));
    const wanted = Object.fromEntries(kParts.map((part) => [part, '']));
    const page = { ...wanted };
    let shown = false;
    let ready = false;

    function sync() {
      if (!ready) return;
      let any = false;
      for (const part of kParts) any = any || !!wanted[part];
      for (const part of kParts) {
        if (wanted[part] === page[part]) continue;
        page[part] = wanted[part];
        // The harness shows a view with a message: the first to say anything brings it up.
        if (any && !shown && page[part]) {
          game.show(kChannelOf[part], page[part]);
          shown = true;
        } else game.send(kChannelOf[part], page[part]);
      }
      if (!any && shown) {
        game.hide();
        shown = false;
      }
    }

    function set(part, message) {
      if (!on[part] || wanted[part] === message) return;
      wanted[part] = message;
      sync();
    }

    const mode = () => entered.at(-1) ?? '';
    const inPlay = () => !paused && visible; // HudStage::InPlay

    // Vitals.cpp. The three bars are always drawn while the game would show them, with the player's race and
    // level for the seal beside them; the weapons' charges and the arrows while a weapon is out.
    function vitals() {
      if (!inPlay()) return set('vitals', '');
      const message = {};
      for (const name of ['health', 'magicka', 'stamina']) {
        const bar = rounded(player[name]?.value ?? NaN, player[name]?.max ?? NaN);
        if (bar.max > 0 && shows(name, mode())) message[name] = bar;
      }
      if (player.drawn) {
        for (const hand of ['left', 'right']) {
          const bar = player[hand] ? rounded(player[hand].value, player[hand].max) : { max: 0 };
          if (bar.max > 0 && shows(hand, mode())) message[hand] = { ...bar, art: player[hand].art ?? '' };
        }
        if (player.ammo && shows('ammo', mode())) message.ammo = { name: player.ammo.name ?? '', count: Math.max(player.ammo.count ?? 0, 0) };
      }
      if (!Object.keys(message).length) return set('vitals', '');
      message.raceId = player.raceId ?? '';
      message.level = player.level ?? 0;
      message.xp = xpPercent(player.xp);
      message.style = vitalsStyle;
      message.name = player.name ?? 'Vulkus';
      message.file = player.file ?? 'Lodestar/portraits/vulkus-ee94684da3be4918.png';
      if (player.combat || player.sneaking || player.drawn) quiet = false;
      if (quiet) message.still = true; // sent only while it holds, as the crosshair's
      if (specialState?.player) message.special = specialState.player;
      set('vitals', JSON.stringify(message));
    }

    // Followers.cpp. The party from the player's list, the player left out and the first four kept; the bars
    // only for those who are loaded, and talking on the one the player is in conversation with and on any who
    // is speaking a line (an idle, a comment). Nothing while the game does not show its health, but in a
    // conversation (FollowerRules::Shown).
    let talkingWith = '';
    const speaking = new Set();
    const party = (data.party ?? []).map((one) => ({ ...one, health: { ...one.health }, magicka: { ...one.magicka } }));
    const follower = (name) => party.find((one) => one.name === name);
    const spend = (one, name, by) => one && (one[name].value = Math.max(one[name].value - by, 0));
    const setNear = (name, nearby) => follower(name) && (follower(name).nearby = nearby);
    function followers() {
      if (!inPlay() || !(shows('health', mode()) || mode() === 'DialogueMode')) return set('followers', '');
      const members = party
        .filter((one) => one.form !== kPlayer)
        .slice(0, kMost)
        .map((one) => {
          const entry = { id: one.form, name: one.name ?? '', file: one.file ?? '', near: !!one.nearby, beast: !!one.beast, raceId: one.raceId ?? '' };
          if ((talkingWith && one.name === talkingWith) || speaking.has(one.name)) entry.talking = true;
          if (entry.near) {
            entry.hp = share(one.health?.value, one.health?.max);
            entry.mp = share(one.magicka?.value, one.magicka?.max);
          }
          return entry;
        });
      if (!members.length) return set('followers', '');
      const effectiveStyle = followerStyle === 'chalkline' || members.length > kFrostMost ? 'chalkline' : 'frost';
      const message = { members, style: effectiveStyle };
      if (quiet) message.still = true; // sent only while it holds, as the vitals'
      set('followers', JSON.stringify(message));
    }

    // What the game last told its movie of the crosshair's target (Aim.cpp, HudAim::Told). Nothing is known
    // of it from the tap going in until the game next tells its movie.
    function told() {
      const thing = heard && near(things[look]) ? things[look] : null;
      return thing ? { ...thing, activate: thing.activate !== false, words: String(thing.text ?? '') } : { activate: false, words: '' };
    }

    // Crosshair.cpp.
    function crosshair() {
      if (!inPlay()) {
        set('targetlock', '');
        return set('crosshair', '');
      }
      if (targetLockSetting && targetLockState && shows('crosshair', mode())) set('targetlock', JSON.stringify(targetLockState));
      else set('targetlock', '');
      const cross = shows('crosshair', mode()) && crosshairEnabled;
      const sneak = player.sneaking && shows('stealth', mode());
      if (player.combat || player.sneaking || player.drawn) quiet = false;
      if (!cross && !sneak) return set('crosshair', '');
      const message = { on: told().activate, seen: sneak ? seen(eye.frame, eye.frames) : 0, sneak, word: sneak ? (eye.word ?? '').trim() : '' };
      if (crosshairOpacity !== null) message.opacity = crosshairOpacity;
      if (quiet) message.still = true; // sent only while it holds
      set('crosshair', JSON.stringify(message));
    }

    let lootPanel = false; // quick loot's panel shows items for the target (docs/contracts/quickloot.md)

    // Prompt.cpp, Compose: the game's rollover when it has one up, and otherwise the window for what the
    // crosshair is on past the game's reach and within twice it.
    function prompt() {
      described = -1;
      if (!inPlay() || !shows('rollover', mode())) return set('prompt', '');
      const thing = told();
      const text = splitPrompt(thing.words, thing.nameOnly === true);
      if (!text.name) return afar(things[look]);
      if (typeof thing.actor === 'number') described = thing.actor;
      const stats = [];
      if (typeof thing.field?.value === 'number') {
        const art = thing.kind === 'weapon' || thing.kind === 'ammo' ? 'damage' : thing.kind === 'armor' ? 'armor-rating' : '';
        const number = figure(thing.field.value, 0);
        stats.push({ art, text: art || !thing.field.label ? number : `${thing.field.label} ${number}` });
      }
      if (typeof thing.weight === 'number') stats.push({ art: 'weight', text: figure(thing.weight, 1) });
      if (typeof thing.cost === 'number') stats.push({ art: 'value', text: figure(thing.cost, 0) });
      // While quick loot's panel shows this target's items, the panel says what the keys do: no key here.
      const button = thing.button !== false && !lootPanel;
      const message = {
        art: thing.art ?? '',
        crime: thing.crime === true || text.tinted,
        device: player.pad ? 'pad' : 'keys',
        facts: thing.facts ? factLines(thing.facts, text.name) : [],
        keys: button ? (data.keys ?? ['KeyE']) : [],
        name: text.name,
        note: text.note,
        pad: button ? (data.pad ?? ['A']) : [],
        stats,
        verb: text.verb,
      };
      if (promptOpacity !== null) message.opacity = promptOpacity;
      if (thing.lore) message.lore = thing.lore;
      set('prompt', JSON.stringify(message));
    }

    // Prompt.cpp, Afar: what it is, with no deed and no key, from the thing itself (HudLook::Read, Numbers).
    function afar(thing) {
      const kind = thing?.facts?.kind;
      if (!sighted(thing) || near(thing) || !kind || kind === 'none' || !thing.name) return set('prompt', '');
      const stats = [];
      if (kind === 'item' || kind === 'book') {
        if (typeof thing.field?.value === 'number' && (thing.kind === 'weapon' || thing.kind === 'ammo')) stats.push({ art: 'damage', text: figure(thing.field.value, 0) });
        else if (thing.kind === 'armor' && thing.field?.value > 0) stats.push({ art: 'armor-rating', text: figure(thing.field.value, 0) });
        stats.push({ art: 'weight', text: figure(thing.weight ?? 0, 1) });
        stats.push({ art: 'value', text: figure(thing.cost ?? 0, 0) });
      }
      if (typeof thing.actor === 'number') described = thing.actor;
      const message = {
        art: thing.art ?? '',
        crime: thing.facts.crime === true,
        device: player.pad ? 'pad' : 'keys',
        facts: factLines(thing.facts, thing.name),
        keys: [],
        name: thing.name,
        note: thing.count > 1 ? String(thing.count) : '',
        pad: [],
        stats,
        verb: '',
      };
      if (promptOpacity !== null) message.opacity = promptOpacity;
      if (thing.lore) message.lore = thing.lore;
      set('prompt', JSON.stringify(message));
    }

    // Target.cpp.
    function target() {
      if (!inPlay() || !shows('enemy', mode())) return set('target', '');
      const drawable = (actor) => !!actor && !actor.dead;
      const aim = drawable(actors[aimed?.actor]) ? actors[aimed.actor] : null;
      const aimIsFoe = !!aim?.hostile;
      const foe = !aimIsFoe && clock() - struckAt <= kFought && drawable(actors[struck]) && actors[struck].hostile ? actors[struck] : null;
      // Whoever the prompt names, or its window describes, is left to it.
      const named = !!aimed?.named || (on.prompt && described >= 0 && described === aimed?.actor);
      const who = choose(!!aim, aimIsFoe, named, !!foe);
      const actor = who === 'aimed' ? aim : who === 'fought' ? foe : null;
      if (!actor?.name) return set('target', '');
      const isFoe = who === 'fought' || aimIsFoe;
      // A foe's health and a follower's are drawn; anyone else is drawn by name alone.
      const message = { art: actor.art ?? '', level: actor.level ?? 0, name: actor.name, tone: isFoe ? 'foe' : actor.teammate ? 'friend' : 'calm' };
      const health = isFoe || actor.teammate ? rounded(actor.health ?? NaN, actor.max ?? NaN) : { max: 0 };
      if (health.max > 0) Object.assign(message, health);
      if (health.max > 0 && specialState?.target) message.special = specialState.target;
      if (health.max > 0 && targetHealthVisual) Object.assign(message, targetHealthVisual);
      set('target', JSON.stringify(message));
    }

    // The shout's cooldown. The game counts the player's voiceRecoveryTime down while it runs (not while it is
    // paused); the plugin keeps what it began at, sends the seconds left to a tenth, then left 0 for a moment
    // once the voice is back, then nothing.
    let shoutLeft = Math.max(data.shout?.left ?? 0, 0);
    let shoutTotal = Math.max(data.shout?.total ?? shoutLeft, shoutLeft);
    let shoutBack = -Infinity; // the clock when the voice came back
    let shoutFlash = 0;
    let shoutAt = clock();
    function shout() {
      const now = clock();
      if (!paused && shoutLeft > 0) {
        shoutLeft = Math.max(shoutLeft - (now - shoutAt), 0);
        if (shoutLeft === 0) shoutBack = now;
      }
      shoutAt = now;
      if (!inPlay()) return set('shout', '');
      const left = Math.round(shoutLeft * 10) / 10;
      if (shoutLeft > 0 || now - shoutBack < kReadyFor) set('shout', JSON.stringify({ left, total: shoutTotal, flash: shoutFlash }));
      else set('shout', '');
    }
    const shouts = (seconds) => () => {
      if (shoutLeft > 0) return game.note('the voice is not back: the game flashes its shout meter instead');
      shoutLeft = shoutTotal = seconds;
      shoutFlash = 0;
      frame();
    };

    let oxygenState = data.oxygen ?? null;
    function oxygen() {
      if (!inPlay() || !oxygenState) return set('oxygen', '');
      set('oxygen', JSON.stringify(oxygenState));
    }

    let castingState = data.casting ?? null;
    function casting() {
      if (!inPlay() || !castingState) return set('casting', '');
      set('casting', JSON.stringify(castingState));
    }

    let specialState = null; // { player?, target? } driven by TrueHUD test events
    let targetHealthVisual = null;
    let specialFlashSeq = 0;

    // One frame: each part that is on reads the game.
    function frame() {
      if (on.shout) shout();
      if (on.oxygen) oxygen();
      if (on.casting) casting();
      if (on.vitals) vitals();
      if (on.crosshair) crosshair();
      if (on.prompt) prompt();
      if (on.target) target();
      if (on.followers) followers();
    }

    // One of the game's HUD mode messages: show true enters the mode, false leaves it.
    function hudMode(name, show) {
      const at = entered.indexOf(name);
      if (at >= 0) entered.splice(at, 1);
      if (show) entered.push(name);
      frame();
    }

    // The player switches a part off or on (Surface::Disable, Enable).
    function part(name, enabled) {
      on[name] = enabled;
      if (name === 'crosshair') on.targetlock = enabled;
      if (!enabled) {
        wanted[name] = '';
        if (name === 'crosshair') wanted.targetlock = '';
        sync();
        game.note(`"${name}" is off: the game draws its own again`);
        // The crosshair and the prompt share the tap on the game's movie: with both off it comes out, and
        // what the game had told is forgotten.
        if (!on.crosshair && !on.prompt) {
          heard = false;
          crosshairEnabled = true;
        }
      }
      frame();
    }

    const change = (fn) => () => {
      fn();
      frame();
    };
    const lose = (name, by) => change(() => (player[name] = { ...player[name], value: Math.max((player[name]?.value ?? 0) - by, 0) }));
    const switches = kParts.flatMap((name) => [
      { id: `${name}Off`, label: `The player switches "${name}" off`, run: () => part(name, false) },
      { id: `${name}On`, label: `The player switches "${name}" on`, run: () => part(name, true) },
    ]);

    return {
      // The room the page's parts take, which Core keeps (docs/contracts/widgets.md).
      onSend(channel, text) {
        if (channel === 'layout') layoutHeard(game, 'hud', text);
      },

      ready() {
        ready = true;
        frame();
        setInterval(frame, kFrame);
      },

      // The events are followed at once, where the plugin would follow them at its next frame.
      events: [
        { id: 'shoutFull', label: 'The player shouts Unrelenting Force, all three words: 45 seconds', run: shouts(45) },
        { id: 'shoutOne', label: 'The player shouts Whirlwind Sprint, one word: 20 seconds', run: shouts(20) },
        { id: 'shoutTooSoon', label: 'The player calls on the shout before the voice is back (FlashShoutMeter)', run: change(() => shoutLeft > 0 && shoutFlash++) },
        { id: 'lootPanel', label: "Quick loot's panel shows the items of what the crosshair is on", run: change(() => (lootPanel = true)) },
        { id: 'lootPanelGone', label: "Quick loot's panel goes", run: change(() => (lootPanel = false)) },
        { id: 'hit', label: 'The player is hit: 60 health lost', run: lose('health', 60) },
        { id: 'cast', label: 'The player casts: 45 magicka spent', run: lose('magicka', 45) },
        { id: 'sprint', label: 'The player sprints: 50 stamina spent', run: lose('stamina', 50) },
        {
          id: 'rest',
          label: 'Health, magicka and stamina are full again',
          run: change(() => {
            for (const name of ['health', 'magicka', 'stamina']) if (player[name]) player[name].value = player[name].max;
          }),
        },
        { id: 'followerHit', label: 'Kelsa is hit: 60 health lost', run: change(() => spend(follower('Kelsa'), 'health', 60)) },
        { id: 'followerCasts', label: 'Lydia casts: 40 magicka spent', run: change(() => spend(follower('Lydia'), 'magicka', 40)) },
        { id: 'followerAway', label: 'Lydia goes out of reach: she is no longer loaded', run: change(() => setNear('Lydia', false)) },
        {
          id: 'talkKelsa',
          label: 'The player talks with Kelsa: the HUD enters "DialogueMode"',
          run: () => {
            talkingWith = 'Kelsa';
            hudMode('DialogueMode', true);
          },
        },
        { id: 'lydiaComments', label: 'Lydia speaks a line of her own (an idle or a comment)', run: change(() => speaking.add('Lydia')) },
        { id: 'lydiaDone', label: "Lydia's line is over", run: change(() => speaking.delete('Lydia')) },
        {
          id: 'talkEnds',
          label: 'The conversation ends: the HUD leaves "DialogueMode"',
          run: () => {
            talkingWith = '';
            hudMode('DialogueMode', false);
          },
        },
        { id: 'followerBack', label: 'Lydia is loaded again', run: change(() => setNear('Lydia', true)) },
        {
          id: 'followerJoins',
          label: 'A follower joins the party, after the rest',
          run: change(() => party.push({ form: 0x2000 + party.length, name: `Recruit ${party.length}`, file: '', nearby: true, beast: false, health: { value: 100, max: 100 }, magicka: { value: 100, max: 100 } })),
        },
        {
          id: 'followerLeaves',
          label: 'The last follower leaves the party',
          run: change(() => {
            if (party.length > 1) party.pop();
          }),
        },
        { id: 'newPicture', label: "Lydia has a new picture: Vulkus's", run: change(() => follower('Lydia') && follower('Vulkus') && (follower('Lydia').file = follower('Vulkus').file)) },
        { id: 'pictureMissing', label: "Kelsa's picture is gone from the disk", run: change(() => follower('Kelsa') && (follower('Kelsa').file = 'Lodestar/portraits/gone-0.png')) },
        // With pictureMissing again after it: a file that failed, given anew under the same name (a retake).
        { id: 'pictureNone', label: 'Kelsa has no picture for now: her file is empty', run: change(() => follower('Kelsa') && (follower('Kelsa').file = '')) },
        { id: 'later', label: 'Three seconds pass', run: change(() => (skipped += 3)) },
        {
          id: 'still',
          label: 'The player stands still for four seconds: neither moving nor turning the camera',
          run: change(() => (quiet = true)),
        },
        { id: 'crosshairDim', label: 'Crosshair opacity set to 35%', run: change(() => (crosshairOpacity = 35)) },
        { id: 'crosshairFull', label: 'Crosshair opacity set to 100%', run: change(() => (crosshairOpacity = 100)) },
        { id: 'promptClear', label: 'Prompt window opacity set to 0%', run: change(() => (promptOpacity = 0)) },
        { id: 'promptFull', label: 'Prompt window opacity set to 100%', run: change(() => (promptOpacity = 100)) },
        { id: 'styleFrost', label: 'Player frame set to Frost Aperture', run: change(() => (vitalsStyle = 'frost')) },
        { id: 'styleChalkline', label: 'Player frame set to Chalkline', run: change(() => (vitalsStyle = 'chalkline')) },
        { id: 'followerFrost', label: 'Follower frame set to Frost Aperture', run: change(() => (followerStyle = 'frost')) },
        { id: 'followerChalkline', label: 'Follower frame set to Chalkline', run: change(() => (followerStyle = 'chalkline')) },
        { id: 'xpGain', label: 'Player gains 25% XP toward next level', run: change(() => (player.xp = Math.min(100, xpPercent(player.xp) + 25))) },
        { id: 'xpReady', label: 'Player XP reaches 100% (ready to level up)', run: change(() => (player.xp = 100)) },
        {
          id: 'specialBuild',
          label: 'TrueHUD special bar fills on player and target (Valhalla Stun)',
          run: change(() => {
            specialState = {
              player: { value: 42, max: 100 },
              target: { value: 65, max: 100 },
            };
          }),
        },
        {
          id: 'specialColor',
          label: 'TrueHUD overrides special bar color to #ff3300',
          run: change(() => {
            if (!specialState) specialState = { player: { value: 42, max: 100 }, target: { value: 65, max: 100 } };
            specialState = {
              player: { ...specialState.player, color: '#ff3300' },
              target: { ...specialState.target, color: '#ff3300' },
            };
          }),
        },
        {
          id: 'specialFlash',
          label: 'TrueHUD flashes player and target special bars',
          run: change(() => {
            if (!specialState) specialState = { player: { value: 42, max: 100 }, target: { value: 65, max: 100 } };
            const seq = ++specialFlashSeq;
            specialState = {
              player: { ...specialState.player, flash: seq, flashColor: '#ffffff' },
              target: { ...specialState.target, flash: seq, flashColor: '#ffffff', flashLong: true },
            };
          }),
        },
        { id: 'moves', label: 'The player takes a step (or turns the camera)', run: change(() => (quiet = false)) },
        { id: 'combat', label: 'A fight starts', run: change(() => (player.combat = true)) },
        { id: 'combatEnds', label: 'The fight is over', run: change(() => (player.combat = false)) },
        { id: 'draw', label: 'The player draws their weapon', run: change(() => (player.drawn = true)) },
        { id: 'sheathe', label: 'The player puts their weapon away', run: change(() => (player.drawn = false)) },
        {
          id: 'shoot',
          label: 'The player looses an arrow',
          run: change(() => {
            if (player.ammo) player.ammo.count = Math.max((player.ammo.count ?? 0) - 1, 0);
          }),
        },
        {
          id: 'swing',
          label: "The right hand's weapon spends some of its charge",
          run: change(() => {
            if (player.right) player.right.value = Math.max(player.right.value - 400, 0);
          }),
        },
        {
          id: 'sneak',
          label: 'The player crouches: the HUD enters "StealthMode"',
          run() {
            player.sneaking = true;
            hudMode('StealthMode', true);
          },
        },
        {
          id: 'stand',
          label: 'The player stands: the HUD leaves "StealthMode"',
          run() {
            player.sneaking = false;
            hudMode('StealthMode', false);
          },
        },
        {
          id: 'noticed',
          label: "Someone grows warier: the game's eye opens further",
          run: change(() => {
            const next = eye.steps[step++ % Math.max(eye.steps.length, 1)];
            if (next) Object.assign(eye, next);
          }),
        },
        {
          id: 'look',
          label: 'The crosshair moves to the next thing',
          run: change(() => {
            look = things.length ? (look + 1) % things.length : -1;
            heard = true;
          }),
        },
        {
          id: 'approach',
          label: 'The player walks up to what the crosshair is on: within the game\'s reach',
          run: change(() => {
            if (things[look]) things[look] = { ...things[look], distance: Math.min(things[look].distance ?? 0, pickLength) };
            heard = true;
          }),
        },
        {
          id: 'backAway',
          label: 'The player backs away from it: past twice the reach',
          run: change(() => {
            if (things[look]) things[look] = { ...things[look], distance: 2 * pickLength + 100 };
          }),
        },
        {
          id: 'pickLock',
          label: 'The lock of what the crosshair is on is picked',
          run: change(() => {
            if (things[look]?.facts) things[look] = { ...things[look], facts: { ...things[look].facts, lock: -1, haveKey: false } };
          }),
        },
        {
          id: 'lookAway',
          label: 'The crosshair is on nothing',
          run: change(() => {
            look = -1;
            heard = true;
          }),
        },
        {
          id: 'aim',
          label: 'The crosshair moves to the next person or creature',
          run: change(() => (aimed = actors.length ? { actor: ((aimed?.actor ?? -1) + 1) % actors.length, named: false } : null)),
        },
        { id: 'aimAway', label: 'The crosshair is on nobody', run: change(() => (aimed = null)) },
        {
          id: 'strike',
          label: 'The player strikes the first foe: 70 of their health lost',
          run: change(() => {
            struck = actors.findIndex((actor) => actor.hostile && !actor.dead);
            struckAt = clock();
            const foe = actors[struck];
            if (foe) foe.health = Math.max((foe.health ?? 0) - 70, 0);
          }),
        },
        {
          id: 'kill',
          label: 'The foe struck last dies',
          run: change(() => {
            if (actors[struck]) Object.assign(actors[struck], { health: 0, dead: true });
          }),
        },
        { id: 'gameCrosshairOff', label: 'The game puts its crosshair away (SetCrosshairEnabled false)', run: change(() => (crosshairEnabled = false)) },
        { id: 'gameCrosshairOn', label: 'The game brings its crosshair back', run: change(() => (crosshairEnabled = true)) },
        {
          id: 'tdmLock',
          label: 'TDM locks onto a hostile target (and hides the center crosshair)',
          run: change(() => {
            crosshairEnabled = false;
            targetLockState = { id: 0x0001a695, x: 0.58, y: 0.44, s: 1.0, t: 'foe' };
          }),
        },
        {
          id: 'tdmSwitch',
          label: 'TDM switches lock to a friendly actor',
          run: change(() => {
            targetLockState = { id: 0x0001a696, x: 0.36, y: 0.48, s: 0.85, t: 'friend' };
          }),
        },
        {
          id: 'tdmUnlock',
          label: 'TDM unlocks target (and restores the crosshair)',
          run: change(() => {
            targetLockState = null;
            crosshairEnabled = true;
          }),
        },
        { id: 'targetLockSettingOff', label: 'The player disables Target lock reticle in settings', run: change(() => (targetLockSetting = false)) },
        { id: 'targetLockSettingOn', label: 'The player enables Target lock reticle in settings', run: change(() => (targetLockSetting = true)) },
        { id: 'padOn', label: 'The player takes up the pad', run: change(() => (player.pad = true)) },
        { id: 'padOff', label: 'The player goes back to the keyboard', run: change(() => (player.pad = false)) },
        { id: 'pause', label: 'The game is paused', run: change(() => (paused = true)) },
        { id: 'resume', label: 'The game goes on', run: change(() => (paused = false)) },
        { id: 'menuOpens', label: 'A menu opens: the HUD enters "TweenMode"', run: () => hudMode('TweenMode', true) },
        { id: 'menuCloses', label: 'The menu closes: the HUD leaves "TweenMode"', run: () => hudMode('TweenMode', false) },
        { id: 'mount', label: 'The player mounts a horse: the HUD enters "HorseMode"', run: () => hudMode('HorseMode', true) },
        { id: 'dismount', label: 'The player dismounts: the HUD leaves "HorseMode"', run: () => hudMode('HorseMode', false) },
        { id: 'hudOff', label: 'The game stops drawing its HUD (the "tm" command)', run: change(() => (visible = false)) },
        { id: 'hudOn', label: 'The game draws its HUD again', run: change(() => (visible = true)) },
        { id: 'dive', label: 'The player dives underwater (68% breath)', run: change(() => (oxygenState = { part: 0.68, left: 21, max: 30, low: false, wb: false, refilling: false })) },
        { id: 'lowBreath', label: 'Breath drops low (18%, 5s left)', run: change(() => (oxygenState = { part: 0.18, left: 5, max: 30, low: true, wb: false, refilling: false })) },
        { id: 'waterbreathing', label: 'Waterbreathing active while submerged', run: change(() => (oxygenState = { part: 1, left: 0, max: 30, low: false, wb: true, refilling: false })) },
        { id: 'surface', label: 'The player surfaces and recovers full breath', run: change(() => (oxygenState = null)) },
        { id: 'castSpell', label: 'Charging Fireball (68%, 0.4s)', run: change(() => (castingState = { kind: 'spell', bars: [{ label: 'Fireball', icon: 'fire', tone: 'fire', part: 0.68, left: 0.4, ready: false, channel: false }] })) },
        { id: 'castDual', label: 'Dual-casting Ice Storm held ready', run: change(() => (castingState = { kind: 'spell', bars: [{ label: 'Ice Storm', icon: 'frost', tone: 'frost', badge: 'DUAL', part: 1, left: 0, ready: true, channel: false }] })) },
        { id: 'castShout', label: 'Charging Unrelenting Force (2/3 words)', run: change(() => (castingState = { kind: 'shout', label: 'Unrelenting Force', icon: 'cat-shouts', words: ['FUS', 'RO', 'DAH'], segs: [1, 1, 0.5], lit: 2, ready: false })) },
        { id: 'drawBow', label: 'Drawing Nightingale Bow (78%)', run: change(() => (castingState = { kind: 'bow', bars: [{ label: 'Nightingale Bow', icon: 'arrow', tone: 'bow', part: 0.78, pct: 78, ready: false, channel: false }] })) },
        {
          id: 'castSplit',
          label: 'Independent dual-hand casts (Fast Healing + Firebolt)',
          run: change(
            () =>
              (castingState = {
                kind: 'spell',
                bars: [
                  { label: 'Fast Healing', icon: 'skill-restoration', tone: 'restore', badge: 'L', part: 1, left: 0, ready: false, channel: true },
                  { label: 'Firebolt', icon: 'fire', tone: 'fire', badge: 'R', part: 0.46, left: 0.5, ready: false, channel: false },
                ],
              }),
          ),
        },
        { id: 'castClear', label: 'Casting / drawing ends', run: change(() => (castingState = null)) },
        {
          id: 'promptLore',
          label: 'Attach LoreBox text to the current world target',
          run: change(() => {
            if (things[look]) things[look] = { ...things[look], lore: 'Myths claim Daedric should always be worked on at night, but never during an eclipse.' };
          }),
        },
        ...switches,
      ],
    };
  },
};
