// The plugin's side of the nameplates (src/surfaces/nameplates/Nameplates.cpp and Plates.h), for the harness.
// Once a frame the plugin places a plate over every actor that has one and, when anything has changed, sends
// them all on 'plates' as JSON, in the order of the actors' ids, 12 at most. The view is shown while there is
// a plate, and hidden while there is none, the HUD is off, the HUD is in a mode the game draws no meters in
// (a menu, dialogue, the map), or a menu pauses the game. The page sends nothing.
//
// Who has a plate: an actor that is alive and loaded, within 4000 units of the player, and hostile to the
// player, or in combat, or under the crosshair. They are chosen again about seven times a second, and at
// once when the crosshair moves to someone else. A plate is left out while its point is behind the camera or
// off the screen, and while the game says the player cannot see the actor. The game is asked that about two
// actors a frame, in turn: an actor not asked about yet has no plate, and one seen before loses it after two
// misses in a row. Whoever the crosshair is on is never asked about.
//
// The scenario's data:
//   actors     everyone near the player, as the game has them:
//                id, name, level, health, healthMax
//                hostile (to the player), combat (in combat), teammate (one of the player's own)
//                dead, unloaded
//                distance    from the player and the camera, in the game's units
//                screen      [x, y]: where the camera puts the point over the actor's head, as the game's
//                            function gives it: shares of the view, x from the left edge, y from the BOTTOM
//                behind      the point is behind the camera
//                hidden      something is in the way: the game says the player cannot see the actor
//                sway        how it moves, about where it stands: { x, y, distance, period, phase }, the
//                            first three how far each way, period in seconds, phase 0 to 1
//                wall        it passes behind something: { from, to, period }, hidden from..to of each period
//   aimed      the id of the actor the crosshair is on
//   settings   the "nameplates" section of Lodestar.json: { walls } (default true)
//   hud        { visible, mode }: whether the game draws its HUD, and the HUD mode in force (default "All")
//   paused     true starts with a menu pausing the game
//   moveFor    seconds the actors with a sway or a wall move for, from the start (default 0: a still world)
//   changed    the settings the 'setting' event changes
const kMostTracked = 32; // actors followed from one choosing to the next
const kMostPlates = 12; // plates drawn at once
const kReach = 4000;
const kFarFrom = 2000; // farther than this a plate is the bar alone
const kFullSizeAt = 700;
const kSmallest = 0.6;
const kLargest = 1.15;
const kPastSide = 0.08;
const kPastFoot = 0.08;
const kMissesToHide = 2;
const kAskedAFrame = 2; // actors the game is asked about each frame
const kFrame = 1 / 60; // a frame of the stand-in, in seconds
const kChooseEvery = 9; // frames between two choosings: 150 ms

// The HUD modes in which the game draws its own meters and compass. No mode known counts as one of them.
const kShown = ['', 'All', 'StealthMode', 'Favor', 'Swimming', 'HorseMode', 'WarHorseMode'];

const rounded = (value, places) => Math.round(value * 10 ** places) / 10 ** places + 0;
const clamp = (value, least, most) => Math.min(Math.max(value, least), most);

export default {
  title: 'Nameplates',
  page: 'nameplates',
  kind: 'hud',

  start(data, game) {
    const actors = (data.actors ?? []).map((actor) => ({ ...actor, screen: [...(actor.screen ?? [0.5, 0.5])] }));
    const entered = ['All']; // the HUD modes entered and not left: the last is in force
    if (data.hud?.mode && data.hud.mode !== 'All') entered.push(data.hud.mode);
    let visible = data.hud?.visible !== false;
    let paused = data.paused === true;
    let walls = true;
    let aimed = data.aimed ?? 0;
    let specialOn = false;
    let specialColor = '';
    let specialFlashSeq = 0;
    let aimedAtChoosing = -1;
    let tracked = []; // the actors followed, with what is read once at a choosing
    const sight = new Map(); // id: { asked, misses }
    let turn = 0;
    let sinceChoosing = kChooseEvery;
    let moving = Math.round((data.moveFor ?? 0) / kFrame); // frames of movement left
    let clock = 0; // seconds the world has moved for
    let sent = ''; // what the page has now
    let drawn = []; // the ids of the plates in it

    function setWalls(settings) {
      walls = settings?.walls !== false;
    }

    // One of the game's HUD mode messages (HudModes::Note): show true enters the mode, false leaves it.
    function hudMode(mode, show) {
      const at = entered.indexOf(mode);
      if (at >= 0) entered.splice(at, 1);
      if (show) entered.push(mode);
    }

    // Where an actor is now: its place and distance with its sway, and whether a wall is in the way.
    function now(actor) {
      const sway = actor.sway;
      const swing = sway ? Math.sin(2 * Math.PI * (clock / (sway.period || 1) + (sway.phase ?? 0))) : 0;
      const wall = actor.wall;
      const behindWall = wall ? clock % wall.period >= wall.from && clock % wall.period < wall.to : false;
      return {
        x: actor.screen[0] + (sway?.x ?? 0) * swing,
        y: actor.screen[1] + (sway?.y ?? 0) * swing,
        distance: Math.max(1, (actor.distance ?? 0) + (sway?.distance ?? 0) * swing),
        hidden: actor.hidden === true || behindWall,
      };
    }

    // Wanted() and Choose(): enemies only appear once in combat with the player;
    // non-hostile actors (friends/passive animals) appear in combat or when aimed at.
    function choose() {
      const wanted = actors.filter((actor) => {
        const isAimed = actor.id === aimed;
        if (actor.dead || actor.unloaded || now(actor).distance > kReach) return false;
        if (actor.hostile) return !!actor.combat;
        return !!actor.combat || isAimed;
      });
      wanted.sort((a, b) => (a.id === aimed) !== (b.id === aimed) ? (a.id === aimed ? -1 : 1) : now(a).distance - now(b).distance);
      tracked = wanted.slice(0, kMostTracked).map((actor) => ({
        actor,
        id: actor.id,
        tone: actor.teammate ? 'friend' : actor.hostile ? 'foe' : actor.passiveAnimal ? 'passive' : 'friend',
        name: actor.name ?? '',
        level: actor.level ?? 0,
        aimed: actor.id === aimed,
      }));
      for (const id of sight.keys()) if (!tracked.some((who) => who.id === id)) sight.delete(id);
    }

    // Place(): from what the camera gives to where the plate is drawn, or nothing when it is not on the screen.
    function place(at, behind, isAimed) {
      const y = 1 - at.y;
      if (behind || at.x < -kPastSide || at.x > 1 + kPastSide || y < 0 || y > 1 + kPastFoot) return null;
      const scale = clamp(Math.cbrt(kFullSizeAt / at.distance), kSmallest, kLargest);
      return { x: at.x, y, scale, far: !isAimed && at.distance > kFarFrom };
    }

    const shows = (id) => (sight.get(id)?.misses ?? kMissesToHide) < kMissesToHide;
    function note(id, seen) {
      const answer = sight.get(id) ?? { asked: 0, misses: kMissesToHide };
      answer.asked = ++turn;
      answer.misses = seen ? 0 : Math.min(answer.misses + 1, kMissesToHide);
      sight.set(id, answer);
    }

    function down() {
      drawn = [];
      if (sent) {
        sent = '';
        game.hide('plates');
      }
    }

    // Update(): one frame.
    function update() {
      if (paused || !visible || !kShown.includes(entered.at(-1) ?? '')) return down();

      if (aimed !== aimedAtChoosing || ++sinceChoosing >= kChooseEvery) {
        aimedAtChoosing = aimed;
        sinceChoosing = 0;
        choose();
      }
      if (!tracked.length) return down();

      let rows = [];
      for (const who of tracked) {
        if (who.actor.dead || who.actor.unloaded) continue;
        const at = now(who.actor);
        const spot = place(at, who.actor.behind === true, who.aimed);
        if (!spot) continue;
        const most = who.actor.healthMax ?? 100;
        const health = most > 0 ? clamp((who.actor.health ?? most) / most, 0, 1) : 0;
        rows.push({ who, id: who.id, distance: at.distance, aimed: who.aimed, spot, health, hidden: at.hidden });
      }

      if (walls) {
        const unsure = [];
        for (const row of rows) {
          if (row.aimed) note(row.id, true);
          else unsure.push(row);
        }
        // Due(): those never asked about first, then those asked about longest ago.
        const due = [...unsure].sort((a, b) => (sight.get(a.id)?.asked ?? 0) - (sight.get(b.id)?.asked ?? 0)).slice(0, kAskedAFrame);
        for (const row of due) note(row.id, !row.hidden);
        rows = rows.filter((row) => shows(row.id));
      }

      // Keep(): the aimed one and the nearest, then in the order of the ids.
      if (rows.length > kMostPlates) {
        rows.sort((a, b) => (a.aimed !== b.aimed ? (a.aimed ? -1 : 1) : a.distance - b.distance));
        rows.length = kMostPlates;
      }
      rows.sort((a, b) => a.id - b.id);
      if (!rows.length) return down();
      drawn = rows.map((row) => row.id);

      // The keys in the order the plugin's JSON has them: by the alphabet.
      const message = JSON.stringify(
        rows.map((row) => ({
          ...(row.aimed ? { a: 1 } : {}),
          ...(row.spot.far ? { f: 1 } : {}),
          h: rounded(row.health, 3),
          i: row.id,
          ...(row.spot.far ? {} : { l: row.who.level, n: row.who.name }),
          s: rounded(row.spot.scale, 3),
          ...(specialOn && specialColor ? { sc: specialColor } : {}),
          ...(specialOn && specialFlashSeq > 0 ? { sf: specialFlashSeq } : {}),
          ...(specialOn ? { sp: row.aimed ? 0.72 : 0.35 } : {}),
          t: row.who.tone,
          x: rounded(row.spot.x, 4),
          y: rounded(row.spot.y, 4),
        })),
      );
      if (message !== sent) {
        game.show('plates', message);
        sent = message;
      }
    }

    // One frame of the game: the world moves on if it is moving, and the plates are placed.
    function frame() {
      if (moving > 0 && !paused) {
        moving--;
        clock += kFrame;
      }
      update();
    }

    const foes = () => actors.filter((actor) => actor.hostile && !actor.dead && !actor.unloaded);
    const theAimed = () => actors.find((actor) => actor.id === aimed && !actor.dead);

    return {
      ready() {
        setWalls(data.settings);
        const loop = () => {
          frame();
          requestAnimationFrame(loop);
        };
        loop();
      },

      // Each event changes the game; the plates follow at the next frame.
      events: [
        {
          id: 'aimNext',
          label: 'The crosshair moves on to the next actor',
          run() {
            const living = actors.filter((actor) => !actor.dead && !actor.unloaded);
            const at = living.findIndex((actor) => actor.id === aimed);
            aimed = living[(at + 1) % Math.max(living.length, 1)]?.id ?? 0;
          },
        },
        { id: 'aimNone', label: 'The crosshair is on nobody', run: () => (aimed = 0) },
        {
          id: 'hit',
          label: 'The one aimed at (or the nearest enemy) is hit for a fifth of their health',
          run() {
            const target = theAimed() ?? foes().sort((a, b) => a.distance - b.distance)[0];
            if (target) target.health = Math.max(0, (target.health ?? target.healthMax ?? 100) - (target.healthMax ?? 100) / 5);
          },
        },
        {
          id: 'kill',
          label: 'The one aimed at (or the nearest enemy) dies',
          run() {
            const target = theAimed() ?? foes().sort((a, b) => a.distance - b.distance)[0];
            if (target) Object.assign(target, { dead: true, health: 0 });
          },
        },
        {
          id: 'wall',
          label: 'The nearest enemy with a plate, not aimed at, steps behind a wall',
          run() {
            const target = foes()
              .filter((actor) => actor.id !== aimed && drawn.includes(actor.id))
              .sort((a, b) => a.distance - b.distance)[0];
            if (target) target.hidden = true;
          },
        },
        { id: 'clear', label: 'Everyone steps out into view', run: () => actors.forEach((actor) => (actor.hidden = false)) },
        { id: 'turn', label: 'The camera turns: everything moves a tenth of the screen to the left', run: () => actors.forEach((actor) => (actor.screen[0] -= 0.1)) },
        { id: 'move', label: 'The world moves for ten seconds', run: () => (moving += Math.round(10 / kFrame)) },
        { id: 'still', label: 'The world stands still', run: () => (moving = 0) },
        {
          id: 'frames',
          label: 'Sixty frames pass at once',
          run() {
            for (let i = 0; i < 60; i++) frame();
          },
        },
        { id: 'pause', label: 'A menu pauses the game', run: () => (paused = true) },
        { id: 'resume', label: 'The game goes on', run: () => (paused = false) },
        { id: 'menuOpens', label: 'A menu opens: the HUD enters "TweenMode"', run: () => hudMode('TweenMode', true) },
        { id: 'menuCloses', label: 'The menu closes: the HUD leaves "TweenMode"', run: () => hudMode('TweenMode', false) },
        { id: 'dialogue', label: 'Dialogue starts: the HUD enters "DialogueMode"', run: () => hudMode('DialogueMode', true) },
        { id: 'dialogueEnds', label: 'Dialogue ends: the HUD leaves "DialogueMode"', run: () => hudMode('DialogueMode', false) },
        { id: 'hudOff', label: 'The game stops drawing its HUD (the "tm" command)', run: () => (visible = false) },
        { id: 'hudOn', label: 'The game draws its HUD again', run: () => (visible = true) },
        { id: 'setting', label: 'The player changes "Hide behind walls"', run: () => setWalls({ walls, ...data.changed }) },
        { id: 'specialBuild', label: 'TrueHUD special bar fills on visible nameplates', run: () => (specialOn = true) },
        { id: 'specialColor', label: 'TrueHUD overrides nameplate special bar color to #ff3300', run: () => ((specialOn = true), (specialColor = '#ff3300')) },
        { id: 'specialFlash', label: 'TrueHUD flashes nameplate special bars', run: () => ((specialOn = true), specialFlashSeq++) },
      ],
    };
  },
};
