// The plugin's side of the centre banners (src/surfaces/banners/Banners.cpp, g_view), for the harness.
// The game queues its banners and hands them to its HUD movie one at a time, asking first whether the last is
// over. Each one handed over goes to the page on 'banner' as JSON, and the view is shown. The page says 'cue'
// when it puts objectives up and 'idle' when the banner is over, each with the banner's number. On 'idle' the
// view is hidden, and the game hands over the next.
// The scenario's data:
//   banners       the game's calls of ShowNotification that are queued as the page comes up, in order. Each:
//                 { text, status, sound, objectives: [{ text, status }], type, level, from, to, dragon },
//                 any of them left out as the game may leave an argument out
//   levelUpText   the HUD movie's own words for a level gained, in the game's language
//   events        calls for the events below, by the event's id, where the scenario wants its own
import { layoutHeard } from './shared/layout.js';

const kLongest = 30000; // a page that has not said 'idle' after this long is taken to be gone
const kAsks = 100; // how often the game asks whether it may hand over the next banner (a guess: every frame or so)

// What the game hands over for each event, unless the scenario has its own.
const usual = {
  questStarted: {
    text: 'The Golden Claw',
    status: 'Started',
    sound: 'UIQuestStart',
    objectives: [{ text: 'Retrieve the Golden Claw', status: '' }],
  },
  objective: { objectives: [{ text: 'Bring the claw to Lucan', status: '' }] },
  objectiveCompleted: {
    objectives: [
      { text: 'Retrieve the Golden Claw', status: 'Completed' },
      { text: 'Bring the claw to Lucan', status: '' },
    ],
  },
  questCompleted: { text: 'The Golden Claw', status: 'Completed', sound: 'UIQuestComplete' },
  questFailed: {
    text: 'Bound Until Death',
    status: 'Failed',
    sound: 'UIQuestFail',
    objectives: [{ text: 'Kill Vittoria Vici while she addresses her guests', status: 'Failed' }],
  },
  skill: { text: 'Sneak Increased to 32', sound: 'UISkillIncrease', type: 1, level: 14, from: 0.42, to: 0.55 },
  skillLevel: { text: 'Smithing Increased to 60', sound: 'UISkillIncrease', type: 1, level: 14, from: 0.93, to: 1.07 },
  level: { text: 'Level Up', sound: 'UILevelUp', type: 2, level: 15, from: 0.07, to: 0.07 },
  word: { text: 'Word of Power Learned', status: 'Yol - Fire, Fire Breath', sound: 'UINewShoutLearned', type: 3, dragon: 'YOL' },
  soul: { text: 'Dragon Soul Absorbed', sound: 'UIDragonSoulAbsorbed' },
  discovered: { text: 'Ustengrav', status: 'Discovered', sound: 'UIDiscoverLocation' },
};

const text = (value) => (typeof value === 'string' ? value : '');
const number = (value) => (typeof value === 'number' ? value : 0);

export default {
  title: 'Centre banners',
  page: 'banners',
  kind: 'hud',

  start(data, game) {
    const calls = { ...usual, ...data.events };
    const waiting = []; // the game's queue: banners still to be handed over
    let on = true; // the surface is switched on: the tap takes the movie's calls
    let seq = 0; // of the banner the page has now
    let busy = false; // the page has one up
    let since = 0;
    let asking = 0;

    // ShowNotification(text, status, sound, objectives, type, level, from, to, dragon text).
    function show(call) {
      const from = number(call.from);
      const to = number(call.to);
      const banner = {
        text: text(call.text),
        status: text(call.status),
        sound: text(call.sound),
        objectives: (call.objectives ?? []).map((line) => ({ text: text(line.text), status: text(line.status) })),
        type: Math.trunc(number(call.type)),
        level: Math.trunc(number(call.level)),
        from,
        to,
        dragon: text(call.dragon),
        levelUp: from < 1 && to >= 1 ? text(data.levelUpText) : '',
        seq: ++seq,
      };
      // Before the page hears of it: its answer is heard only once the banner is the one it has.
      busy = true;
      since = performance.now();
      game.show('banner', banner);
      if (call.sound) game.note(`the plugin plays the banner's sound: ${call.sound}`);
    }

    // CanShowNotification(): no while the page has a banner up, unless it has had it far too long.
    function canShow() {
      if (!busy) return true;
      if (performance.now() - since <= kLongest) return false;
      game.note('the page never finished a banner: the next one is taken anyway');
      busy = false;
      game.hide('banner');
      return true;
    }

    // The game asks, and hands over its next banner when the answer is yes.
    function ask() {
      if (waiting.length && canShow()) show(waiting.shift());
      if (!waiting.length) {
        clearInterval(asking);
        asking = 0;
      }
    }

    function queue(...banners) {
      if (!on) {
        game.note(`the surface is off: the game's own movie draws what is handed over (${banners.length})`);
        return;
      }
      waiting.push(...banners);
      ask();
      if (waiting.length && !asking) asking = setInterval(ask, kAsks);
    }

    // The number of the banner a page message is about, when it is the one the page has now.
    const current = (argument) => /^\d/.test(argument) && busy && parseInt(argument, 10) === seq;

    // The page's messages are heard on another thread, so never inside the call that sent it the banner.
    function heard(channel, argument) {
      if (!current(argument)) return;
      if (channel === 'idle') {
        busy = false;
        game.hide('banner');
      } else if (channel === 'cue') {
        game.note('the plugin plays the sound the movie plays with objectives: UIObjectiveNew');
      }
    }

    const one = (id, label) => ({ id, label, run: () => queue(calls[id]) });

    return {
      ready() {
        queue(...(data.banners ?? []));
      },

      onSend(channel, argument) {
        if (channel === 'layout') return layoutHeard(game, 'banners', argument);
        heard(channel, argument);
      },

      events: [
        one('questStarted', 'A quest starts'),
        one('objective', 'A new objective'),
        one('objectiveCompleted', 'An objective is completed, and the next comes'),
        one('questCompleted', 'A quest is completed'),
        one('questFailed', 'A quest fails'),
        one('skill', 'A skill increases'),
        one('skillLevel', 'A skill increases and the player gains a level'),
        one('level', "The player's level, on its own"),
        one('word', 'A word of power is learned'),
        one('soul', 'A dragon soul is absorbed'),
        one('discovered', 'A place is discovered'),
        {
          id: 'several',
          label: 'Four banners, queued one after another',
          run: () => queue(calls.discovered, calls.questStarted, calls.skill, calls.word),
        },
        {
          id: 'off',
          label: 'Banners are switched off',
          run() {
            if (waiting.length) game.note(`the surface is off: the game's own movie draws the ${waiting.length} still queued`);
            on = false;
            waiting.length = 0;
            busy = false;
            game.hide('banner');
          },
        },
        { id: 'on', label: 'Banners are switched on again', run: () => (on = true) },
      ],
    };
  },
};
