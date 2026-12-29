// The plugin's side of the compass (src/surfaces/compass/Compass.cpp and Marks.h), for the harness.
// The game tells its own HUD movie where the player faces, which markers lie where and how far the shout has
// come back. The plugin reads those calls and, once a frame, sends the page the whole of it on 'compass' as
// JSON when it differs from what the page has. The view is shown with it, and hidden when the game would
// draw no compass: the HUD is off, the HUD is in a mode without one (a menu, the map), or the game shows no
// compass and the shout is back. The page sends nothing.
// The scenario's data:
//   frames     the frame numbers the movie keeps for the special kinds of marker: { quest, questDoor,
//              playerSet, enemy, locations, undiscovered }. A place is locations (or undiscovered) plus its
//              map marker type
//   angle      what SetCompassAngle is called with: { player, compass, show }, in degrees. Left out: the
//              game never calls it (another mod draws the compass)
//   markers    what the game leaves in the movie's CompassTargetDataA, here in rows of four:
//              [heading, alpha 0 to 100, frame, scale]
//   shout      what SetShoutMeterPercent was last called with, 0 to 100 (default 100: the shout is back)
//   gauge      true: the shout's cooldown gauge (the HUD's "shout" part) is on, so the compass is told the voice is
//              back and draws no line of its own (Marks.h LeaveVoice). In the game it is on by default; here it
//              is off unless a scenario says so, since most of these are about the compass's own line
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   arrival    the marker the 'foe' event adds
//   details    what the plugin's hooks learned of each marker, in the same order as markers:
//              [{ id, name, objective, distance, rise }], distance and rise in game units, id the reference's
//              form ID. Left out: no hooks (another runtime), so no marker is faced
//   arrivalDetail  the detail of the arrival
//   settings   the Compass section: { details, height, questLabel, undiscovered, foes, inside, clock }
//   clock      optional Split Wings header: { gameTime, date, season, realTime, night }
//   still      true starts with the player standing still (core/Stillness.h): the message says still
//   engaged    true starts with the player ready for a fight (in combat, sneaking, a weapon or spell out),
//              which keeps the compass up however still the player stands
import { layoutHeard } from './shared/layout.js';

const kWide = 840; // the view's size in units of a 1080-line screen
const kTall = 168;
const kMost = 64; // markers sent at most
const kPatience = 600; // frames with the HUD up and no word of the compass before the log says so
const kTurn = 1.5; // degrees the camera may sway and the player still stand still (Stillness::kTurn)

// The marker faced (Marks.h Facing): nearest the middle within kFaceStart, kept to kFaceKeep, shown after
// kFaceDelay seconds, and taken over by one nearer by more than kTakeOver.
const kFaceStart = 10;
const kFaceKeep = 35;
const kFaceDelay = 0.07;
const kTakeOver = 1;
const kFeetPerUnit = 0.046875; // 128 units are 6 ft
const kRiseFrom = 30; // feet either way before the height is sent

// The settings' defaults (Marks.h SettingDefaults).
const kSettings = { details: true, height: true, questLabel: 'objective', undiscovered: 'shown', foes: true, inside: true, clock: true, markerDistances: 'quest', units: 'feet' };

// The HUD modes in which the game's movie shows its compass and shout meter. No mode known counts as one.
const kShown = ['', 'All', 'Favor', 'Swimming', 'HorseMode', 'WarHorseMode', 'DialogueMode', 'StealthMode'];

// Place(): the view in pixels of a screen, at its top and in its middle.
function place(wide, tall) {
  const w = Math.min(Math.floor((kWide * tall) / 1080), wide);
  return { anchor: 'topLeft', x: Math.floor((wide - w) / 2), y: 0, w, h: Math.floor((kTall * tall) / 1080) };
}

// Tenths(): an angle to a tenth of a degree, within 0 to 360.
function tenths(degrees) {
  if (!Number.isFinite(degrees)) return 0;
  let whole = (Math.sign(degrees) * Math.round(Math.abs(degrees) * 10)) % 3600; // halves away from nought, as std::round
  if (whole < 0) whole += 3600;
  return whole / 10 + 0;
}

// Part(): the game's 0 to 100 as a part of one, in steps of `step` hundredths.
function part(percent, step) {
  if (!Number.isFinite(percent)) return 0;
  return (Math.round(Math.min(Math.max(percent, 0), 100) / step) * step) / 100;
}

// Classify(): what a marker drawn with this frame is.
function classify(frames, frame) {
  if (!(frame > 0)) return { kind: 'other' };
  if (frame === frames.quest) return { kind: 'quest' };
  if (frame === frames.questDoor) return { kind: 'door' };
  if (frame === frames.playerSet) return { kind: 'player' };
  if (frame === frames.enemy) return { kind: 'foe' };
  const found = frames.locations > 0 && frame >= frames.locations;
  const unfound = frames.undiscovered > 0 && frame >= frames.undiscovered;
  if (unfound && (!found || frames.undiscovered > frames.locations)) return { kind: 'undiscovered', type: frame - frames.undiscovered };
  if (found) return { kind: 'place', type: frame - frames.locations };
  return { kind: 'other' };
}

// Feet(): a distance in game units as feet, to 5 under a thousand and to 10 from a thousand.
function feet(units) {
  const whole = Math.max(units * kFeetPerUnit, 0);
  return whole < 1000 ? Math.round(whole / 5) * 5 : Math.round(whole / 10) * 10;
}

// Rise(): a height in game units as feet to 5, or undefined under 30 ft either way.
function rise(units) {
  const whole = units * kFeetPerUnit;
  if (!(Math.abs(whole) >= kRiseFrom)) return undefined;
  return Math.sign(whole) * Math.round(Math.abs(whole) / 5) * 5;
}

// Read(): what the game told its movie as what the page draws. Each marker is paired with its detail by
// order when the two counts agree (the hidden _id and _detail, taken off before sending); the settings hide
// foes and undiscovered places after pairing.
function read(told, settings) {
  const reading = { heading: tenths(told.compass), strip: told.show, shout: part(told.shout, 1), flash: told.flashes, marks: [] };
  if (!told.show) return reading;
  const paired = told.details.length === told.marks.length;
  for (const [at, [heading, alpha, frame]] of told.marks.entries()) {
    if (reading.marks.length === kMost) break;
    const drawn = part(alpha, 5);
    if (!(drawn > 0)) continue;
    const mark = { bearing: tenths(heading - told.player + told.compass), alpha: drawn, ...classify(told.frames, Math.trunc(frame)) };
    if (mark.kind === 'foe' && !settings.foes) continue;
    if (mark.kind === 'undiscovered' && settings.undiscovered === 'hidden') continue;
    if (mark.kind === 'undiscovered' && settings.undiscovered === 'unknown') mark.unknown = true;
    if (paired && told.details[at]?.id) {
      mark._id = told.details[at].id;
      mark._detail = at;
    }
    if (paired && Number.isFinite(told.details[at]?.distance)) {
      const isQuest = mark.kind === 'quest' || mark.kind === 'door';
      const wantsDist =
        (settings.markerDistances === 'quest' && isQuest) ||
        (settings.markerDistances === 'all' && mark.kind !== 'foe');
      if (wantsDist) mark.feet = feet(told.details[at].distance);
    }
    reading.marks.push(mark);
  }
  if (settings.units === 'meters') reading.units = 'meters';
  return reading;
}

// How far a bearing is from the strip's middle, in degrees, the short way.
const off = (bearing, heading) => Math.abs(((((bearing - heading) % 360) + 540) % 360) - 180);

// Facing::Update(): the index in reading.marks of the marker faced, or -1. state: { faced, pending, since }.
// Of marks sharing an id the one nearer the middle counts; a frame whose marks the hooks could not pair keeps
// what was faced; the one waiting its moment keeps waiting while within kTakeOver of the nearest.
function face(state, reading, seconds) {
  const named = reading.marks.map((mark, at) => ({ at, id: mark._id, off: off(mark.bearing, reading.heading) })).filter((mark) => mark.id);
  const nearestOf = (list) => list.reduce((best, mark) => (!best || mark.off < best.off ? mark : best), undefined);
  if (!named.length && reading.marks.length) return -1;
  let faced = nearestOf(named.filter((mark) => mark.id === state.faced));
  const waiting = nearestOf(named.filter((mark) => mark.id === state.pending));
  const nearest = nearestOf(named);
  if (!faced || faced.off > kFaceKeep) {
    state.faced = 0;
    faced = undefined;
  }
  const candidate = waiting && nearest && waiting.off <= nearest.off + kTakeOver ? waiting : nearest;
  const takes = candidate && candidate.off <= kFaceStart && candidate.id !== state.faced && (!faced || candidate.off < faced.off - kTakeOver);
  if (!takes) {
    state.pending = 0;
  } else {
    state.since = state.pending === candidate.id ? state.since + seconds : seconds;
    state.pending = candidate.id;
    if (state.since >= kFaceDelay - 1e-9) {
      state.faced = candidate.id;
      state.pending = 0;
      faced = candidate;
    }
  }
  return faced ? faced.at : -1;
}

// Describe(): what the label says of the marker faced, or undefined.
function describe(reading, at, told, settings) {
  const detail = told.details[reading.marks[at]._detail];
  if (!Number.isFinite(detail.distance) || !Number.isFinite(detail.rise ?? 0)) return undefined;
  const focus = { mark: at };
  const kind = reading.marks[at].kind;
  if (kind === 'quest' || kind === 'door') {
    const first = settings.questLabel === 'target' ? detail.name : detail.objective;
    const name = first || (settings.questLabel === 'target' ? detail.objective : detail.name);
    if (name) focus.name = name;
  } else if (kind !== 'undiscovered' && detail.kind !== 'undiscovered' && detail.name) {
    focus.name = detail.name;
  }
  focus.feet = feet(detail.distance);
  const up = settings.height ? rise(detail.rise ?? 0) : undefined;
  if (up !== undefined) focus.rise = up;
  return focus;
}

export default {
  title: 'Compass',
  page: 'compass',
  kind: 'hud',
  // Compass.cpp: not the whole screen. Worked out once from the screen's size, as the plugin does.
  view: place(window.innerWidth, window.innerHeight),

  start(data, game) {
    const frames = { quest: 0, questDoor: 0, playerSet: 0, enemy: 0, locations: 0, undiscovered: 0, ...data.frames };
    let gauge = data.gauge === true; // the shout cooldown gauge is on (Shout::On)
    const told = {
      player: data.angle?.player ?? 0,
      compass: data.angle?.compass ?? 0,
      show: data.angle?.show !== false,
      shout: typeof data.shout === 'number' ? data.shout : 100,
      flashes: 0,
      frames,
      marks: [],
      // Left empty without hooks: no marker is paired, so none is faced.
      details: [],
    };
    // Only whole markers, of four numbers, are read, and each keeps its detail.
    (data.markers ?? []).forEach((marker, at) => {
      if (marker.length < 4 || !marker.every((value) => typeof value === 'number')) return;
      told.marks.push(marker);
      if (data.details) told.details.push(data.details[at] ?? {});
    });
    const settings = { ...kSettings, ...data.settings };
    const facing = { faced: 0, pending: 0, since: 0 };
    let arrived = !!data.angle; // SetCompassAngle has been called
    const entered = ['All']; // the HUD modes entered and not left: the last is in force
    if (data.hud?.mode && data.hud.mode !== 'All') entered.push(data.hud.mode);
    let visible = data.hud?.visible !== false;
    let sent = ''; // what the page has now
    let shown = false;
    let veiled = false;
    let waited = 0;
    let spinning = 0;
    // Stillness::Watch, as the harness has it: the 'still' event stands for the hold of quiet seconds. A turn
    // past kTurn from where the stillness began, or being ready for a fight, ends it.
    let engaged = data.engaged === true;
    let quiet = data.still === true && !engaged;
    let drift = 0; // degrees turned since the stillness began

    // Tick::OnFrame: once for each frame of the game, which here takes no time unless seconds says so.
    function frame(seconds = 0) {
      const up = visible && kShown.includes(entered.at(-1) ?? '');
      if (!arrived) {
        if (up && waited >= 0 && ++waited === kPatience) {
          waited = -1;
          game.note(`log: the game has not called SetCompassAngle in ${kPatience} frames with its HUD up: another mod draws the compass, and Lodestar's stays empty`);
        }
        return;
      }
      if (!veiled) {
        veiled = true;
        game.note("the game's own compass and shout meter are made clear (CompassShoutMeterHolder), from the next HUD message on");
      }
      const now = read(told, settings);
      if (gauge) Object.assign(now, { shout: 1, flash: 0 });
      if (quiet && !engaged) now.still = true; // sent only while it holds
      const at = face(facing, now, seconds);
      const focus = at >= 0 && settings.details ? describe(now, at, told, settings) : undefined;
      if (focus) now.focus = focus;
      if (settings.clock && now.strip && data.clock) now.clock = data.clock;
      for (const mark of now.marks) {
        delete mark._id;
        delete mark._detail;
      }
      if (!up || !(now.strip || now.shout < 1)) {
        if (shown) {
          shown = false;
          game.hide('compass');
        }
        return;
      }
      const message = JSON.stringify(now);
      if (!shown || message !== sent) {
        game.show('compass', message);
        sent = message;
        shown = true;
      }
    }

    // One of the game's HUD mode messages (HudModes::Note): show true enters the mode, false leaves it.
    function hudMode(mode, show) {
      const at = entered.indexOf(mode);
      if (at >= 0) entered.splice(at, 1);
      if (show) entered.push(mode);
      frame();
    }

    // The player turns: both of the game's angles move together.
    function turn(degrees) {
      drift += degrees;
      if (Math.abs(drift) > kTurn) quiet = false;
      told.player = (((told.player + degrees) % 360) + 360) % 360;
      told.compass = (((told.compass + degrees) % 360) + 360) % 360;
      frame();
    }

    const set = (change) => () => {
      change();
      frame();
    };

    // Each event is followed by a frame at once, where the plugin sends at the game's next frame.
    return {
      // The room the page's parts take, which Core keeps (docs/contracts/widgets.md).
      onSend(channel, text) {
        if (channel === 'layout') layoutHeard(game, 'compass', text);
      },

      // The page is up: a frame, and a moment so a marker in the middle is faced.
      ready() {
        frame();
        frame(0.1);
      },

      events: [
        { id: 'right', label: 'The player turns 15 degrees to the right', run: () => turn(15) },
        { id: 'left', label: 'The player turns 15 degrees to the left', run: () => turn(-15) },
        { id: 'step', label: 'The player turns 2 degrees to the right', run: () => turn(2) },
        { id: 'tremble', label: 'The angle moves by less than a twentieth of a degree', run: () => turn(0.04) },
        {
          id: 'spin',
          label: 'The player turns steadily, a degree a frame (again to stop)',
          run() {
            if (spinning) {
              cancelAnimationFrame(spinning);
              spinning = 0;
              return;
            }
            const next = () => {
              turn(1);
              spinning = requestAnimationFrame(next);
            };
            spinning = requestAnimationFrame(next);
          },
        },
        {
          id: 'still',
          label: 'The player stands still for four seconds: neither moving nor turning the camera',
          run: set(() => {
            quiet = !engaged;
            drift = 0;
          }),
        },
        { id: 'moves', label: 'The player takes a step (or turns the camera)', run: set(() => (quiet = false)) },
        {
          id: 'engage',
          label: 'The player is ready for a fight: in combat, sneaking, or a weapon or spell out',
          run: set(() => {
            engaged = true;
            quiet = false;
          }),
        },
        { id: 'disengage', label: 'The fight is over and the weapon put away', run: set(() => (engaged = false)) },
        { id: 'moment', label: 'A moment passes (a tenth of a second)', run: () => frame(0.1) },
        {
          id: 'foe',
          label: 'An enemy comes into view',
          run: set(() => {
            if (!data.arrival) return;
            told.marks.push(data.arrival);
            if (data.details) told.details.push(data.arrivalDetail ?? {});
          }),
        },
        {
          id: 'foesGone',
          label: 'Every enemy is dead or lost',
          run: set(() => {
            const kept = told.marks.map((marker, at) => ({ marker, detail: told.details[at] })).filter(({ marker }) => marker[2] !== frames.enemy);
            told.marks = kept.map(({ marker }) => marker);
            if (data.details) told.details = kept.map(({ detail }) => detail);
          }),
        },
        { id: 'shouts', label: 'The player shouts: the meter drops to nothing', run: set(() => (told.shout = 0)) },
        { id: 'recovers', label: 'The shout comes back by a quarter', run: set(() => (told.shout = Math.min(told.shout + 25, 100))) },
        { id: 'gaugeOn', label: "The player switches the HUD's shout cooldown gauge on: the compass draws no line", run: set(() => (gauge = true)) },
        { id: 'gaugeOff', label: "The player switches the shout cooldown gauge off: the compass's line is back", run: set(() => (gauge = false)) },
        { id: 'tooSoon', label: 'The player calls on a shout that is not back (FlashShoutMeter)', run: set(() => told.flashes++) },
        { id: 'compassOff', label: 'The game stops showing its compass (abShowCompass false)', run: set(() => (told.show = false)) },
        { id: 'compassOn', label: 'The game shows its compass again', run: set(() => (told.show = true)) },
        {
          id: 'calls',
          label: 'The game starts calling SetCompassAngle',
          run: set(() => {
            arrived = true;
          }),
        },
        {
          id: 'tenSeconds',
          label: 'Ten seconds of frames pass',
          run() {
            for (let i = 0; i < kPatience; i++) frame();
          },
        },
        { id: 'menuOpens', label: 'A menu opens: the HUD enters "TweenMode"', run: () => hudMode('TweenMode', true) },
        { id: 'menuCloses', label: 'The menu closes: the HUD leaves "TweenMode"', run: () => hudMode('TweenMode', false) },
        { id: 'dialogue', label: 'Dialogue starts: the HUD enters "DialogueMode"', run: () => hudMode('DialogueMode', true) },
        { id: 'dialogueEnds', label: 'Dialogue ends: the HUD leaves "DialogueMode"', run: () => hudMode('DialogueMode', false) },
        { id: 'hudOff', label: 'The game stops drawing its HUD (the "tm" command)', run: set(() => (visible = false)) },
        { id: 'hudOn', label: 'The game draws its HUD again', run: set(() => (visible = true)) },
        { id: 'distQuest', label: 'Marker distances: quest markers', run: set(() => (settings.markerDistances = 'quest')) },
        { id: 'distAll', label: 'Marker distances: all markers', run: set(() => (settings.markerDistances = 'all')) },
        { id: 'distOff', label: 'Marker distances: only when facing', run: set(() => (settings.markerDistances = 'off')) },
        { id: 'unitsMeters', label: 'Distance units: meters', run: set(() => (settings.units = 'meters')) },
        { id: 'unitsFeet', label: 'Distance units: feet', run: set(() => (settings.units = 'feet')) },
      ],
    };
  },
};
