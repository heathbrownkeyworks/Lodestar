// The plugin's side of the quest tracker, for the harness (docs/contracts/tracker.md; the plugin is not written
// yet). Once a frame it reads the quests the player tracks and sends the page the whole of it on 'tracker' as
// JSON when that differs from what the page has: two quests at most, in the Journal's order, each with the
// objectives the game shows and has not marked done or failed. An objective just done or failed stays for
// 3 seconds with `done` or `failed`. The view is hidden while there is nothing to draw or the HUD is in a mode
// without the tracker. The page sends nothing.
// The scenario's data:
//   quests     the game's quests in the Journal's order: { id, name, type (the Journal's numbers: 1 main,
//              3 Thieves Guild, 8 side, ...), tracked, completed, misc (the Miscellaneous entry, id 0),
//              objectives: [{ text, state: 'shown' | 'hidden' (not given yet) | 'done' | 'failed', of (under
//              Miscellaneous: the form ID of the quest it belongs to) }] }
//   arrival    the quest the 'newQuest' event starts, tracked
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   still      true starts with the player standing still (core/Stillness.h): the message says still
//   engaged    true starts with the player ready for a fight, which keeps the tracker up however still
import { layoutHeard } from './shared/layout.js';

const kMost = 2; // quests drawn
const kLinger = 3000; // ms an objective just done or failed stays

// The HUD modes in which the tracker is drawn. No mode known counts as "All".
const kShown = ['', 'All', 'StealthMode', 'Swimming', 'HorseMode', 'WarHorseMode'];

// The Journal's icons by the game's number for the kind of quest (journal/src/Quests.svelte).
const kArts = ['quest-side', 'quest-main', 'quest-college', 'quest-thieves', 'quest-brotherhood', 'quest-companions', 'quest-misc', 'quest-daedric', 'quest-side', 'quest-civil-war', 'quest-dawnguard', 'quest-dragonborn'];
const artOf = (quest) => (quest.misc ? 'quest-misc' : (kArts[quest.type] ?? 'quest-side'));

export default {
  title: 'Quest tracker',
  page: 'tracker',
  kind: 'hud',
  backdrop: 'snow', // a bright sky behind it: the hard case for words over the game

  start(data, game) {
    const quests = (data.quests ?? []).map((quest) => ({
      ...quest,
      objectives: (quest.objectives ?? []).map((objective) => ({ state: 'shown', ...objective, until: 0 })),
    }));
    const entered = ['All']; // the HUD modes entered and not left: the last is in force
    if (data.hud?.mode && data.hud.mode !== 'All') entered.push(data.hud.mode);
    let visible = data.hud?.visible !== false;
    let engaged = data.engaged === true;
    let quiet = data.still === true && !engaged;
    let trackerOpacity = typeof data.settings?.tracker?.opacity === 'number' ? data.settings.tracker.opacity : null; // null = default 50% (omitted in message unless set by setting/event)
    let sent = '';
    let shown = false;
    let arrived = false;

    // What the page draws of one quest, or null when it has nothing left to show.
    function entry(quest, now) {
      const objectives = [];
      quest.objectives.forEach((objective, index) => {
        const id = quest.misc ? (objective.of ?? 0) * 1000 + index : index;
        if (objective.state === 'shown') objectives.push({ id, text: objective.text ?? '' });
        else if ((objective.state === 'done' || objective.state === 'failed') && objective.until > now)
          objectives.push({ id, text: objective.text ?? '', [objective.state]: true });
      });
      if (!objectives.length) return null;
      return { id: quest.misc ? 0 : quest.id, name: quest.name ?? '', art: artOf(quest), objectives };
    }

    function read() {
      const now = performance.now();
      const tracked = [...quests.filter((quest) => !quest.misc), ...quests.filter((quest) => quest.misc)]
        .filter((quest) => quest.tracked)
        .map((quest) => entry(quest, now))
        .filter(Boolean);
      if (!tracked.length) return null;
      const reading = { quests: tracked.slice(0, kMost) };
      if (tracked.length > kMost) reading.more = tracked.length - kMost;
      if (quiet && !engaged) reading.still = true;
      if (trackerOpacity !== null) reading.opacity = trackerOpacity;
      return reading;
    }

    // Once a frame: sent when it differs from what the page has.
    function frame() {
      const up = visible && kShown.includes(entered.at(-1) ?? '');
      const reading = up ? read() : null;
      if (!reading) {
        if (shown) {
          shown = false;
          game.hide('tracker');
        }
        return;
      }
      const message = JSON.stringify(reading);
      if (!shown || message !== sent) {
        game.show('tracker', message);
        sent = message;
        shown = true;
      }
    }

    // An objective is done or failed: it stays its 3 seconds, and a frame comes when they are over.
    function settle(objective, state) {
      objective.state = state;
      objective.until = performance.now() + kLinger;
      setTimeout(frame, kLinger + 20);
    }

    const drawn = () => quests.filter((quest) => quest.tracked && entry(quest, performance.now()));
    const open = (quest) => quest?.objectives.find((objective) => objective.state === 'shown');

    function hudMode(mode, show) {
      const at = entered.indexOf(mode);
      if (at >= 0) entered.splice(at, 1);
      if (show) entered.push(mode);
      frame();
    }

    const set = (change) => () => {
      change();
      frame();
    };

    return {
      // The room the page's parts take, which Core keeps (docs/contracts/widgets.md).
      onSend(channel, text) {
        if (channel === 'layout') layoutHeard(game, 'tracker', text);
      },

      ready: frame,

      events: [
        {
          id: 'advance',
          label: "The first quest moves on: its first objective is done and the next one given",
          run: set(() => {
            const quest = drawn()[0];
            const objective = open(quest);
            if (!objective) return;
            settle(objective, 'done');
            const next = quest.objectives.find((one) => one.state === 'hidden');
            if (next) next.state = 'shown';
          }),
        },
        {
          id: 'given',
          label: 'The second quest gives a new objective',
          run: set(() => {
            const quest = drawn()[1] ?? drawn()[0];
            const next = quest?.objectives.find((one) => one.state === 'hidden');
            if (next) next.state = 'shown';
            else quest?.objectives.push({ text: 'Return to the Ragged Flagon', state: 'shown', until: 0 });
          }),
        },
        {
          id: 'fail',
          label: "An objective of the last quest drawn fails",
          run: set(() => {
            const objective = open(drawn().at(-1));
            if (objective) settle(objective, 'failed');
          }),
        },
        {
          id: 'complete',
          label: 'The first quest is completed',
          run: set(() => {
            const quest = drawn()[0];
            if (!quest) return;
            quest.completed = true;
            for (const objective of quest.objectives) if (objective.state === 'shown') settle(objective, 'done');
          }),
        },
        {
          id: 'newQuest',
          label: 'A new quest starts, and is tracked',
          run: set(() => {
            if (!data.arrival || arrived) return;
            arrived = true;
            quests.unshift({ ...data.arrival, tracked: true, objectives: data.arrival.objectives.map((one) => ({ state: 'shown', ...one, until: 0 })) });
          }),
        },
        {
          id: 'untrack',
          label: 'The player stops tracking the last quest drawn (in the Journal)',
          run: set(() => {
            const quest = drawn().at(-1);
            if (quest) quest.tracked = false;
          }),
        },
        {
          id: 'trackAll',
          label: 'The player tracks every quest in progress',
          run: set(() => quests.forEach((quest) => (quest.tracked = !quest.completed))),
        },
        {
          id: 'still',
          label: 'The player stands still for four seconds: neither moving nor turning the camera',
          run: set(() => (quiet = !engaged)),
        },
        { id: 'moves', label: 'The player takes a step (or turns the camera)', run: set(() => (quiet = false)) },
        { id: 'trackerDim', label: 'Quest tracker opacity set to 25%', run: set(() => (trackerOpacity = 25)) },
        { id: 'trackerFull', label: 'Quest tracker opacity set to 100%', run: set(() => (trackerOpacity = 100)) },
        {
          id: 'engage',
          label: 'The player is ready for a fight: in combat, sneaking, or a weapon or spell out',
          run: set(() => {
            engaged = true;
            quiet = false;
          }),
        },
        { id: 'disengage', label: 'The fight is over and the weapon put away', run: set(() => (engaged = false)) },
        { id: 'menuOpens', label: 'A menu opens: the HUD enters "TweenMode"', run: () => hudMode('TweenMode', true) },
        { id: 'menuCloses', label: 'The menu closes: the HUD leaves "TweenMode"', run: () => hudMode('TweenMode', false) },
        { id: 'dialogue', label: 'Dialogue starts: the HUD enters "DialogueMode"', run: () => hudMode('DialogueMode', true) },
        { id: 'dialogueEnds', label: 'Dialogue ends: the HUD leaves "DialogueMode"', run: () => hudMode('DialogueMode', false) },
        { id: 'hudOff', label: 'The game stops drawing its HUD (the "tm" command)', run: set(() => (visible = false)) },
        { id: 'hudOn', label: 'The game draws its HUD again', run: set(() => (visible = true)) },
      ],
    };
  },
};
