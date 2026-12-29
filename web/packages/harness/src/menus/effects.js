// The plugin's side of the active effects (src/surfaces/effects/Effects.cpp), for the harness.
// Once a second the plugin reads the timed effects on the player and, when the list has changed, sends the
// whole of it on 'effects' as JSON: the survival rows first (Survival.cpp), then the soonest to end, 6 at most. The view is shown while the list
// has a row, and hidden while it has none, the HUD is off, or the HUD is in a mode the game draws no meters
// in (a menu, dialogue, the map). The page sends nothing.
// The scenario's data:
//   settings   the "effects" section of Lodestar.json: { showBelow, survival } (default 180, true)
//   effects    the player's active effects, as the game holds them: { id, name, spell, duration, elapsed,
//              harm, hidden, inactive, dispelled, from, arch, resist, av, school }. duration and elapsed in
//              seconds; spell is the name of what cast it; hidden is the effect's "hide in UI" flag. The last
//              five are the game's own numbers, left out where the game has none: the spell type of what
//              cast it, the effect's archetype, the actor value that resists it, the one it works on, and
//              the skill it belongs to
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   paused     true starts with the game paused: no time passes
//   arrivals   the effects the 'added' event brings, in turn
//   poison     the effect the 'poisoned' event brings
//   changed    the settings the 'setting' event changes
//   survival   Survival Mode and its needs: { mode, ladders, hungrier, affliction }. mode is Survival_ModeEnabled
//              (default 0: off). ladders: { hunger, cold, ... }, each { value, starts, most }, the globals the
//              plugin reads a need's bar from. hungrier: what each 'hungrier' event brings, { value, effect }:
//              the hunger value and the stage spell put on in place of the last. affliction: the effect
//              'afflicted' brings.
//   A survival effect is one of the effects with no time (duration 0) and these besides: spellId, the spell's
//   FormID; need, stage and ladder, as the plugin's table of known spells has the spell (SurvivalRules.cpp);
//   a disease is one with from 1 and no need.
import { layoutHeard } from './shared/layout.js';

const kEvery = 1000; // how often the player's effects are read
const kMost = 6; // effects drawn at once

// What the page picks an effect's icon by, each the game's own number and -1 for none.
const kKind = ['from', 'arch', 'resist', 'av', 'school'];

// The HUD modes in which the game draws its own meters and compass. No mode known counts as one of them.
const kShown = ['', 'All', 'StealthMode', 'Favor', 'Swimming', 'HorseMode', 'WarHorseMode'];

// Survival::Need, in its order, and Group: the needs, then afflictions, diseases and phobias.
const kNeeds = ['hunger', 'cold', 'water', 'fatigue', 'thirst', 'dirt', 'stress', 'fear', 'affliction', 'disease'];
const kGroup = { affliction: 1, disease: 2, fear: 3 };
const kDisease = 1; // MagicSystem::SpellType

// Survival::Part: how far the value has gone from its stage's start toward the next, or the most past the last.
function partOf(ladder) {
  const starts = ladder?.starts ?? [];
  if (!starts.length || typeof ladder.value !== 'number') return null;
  let from = 0;
  let to = starts[0];
  for (let i = 0; i < starts.length && ladder.value >= starts[i]; i++) {
    from = starts[i];
    to = i + 1 < starts.length ? starts[i + 1] : ladder.most;
  }
  if (!(to > from)) return 1;
  return Math.min(Math.max((ladder.value - from) / (to - from), 0), 1);
}

// Survival::Sooner.
function sooner(a, b) {
  if (!!a.need !== !!b.need) return a.need ? -1 : 1;
  if (!a.need) return a.left - b.left;
  const group = (row) => kGroup[row.need] ?? 0;
  if (group(a) !== group(b)) return group(a) - group(b);
  if (a.stage !== b.stage) return b.stage - a.stage;
  return kNeeds.indexOf(a.need) - kNeeds.indexOf(b.need);
}

export default {
  title: 'Active effects',
  page: 'effects',
  kind: 'hud',

  start(data, game) {
    const effects = data.effects ?? [];
    const arrivals = data.arrivals ?? [];
    const entered = ['All']; // the HUD modes entered and not left: the last is in force
    if (data.hud?.mode && data.hud.mode !== 'All') entered.push(data.hud.mode);
    let visible = data.hud?.visible !== false;
    let paused = data.paused === true;
    let showBelow = 180;
    let survivalShown = true; // the setting "survival"
    const survival = data.survival ?? {};
    const ladders = survival.ladders ?? {};
    let coldLast = null; // Survival::Trend on the cold value
    let coldFalling = false;
    let hungrierTurn = 0;
    let sent = ''; // what the page has now
    let lastId = Math.max(0, ...effects.map((effect) => effect.id ?? 0));
    let turn = 0;

    // SetShowBelow: an effect is drawn once it has this many seconds left or fewer. 0 draws it for its whole time.
    function setShowBelow(settings) {
      showBelow = Math.min(Math.max(typeof settings?.showBelow === 'number' ? settings.showBelow : 180, 0), 3600);
      survivalShown = typeof settings?.survival === 'boolean' ? settings.survival : true;
    }

    // One of the game's HUD mode messages (HudModes::Note): show true enters the mode, false leaves it.
    function hudMode(mode, show) {
      const at = entered.indexOf(mode);
      if (at >= 0) entered.splice(at, 1);
      if (show) entered.push(mode);
      update(); // a mode change is followed at once, without waiting out the second
    }

    // Read(): what of the player's effects is drawn.
    function read() {
      const rows = [];
      for (const effect of effects) {
        if (!(effect.duration > 0) || effect.inactive || effect.dispelled || effect.hidden) continue;
        const left = effect.duration - (effect.elapsed ?? 0);
        if (left <= 0 || (showBelow > 0 && left > showBelow)) continue;
        const name = effect.name || effect.spell;
        if (name) {
          const kind = Object.fromEntries(kKind.map((key) => [key, typeof effect[key] === 'number' ? effect[key] : -1]));
          rows.push({ id: effect.id, name, left, total: effect.duration, harm: effect.harm === true, ...kind });
        }
      }
      if (survivalShown) rows.push(...lasting());
      return rows.sort(sooner).slice(0, kMost);
    }

    // Survival::Read: a constant effect the game shows and calls harmful, of a known survival spell while
    // Survival Mode is on, or of a disease; one row a spell.
    function lasting() {
      if (typeof ladders.cold?.value === 'number') {
        if (coldLast !== null && ladders.cold.value !== coldLast) coldFalling = ladders.cold.value < coldLast;
        coldLast = ladders.cold.value;
      }
      const on = (survival.mode ?? 0) >= 1;
      const rows = [];
      for (const effect of effects) {
        if (effect.duration > 0 || effect.inactive || effect.dispelled || effect.hidden || effect.harm !== true) continue;
        if (typeof effect.spellId !== 'number') continue;
        let row;
        if (effect.need) {
          if (!on) continue;
          const part = effect.ladder ? partOf(ladders[effect.need]) : null;
          row = { need: effect.need, stage: effect.stage ?? 0, part: part === null ? -1 : Math.round(part * 100) / 100 };
        } else if (effect.from === kDisease) {
          row = { need: 'disease', stage: 0, part: -1 };
        } else continue;
        if (rows.some((other) => other.id === effect.spellId)) continue;
        const name = effect.spell || effect.name;
        if (!name) continue;
        rows.push({ id: effect.spellId, name, ...row, ...(row.need === 'cold' && coldFalling ? { warming: true } : {}) });
      }
      return rows;
    }

    // Update(): the page is sent the list only when it has changed.
    function update() {
      const rows = visible && kShown.includes(entered.at(-1) ?? '') ? read() : [];
      if (!rows.length) {
        if (sent) {
          sent = '';
          game.hide('effects');
        }
        return;
      }
      const message = JSON.stringify(
        rows.map((row) => (row.need ? row : { ...row, left: Math.ceil(row.left), total: Math.ceil(row.total) })),
      );
      if (message !== sent) {
        game.show('effects', message);
        sent = message;
      }
    }

    // Time passes in the game: every effect is that much older, and one that has had its time is gone.
    function pass(seconds) {
      for (const effect of effects) {
        if (effect.duration > 0 && !effect.inactive) effect.elapsed = (effect.elapsed ?? 0) + seconds;
      }
      for (let i = effects.length - 1; i >= 0; i--) {
        if (effects[i].duration > 0 && effects[i].elapsed >= effects[i].duration) effects.splice(i, 1);
      }
    }

    function add(effect) {
      if (!effect) return;
      effects.push({ ...effect, id: ++lastId, elapsed: 0 });
      update();
    }

    // The events read again at once, where the plugin would at its next second.
    return {
      // The room the page's parts take, which Core keeps (docs/contracts/widgets.md).
      onSend(channel, text) {
        if (channel === 'layout') layoutHeard(game, 'effects', text);
      },

      ready() {
        setShowBelow(data.settings);
        update();
        setInterval(() => {
          if (!paused) pass(kEvery / 1000);
          update();
        }, kEvery);
      },

      events: [
        { id: 'added', label: 'An effect is added (a potion, a spell)', run: () => add(arrivals[turn++ % Math.max(arrivals.length, 1)]) },
        { id: 'poisoned', label: 'A harmful effect is added', run: () => add(data.poison) },
        {
          id: 'expire',
          label: 'The soonest to end runs out',
          run() {
            const first = read()[0];
            const at = effects.findIndex((effect) => effect.id === first?.id);
            if (at >= 0) effects.splice(at, 1);
            update();
          },
        },
        {
          id: 'second',
          label: 'A second passes',
          run() {
            pass(1);
            update();
          },
        },
        {
          id: 'minute',
          label: 'A minute passes',
          run() {
            pass(60);
            update();
          },
        },
        {
          id: 'dispel',
          label: 'Every effect is dispelled',
          run() {
            for (const effect of effects) if (effect.duration > 0) effect.dispelled = true;
            update();
          },
        },
        {
          id: 'hungrier',
          label: 'Hunger goes a stage worse',
          run() {
            const step = survival.hungrier?.[hungrierTurn++];
            if (!step) return;
            if (ladders.hunger) ladders.hunger.value = step.value;
            const at = effects.findIndex((effect) => effect.need === 'hunger' && effect.duration === 0 && effect.harm);
            if (at >= 0) effects.splice(at, 1);
            add({ duration: 0, ...step.effect });
          },
        },
        {
          id: 'warming',
          label: 'The player stands by a fire: the cold value falls',
          run() {
            if (ladders.cold) ladders.cold.value -= 20;
            update();
          },
        },
        {
          id: 'chilling',
          label: 'The player walks out into the snow: the cold value rises',
          run() {
            if (ladders.cold) ladders.cold.value += 20;
            update();
          },
        },
        { id: 'afflicted', label: 'An affliction sets in', run: () => add(survival.affliction) },
        {
          id: 'survivalOff',
          label: 'Survival Mode is switched off',
          run() {
            survival.mode = 0;
            update();
          },
        },
        {
          id: 'survivalOn',
          label: 'Survival Mode is switched on',
          run() {
            survival.mode = 1;
            update();
          },
        },
        {
          id: 'noSurvival',
          label: 'The player switches off "Survival needs and diseases"',
          run() {
            setShowBelow({ showBelow, survival: false });
            update();
          },
        },
        { id: 'pause', label: 'The game is paused', run: () => (paused = true) },
        { id: 'resume', label: 'The game goes on', run: () => (paused = false) },
        { id: 'menuOpens', label: 'A menu opens: the HUD enters "TweenMode"', run: () => hudMode('TweenMode', true) },
        { id: 'menuCloses', label: 'The menu closes: the HUD leaves "TweenMode"', run: () => hudMode('TweenMode', false) },
        { id: 'dialogue', label: 'Dialogue starts: the HUD enters "DialogueMode"', run: () => hudMode('DialogueMode', true) },
        { id: 'dialogueEnds', label: 'Dialogue ends: the HUD leaves "DialogueMode"', run: () => hudMode('DialogueMode', false) },
        {
          id: 'hudOff',
          label: 'The game stops drawing its HUD (the "tm" command)',
          run() {
            visible = false;
            update();
          },
        },
        {
          id: 'hudOn',
          label: 'The game draws its HUD again',
          run() {
            visible = true;
            update();
          },
        },
        {
          id: 'setting',
          label: 'The player changes "Show once this little is left"',
          run() {
            setShowBelow({ showBelow, ...data.changed });
            update();
          },
        },
      ],
    };
  },
};
