<script>
  // The HUD in play: the player's bars, the crosshair, the activation prompt, the target's bar and the
  // followers' frame. Each is a part with a surface of its own in the plugin (src/surfaces/hud) and a channel
  // of its own here: 'vitals', 'crosshair', 'rollover' (the prompt's: Magelight would hand a channel named
  // 'prompt' to the browser's own window.prompt, and never to the page), 'target', 'party' (the frame's,
  // docs/contracts/hud.md). The plugin sends a part's whole state as JSON whenever it has changed,
  // and an empty text when the part has nothing to draw or is switched off. A part is absent until its first
  // message. The page keeps no state of the game and sends nothing but Core's 'ready'.
  // The layout is the foundation sheet's HUD (web/packages/harness/src/Foundation.svelte).
  import { onMount, tick } from 'svelte';
  import { bridge, connectCore, keyLabel, sendLayout, shiftOf } from '@lodestar/ui';
  import Art from '@lodestar/ui/Art.svelte';
  import Crosshair from '@lodestar/ui/Crosshair.svelte';
  import Prompt from '@lodestar/ui/Prompt.svelte';
  import Target from '@lodestar/ui/Target.svelte';
  import TargetLock from '@lodestar/ui/TargetLock.svelte';
  import { portraitUrl } from '@lodestar/ui/paths';
  import { onUnit, scale as currentScale } from '@lodestar/ui/unit';
  import FollowerFrame from './follower/FollowerFrame.svelte';
  import PlayerFrame from './player/PlayerFrame.svelte';
  import ShoutGauge from './shout/ShoutGauge.svelte';
  import OxygenBar from './oxygen/OxygenBar.svelte';
  import CastingBar from './casting/CastingBar.svelte';
  import CarryWeightPill from './carry/CarryWeightPill.svelte';

  // The bars: { value, max, up }, and a hand's charge { value, max, art, up }. One that the plugin stops sending
  // keeps its last numbers while it fades.
  let bars = $state({ health: null, magicka: null, stamina: null, special: null, left: null, right: null });
  let ammo = $state(null); // { name, count, up }
  let me = $state(null); // { name, file, level, xp, style }: the player's frame beside the bars
  let resting = $state(false); // the player stands still: the bars fade with the compass and crosshair
  let crosshair = $state(null); // { on, sneak, seen, word, still, opacity }
  let carryweight = $state(null); // { carried, max, ratio, warn, over, still }
  let targetlock = $state(null); // { id, x, y, s, t }: TDM target-lock reticle in screen shares
  let hudRoot = $state();
  let hudBox = $state({ w: 0, h: 0 });
  function measureHud() {
    hudBox.w = hudRoot?.clientWidth ?? 0;
    hudBox.h = hudRoot?.clientHeight ?? 0;
  }
  const px = (share, of) => Math.round(share * of * 10) / 10;
  // The prompt's window (Prompt.svelte's words over one plate of its own). shown is what it says now:
  // { id, verb, name, note, art, crime, stats, facts, keys, pad, device, opacity }; leaving, the words it said a moment
  // ago, fading out over the new ones while the plate grows or shrinks to them; up, false while the whole
  // window fades away with its last words, after which it is gone and comes in anew.
  let shown = $state.raw(null);
  let leaving = $state.raw([]);
  let up = $state(false);
  let win = $state(); // the window, sized by the words it says now
  let plate = $state(); // its plate, drawn apart so it can grow from one size to another
  let serial = 0;
  let goneTimer = 0;
  let reshapeSeq = 0;
  const leaveTimers = new Map();
  let target = $state(null); // { name, tone, art, level, value, max }

  function clearLeaveTimers() {
    for (const timer of leaveTimers.values()) clearTimeout(timer);
    leaveTimers.clear();
  }

  const part = (raw) => (raw ? JSON.parse(raw) : null);

  bridge.onRaw('vitals', (raw) => {
    const now = part(raw) ?? {};
    for (const name of Object.keys(bars)) {
      const bar = now[name];
      if (bar && bar.max > 0) {
        bars[name] = {
          value: bar.value,
          max: bar.max,
          art: bar.art || 'enchantment',
          color: bar.color || '',
          trail: bar.trail || '',
          bg: bar.bg || '',
          flashColor: bar.flashColor || '',
          flash: typeof bar.flash === 'number' ? bar.flash : 0,
          flashLong: !!bar.flashLong,
          up: true,
        };
      } else if (bars[name]) {
        bars[name].up = false;
      }
    }
    if (now.ammo) ammo = { name: now.ammo.name ?? '', count: now.ammo.count ?? '', up: true };
    else if (ammo) ammo.up = false;
    if (raw)
      me = {
        name: now.name ?? '',
        file: now.file ?? '',
        level: typeof now.level === 'number' && now.level > 0 ? now.level : 0,
        xp: typeof now.xp === 'number' && Number.isFinite(now.xp) ? Math.min(100, Math.max(0, now.xp)) : 0,
        style: now.style === 'chalkline' ? 'chalkline' : 'frost',
      };
    else me = null;
    resting = !!now.still;
  });

  // A charge as the share of it left, in whole percent: never 0 while any is left.
  const percent = (bar) => (bar.value <= 0 ? 0 : Math.max(1, Math.round((bar.value / bar.max) * 100)));
  bridge.onRaw('crosshair', (raw) => (crosshair = part(raw)));
  bridge.onRaw('carryweight', (raw) => (carryweight = part(raw)));
  bridge.onRaw('targetlock', (raw) => {
    if (raw && (!hudBox.w || !hudBox.h)) measureHud();
    targetlock = part(raw);
  });
  // How long each move of the window takes, in ms. Its CSS has the same times.
  const OUT_MS = 220; // the window leaving
  const SWAP_MS = 120; // the last words fading out as the new ones come
  const MOST_LEAVING = 2; // words still fading when more come: the oldest goes at once

  // The same thing, whatever else it now says of itself (a pile counted again, a lock picked, the key that
  // comes as the player walks up): the words change in place. Anything else is a new face.
  const same = (a, b) => a.name === b.name && a.art === b.art;

  bridge.onRaw('rollover', (raw) => {
    const now = part(raw);
    if (!now) {
      if (!shown || !up) return;
      reshapeSeq += 1;
      up = false;
      clearTimeout(goneTimer);
      goneTimer = setTimeout(() => {
        goneTimer = 0;
        clearLeaveTimers();
        shown = null;
        leaving = [];
      }, OUT_MS + 40);
      return;
    }
    clearTimeout(goneTimer);
    goneTimer = 0;
    // The plate as it is drawn now, mid-change or not: it grows or shrinks from there.
    const from = shown && plate ? plate.getBoundingClientRect() : null;
    up = true;
    if (!shown) {
      reshapeSeq += 1;
      shown = { ...now, id: ++serial };
      return;
    }
    const swap = !same(shown, now);
    if (!swap) shown = { ...now, id: shown.id, late: shown.late };
    else {
      const last = shown;
      const keep = Math.max(0, MOST_LEAVING - 1);
      const drop = leaving.length > keep ? leaving.slice(0, leaving.length - keep) : [];
      for (const face of drop) {
        const timer = leaveTimers.get(face.id);
        if (timer !== undefined) {
          clearTimeout(timer);
          leaveTimers.delete(face.id);
        }
      }
      leaving = [...leaving.slice(leaving.length - Math.min(leaving.length, keep)), last];
      const timer = setTimeout(() => {
        leaveTimers.delete(last.id);
        leaving = leaving.filter((face) => face.id !== last.id);
      }, SWAP_MS + 40);
      leaveTimers.set(last.id, timer);
      shown = { ...now, id: ++serial, late: true };
    }
    const seq = ++reshapeSeq;
    if (from) {
      tick().then(() => {
        if (seq !== reshapeSeq || !up || !(from.width > 0 && from.height > 0)) return;
        reshape(from, swap);
      });
    }
  });

  // The plate grows or shrinks from the size it was drawn at to the size of what the window says now: it is
  // set at once to the old size by a scale about its top middle, where the window is held below the crosshair,
  // and let go to its own. A transform, so nothing is laid out again while it moves. For another thing's words it
  // waits a moment, for the last words to be all but gone, so they are not left outside a plate that has
  // already shrunk.
  function reshape(from, swap) {
    if (!plate || !win) return;
    const width = win.offsetWidth;
    const height = win.offsetHeight;
    if (!width || !height || (Math.abs(from.width - width) < 0.5 && Math.abs(from.height - height) < 0.5)) return;
    plate.style.transition = 'none';
    plate.style.transform = `scale(${from.width / width}, ${from.height / height})`;
    void plate.offsetWidth;
    plate.style.transition = swap ? 'transform .3s cubic-bezier(.16, 1, .3, 1) .06s' : '';
    plate.style.transform = '';
  }
  bridge.onRaw('target', (raw) => (target = part(raw)));

  // The followers' frame: { members: [{ id, name, file, near, hp, mp, beast, raceId, talking }], still }, at
  // most four, the player never among them; hp and mp (shares) only for those near; talking on those who are
  // talking (in conversation with the player, or speaking a line of their own). Each follower is a unit frame
  // (FollowerFrame): their square portrait over their health and magicka, no name, its edge gold while they
  // talk. Its switch in the settings hides it: then nothing is sent.
  let party = $state.raw(null);
  bridge.onRaw('party', (raw) => (party = part(raw)));

  // Active follower slice (up to 20), effective style (Frost Aperture auto-switches to Chalkline above 6),
  // and Chalkline column split (1 column for 1..10, 2 compact columns of 10 for 11..20).
  const partyMembers = $derived((party?.members ?? []).slice(0, 20));
  const partyStyle = $derived(party?.style === 'chalkline' || partyMembers.length > 6 ? 'chalkline' : 'frost');
  const partyCols = $derived(
    partyStyle === 'chalkline' && partyMembers.length > 10
      ? [partyMembers.slice(0, 10), partyMembers.slice(10, 20)]
      : [partyMembers],
  );
  const partyCompact = $derived(partyCols.length > 1);

  // Where the follower column stands at the UI's scale s, in full units. Up to six Frost Aperture rows (64u
  // each, five 12u gaps = 444u) or up to two Chalkline columns of ten rows (370u tall, 360u wide), with 8
  // units of air above and below, anchored directly above the vitals' room (148u, 56 from the foot) and clear
  // of the notifications' room (3 lines of 96u from 56 down).
  const frameAt = (s) => {
    const top = 56 + 3 * 96 * s;
    const bottom = 1080 - 56 - 148 * s;
    const f = Math.max(0.25, Math.min(s, (bottom - top - 16) / 444));
    return { f, bottom };
  };
  let uiScale = $state(1);
  const frame = $derived(frameAt(uiScale));

  // The room each part takes at its largest, at the UI's scale (u) where it is drawn at it:
  //   Vitals     the player's frame (PlayerFrame): its portrait (100u), the room round the bars (12u each side),
  //              the bars (210 full units), 10u and their numbers (96u at most), and its edges; or, as a long
  //              name widens it, the longest name with the level after it (500u) and the rest (140u); the
  //              drawer under it never runs past it. Its height, 130u (the slab and the drawer's room), in the 148u it has
  //              had since the follower frame was set to clear it. 56 from the lower left corner.
  //   Target     the longest name (900u) over the 400-unit bar, 68u tall, 112 down in the middle.
  //   Crosshair  72u in the middle of the screen.
  //   Follower frame  four unit frames (78 across) and their gaps (frameAt), 8 units round, whoever follows
  //              now.
  //   Shout      the shout's cooldown (ShoutGauge): 30u of room, its seconds (46u), the bar (190u), 48u for
  //              the dragon, 30u past the slab's end, 72u tall, in the middle of the screen with its middle on
  //              the player's slab's (56 full units up, then 44u).
  // (The activation prompt is locked centered below the crosshair and is not part of Arrange HUD.)
  const layout = ({ wide, scale }) => {
    const u = (n) => n * scale;
    const vitals = { w: Math.max(210 + u(230), u(640)) + 3, h: u(148) };
    const target = { w: Math.max(u(900), 400), h: u(68) };
    const { f, bottom } = frameAt(scale);
    const shout = { w: u(344) + 2, h: u(72) };
    const castingBox = { w: u(300), h: u(42) };
    const oxygenBox = { w: u(300), h: u(42) };
    const carryBox = { w: u(146), h: u(40) };
    const colH = 444 * f + 16;
    return [
      { name: 'Vitals', x: 56, y: 1080 - 56 - vitals.h, ...vitals },
      { name: 'Target', x: (wide - target.w) / 2, y: 112, ...target },
      { name: 'Crosshair', x: wide / 2 - u(36), y: 540 - u(36), w: u(72), h: u(72) },
      { name: 'Follower frame', x: 48, y: bottom - colH, w: 360 * f + 16, h: colH },
      { name: 'Shout', x: (wide - shout.w) / 2, y: 1080 - 56 - u(44) - shout.h, ...shout },
      { name: 'Casting', x: (wide - castingBox.w) / 2, y: 1080 - 56 - u(128) - castingBox.h, ...castingBox },
      { name: 'Oxygen', x: (wide - oxygenBox.w) / 2, y: 1080 - 56 - u(184) - oxygenBox.h, ...oxygenBox },
      { name: 'Carry weight', x: wide - 56 - carryBox.w, y: 1080 - 56 - carryBox.h, ...carryBox },
    ];
  };

  // The shout's cooldown: { left, total, flash } while the player waits for their voice (left the seconds to
  // go, total those it began with, flash how many times the player called on it too soon), left 0 for a moment
  // once it is back, then nothing.
  let shout = $state(null);
  bridge.onRaw('shout', (raw) => (shout = part(raw)));

  // Underwater oxygen / breath meter: { part, left, max, low, wb, refilling }.
  let oxygen = $state(null);
  bridge.onRaw('oxygen', (raw) => (oxygen = part(raw)));

  // Casting progress bar (spells, 3-word shouts, bow draw): { kind, bars | words/segs/lit/ready }.
  let casting = $state(null);
  bridge.onRaw('casting', (raw) => (casting = part(raw)));

  onMount(() => {
    measureHud();
    window.addEventListener('resize', measureHud);
    connectCore();
    sendLayout(layout);
    uiScale = currentScale();
    const stopUnit = onUnit(() => (uiScale = currentScale()));
    return () => {
      reshapeSeq += 1;
      clearTimeout(goneTimer);
      goneTimer = 0;
      clearLeaveTimers();
      window.removeEventListener('resize', measureHud);
      stopUnit();
    };
  });
</script>

<div class="hud" bind:this={hudRoot}>
  {#if targetlock}
    <div
      class="lock-at"
      data-lock-id={targetlock.id}
      style:transform="translate({px(targetlock.x, hudBox.w)}px, {px(targetlock.y, hudBox.h)}px)"
    >
      {#key targetlock.id}
        <TargetLock tone={targetlock.t ?? 'foe'} scale={targetlock.s ?? 1} />
      {/key}
    </div>
  {/if}
  {#if target}
    <div class="foe" style:translate={shiftOf('Target')}>
      <Target
        name={target.name ?? ''}
        art={target.art ?? ''}
        tone={target.tone ?? 'foe'}
        value={target.max > 0 ? (target.value ?? null) : null}
        max={target.max > 0 ? target.max : 100}
        level={target.level > 0 ? target.level : 0}
        color={target.color ?? ''}
        trailColor={target.trail ?? ''}
        bgColor={target.bg ?? ''}
        flashColor={target.flashColor ?? ''}
        flash={target.flash ?? 0}
        flashLong={!!target.flashLong}
        special={target.special ?? null}
      />
    </div>
  {/if}

  {#if crosshair}
    <!-- still: the player has stood still for a few seconds (core/Stillness.h): the crosshair fades away, and
         comes back at the first step or turn. -->
    <div class="aim" class:resting={!!crosshair.still}><Crosshair on={!!crosshair.on} sneak={!!crosshair.sneak} seen={crosshair.seen ?? 0} word={crosshair.word ?? ''} opacity={crosshair.opacity ?? 70} /></div>
  {/if}

  <!-- What the crosshair is on, locked centered directly below the crosshair. It rises softly into place;
       a new thing's words settle in line by line over one plate that grows or shrinks to them while
       the last words fade; with nothing, it drifts slightly down as it fades and is gone. -->
  {#if shown}
    <div class="say" class:away={!up}>
      <div class="window" bind:this={win}>
        <div class="back" bind:this={plate}><Prompt part="plate" crime={!!shown.crime} opacity={shown.opacity ?? 30} /></div>
        {#each [...leaving, shown] as face (face.id)}
          <div class="face" class:now={face.id === shown.id} class:gone={face.id !== shown.id} class:late={face.late}>
            <Prompt
              part="words"
              verb={face.verb ?? ''}
              name={face.name ?? ''}
              note={face.note ?? ''}
              art={face.art ?? ''}
              crime={!!face.crime}
              stats={face.stats ?? []}
              facts={face.facts ?? []}
              lore={face.lore ?? ''}
              keys={(face.keys ?? []).map(keyLabel)}
              pad={face.pad ?? []}
              device={face.device ?? 'auto'}
              secondary={face.secondary ? { keys: (face.secondary.keys ?? []).map(keyLabel), label: face.secondary.label ?? '', crime: !!face.secondary.crime } : null}
            />
          </div>
        {/each}
      </div>
    </div>
  {/if}

  <!-- The followers, at the left edge between the notifications and the player's bars: a column of unit
       frames, each a square portrait over health and magicka. It fades with the bars while the player stands
       still. -->
  {#if partyMembers.length}
    <div
      class="frame"
      class:resting={!!party.still}
      class:chalk={partyStyle === 'chalkline'}
      style:translate={shiftOf('Follower frame')}
      style:--fu="calc(var(--uf) * {frame.f})"
      style:top="calc(var(--uf) * {frame.bottom - (444 * frame.f + 16)})"
      style:height="calc(var(--uf) * {444 * frame.f + 16})"
    >
      <div class="columns">
        {#each partyCols as col, c (c)}
          <div class="lines">
            {#each col as one (one.id)}
              <FollowerFrame
                style={partyStyle}
                compact={partyCompact}
                name={one.name ?? ''}
                src={portraitUrl(one.file ?? '')}
                near={!!one.near}
                hp={one.hp ?? 0}
                mp={one.mp ?? 0}
                beast={!!one.beast}
                talking={!!one.talking}
              />
            {/each}
          </div>
        {/each}
      </div>
    </div>
  {/if}

  <!-- The player, at the lower left: their frame (PlayerFrame), made as the followers' unit frames are:
       one slab of their stone and steel with the portrait, the name and level, and health, magicka and stamina with their numbers; under it a drawer with
       the weapons' charges and the arrows. The whole fades while the player stands still. -->
  <!-- The shout's cooldown, in the middle of the screen at the height of the player's frame (ShoutGauge). -->
  {#if shout}
    <div class="voice" style:translate={shiftOf('Shout')}>
      <ShoutGauge left={shout.left ?? 0} total={shout.total ?? 0} flash={shout.flash ?? 0} />
    </div>
  {/if}

  {#if casting}
    <div class="cast" style:translate={shiftOf('Casting')}>
      <CastingBar data={casting} />
    </div>
  {/if}

  {#if oxygen}
    <div class="breath" style:translate={shiftOf('Oxygen')}>
      <OxygenBar
        part={oxygen.part ?? 1}
        left={oxygen.left ?? 0}
        low={!!oxygen.low}
        wb={!!oxygen.wb}
        refilling={!!oxygen.refilling}
      />
    </div>
  {/if}

  {#if me}
    <div class="unit" class:resting style:translate={shiftOf('Vitals')}>
      <PlayerFrame {me} src={portraitUrl(me.file)} {bars} {ammo} {percent} />
    </div>
  {/if}

  {#if carryweight}
    <div class="carry-slot" style:translate={shiftOf('Carry weight')}>
      <CarryWeightPill
        carried={carryweight.carried ?? 0}
        max={carryweight.max ?? 0}
        ratio={carryweight.ratio ?? 0}
        warn={!!carryweight.warn}
        over={!!carryweight.over}
        still={!!carryweight.still}
      />
    </div>
  {/if}
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* The whole screen. Every length is in units of a 1080-line screen (shared/tokens.css): where a part
     stands and how far a bar reaches in full units (--uf), what is drawn there (type, icons, a bar's
     thickness, the room round them) at the UI's scale (--u). */
  .hud {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
  }

  /* Who is fought or aimed at: under where the compass is. */
  .foe {
    position: absolute;
    top: calc(var(--uf) * 112);
    left: 0;
    width: 100%;
    text-align: center;
  }

  .foe :global(.word) {
    max-width: calc(var(--u) * 900);
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }

  /* TDM target-lock reticle anchor: zero-size box moved by transform alone. */
  .lock-at {
    position: absolute;
    top: 0;
    left: 0;
    width: 0;
    height: 0;
    pointer-events: none;
  }

  /* The crosshair's middle on the screen's. */
  .aim {
    position: absolute;
    top: 50%;
    left: 50%;
    margin: calc(var(--u) * -36) 0 0 calc(var(--u) * -36);
    /* Back at once with a little spring: the first step or turn brings it out to its size. */
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-spring);
  }

  /* The player stands still: it shrinks a little as it fades, for a clear screen. */
  .aim.resting {
    opacity: 0;
    transform: scale(.7);
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }

  /* ---- What the crosshair is on: a window locked centered below the crosshair with a small gap beneath
     it, held by its top middle so that it grows symmetrically outward and downward. Everything in it moves
     by transform and opacity. ---- */
  .say {
    position: absolute;
    top: calc(50% + var(--u) * 56);
    left: 50%;
    transform: translateX(-50%);
    transition: opacity .26s ease-out, transform .32s var(--ls-ease-out);
  }

  /* Gone: it drifts slightly down as it fades (OUT_MS), and is then taken out. Back before that, it
     turns round from wherever it has got to. */
  .say.away {
    opacity: 0;
    transform: translate(-50%, calc(100vh / 1080 * 10));
    transition: opacity .22s ease, transform .22s cubic-bezier(.4, 0, 1, 1);
  }

  /* Come: it rises slightly into place below the crosshair as it fades in. */
  .window {
    position: relative;
    animation: say-in .38s var(--ls-ease-out) backwards;
  }

  /* The plate, under the words, the size of what is said now. When that changes, it is scaled from the old
     size to the new about the top middle where the window is held (reshape). */
  .back {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: 50% 0%;
    transition: transform .28s var(--ls-ease-out);
  }

  .face {
    position: relative;
    display: flex;
  }

  /* The last thing's words, where they were until they have faded (SWAP_MS): quickly, so that they are all
     but gone before the new words come into the same lines. */
  .face.gone {
    position: absolute;
    top: 0;
    left: 50%;
    transform: translateX(-50%);
    opacity: 0;
    transition: opacity .12s ease-out;
  }

  /* A new thing's words settle in line by line, the rule under the name drawing out from the left. A line
     that comes while the window stays (the key as the player walks up) settles in the same way. */
  .face :global(.what),
  .face :global(.stats),
  .face :global(.fact),
  .face :global(.act) {
    animation: say-line .3s var(--ls-ease-out) backwards;
  }

  .face :global(.what) {
    animation-delay: .03s;
  }

  .face :global(.line) {
    transform-origin: 0 50%;
    animation: say-rule .36s var(--ls-ease-out) .07s backwards;
  }

  .face :global(.stats) {
    animation-delay: .1s;
  }

  .face :global(.fact) {
    animation-delay: .12s;
  }

  .face :global(.fact:nth-child(2)) {
    animation-delay: .145s;
  }

  .face :global(.fact:nth-child(3)) {
    animation-delay: .17s;
  }

  .face :global(.fact:nth-child(n + 4)) {
    animation-delay: .195s;
  }

  .face :global(.act) {
    animation-delay: .21s;
  }

  /* Words that take the place of others (late) wait for those to fade. */
  .late :global(.what) {
    animation-delay: .08s;
  }

  .late :global(.line) {
    animation-delay: .11s;
  }

  .late :global(.stats) {
    animation-delay: .14s;
  }

  .late :global(.fact) {
    animation-delay: .16s;
  }

  .late :global(.fact:nth-child(2)) {
    animation-delay: .18s;
  }

  .late :global(.fact:nth-child(3)) {
    animation-delay: .2s;
  }

  .late :global(.fact:nth-child(n + 4)) {
    animation-delay: .22s;
  }

  .late :global(.act) {
    animation-delay: .24s;
  }

  @keyframes say-in {
    from {
      opacity: 0;
      transform: translateY(calc(100vh / 1080 * 12));
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  @keyframes say-line {
    from {
      opacity: 0;
      transform: translateY(calc(100vh / 1080 * 7));
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  @keyframes say-rule {
    from {
      opacity: 0;
      transform: scaleX(.25);
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  /* ---- The followers' frame: its rows anchored to the bottom of the four-slot column and growing upward
     as followers join (frameAt), its left edge the vitals'. Its unit, --fu, is the UI's until the column
     would outgrow that room. ---- */
  .frame {
    position: absolute;
    left: calc(var(--uf) * 56);
    display: flex;
    flex-direction: column;
    justify-content: flex-end;
    padding-top: calc(var(--uf) * 8);
    padding-bottom: calc(var(--uf) * 8);
    box-sizing: border-box;
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-out);
  }

  .columns {
    display: flex;
    align-items: flex-end;
    gap: calc(var(--fu) * 16);
  }

  /* The unit frames as one column: 12u apart in Frost Aperture, 10u apart in Chalkline. */
  .lines {
    display: flex;
    flex-direction: column;
    gap: calc(var(--fu) * 12);
  }

  .frame.chalk .lines {
    gap: calc(var(--fu) * 10);
  }

  /* The player stands still: it fades with the bars under it, drifting the same way. */
  .frame.resting {
    opacity: 0;
    transform: translateX(calc(var(--uf) * -10));
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }

  /* ---- The shout's cooldown: its middle on the screen's, and on the player's slab's (56 full units up, then
     the drawer's 30 and half the slab's 100 at the UI's scale and its edge's pixel, less half its own 72). ---- */
  .voice {
    position: absolute;
    bottom: calc(var(--uf) * 56 + var(--u) * 44 + 1px);
    left: 50%;
    transform: translateX(-50%);
  }

  .cast {
    position: absolute;
    bottom: calc(var(--uf) * 56 + var(--u) * 128);
    left: 50%;
    transform: translateX(-50%);
  }

  .breath {
    position: absolute;
    bottom: calc(var(--uf) * 56 + var(--u) * 184);
    left: 50%;
    transform: translateX(-50%);
  }

  .carry-slot {
    position: absolute;
    right: calc(var(--uf) * 56);
    bottom: calc(var(--uf) * 56);
  }

  /* ---- The player, at the lower left: their frame (PlayerFrame), its bars as long as they were drawn at
     full size (--uf), all else at the UI's scale (--u). ---- */
  .unit {
    position: absolute;
    bottom: calc(var(--uf) * 56);
    left: calc(var(--uf) * 56);
    display: flex;
    align-items: flex-start;
    text-shadow: var(--ls-text-shadow);
    /* Back at once, as the compass and crosshair come back. */
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-out);
  }

  /* A soft shade from the screen's corner behind the unit, so the numbers read over snow: it thins out to
     nothing upward and to the right, and runs off the screen's edges, so it has no edge anywhere. */
  .unit::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * -90);
    right: calc(var(--u) * -150);
    bottom: calc(var(--uf) * -56);
    left: calc(var(--uf) * -56);
    z-index: -1;
    background: radial-gradient(75% 85% at 28% 82%, rgba(var(--ls-shadow-rgb), .5), rgba(var(--ls-shadow-rgb), .36) 45%, rgba(var(--ls-shadow-rgb), .12) 75%, rgba(var(--ls-shadow-rgb), 0));
  }

  /* The player stands still: a slow fade as it drifts out towards its corner. */
  .unit.resting {
    opacity: 0;
    transform: translateX(calc(var(--uf) * -10));
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }
</style>
