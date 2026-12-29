<script>
  // The compass along the top of the HUD: a strip of the horizon between two gold lines, turning as the player
  // turns, with the lodestar's mark at its middle.
  //   heading   the way the player faces, in degrees: 0 north, 90 east
  //   marks     [{ bearing, art, kind, alpha }] what lies that way. art is a painted icon (Art.svelte); kind
  //             'quest' lights it and draws it larger, and keeps it at the nearer end of the strip while it
  //             lies outside what the strip shows; kind 'foe' draws a red stone and no icon; kind
  //             'undiscovered' draws the icon faint, with no light behind it. alpha, 0 to 1, is how strongly
  //             it is drawn (1 when left out): the game's own fade for what is far off
  //   shout     how far the voice has come back, 0 to 1. At 1 the line under the strip is gone.
  //   flash     a number that changes each time the player calls on a voice that is not back: the line
  //             blinks. 0 never blinks
  //             focused marks the one the player faces; unknown draws an undiscovered place as "?"
  //   label     what is said under the strip of the focused mark, or null: { name, far, rise, climb }. name
  //             may be empty; far is the distance as written ("1,240 ft"); rise 'up' or 'down' with climb the
  //             height as written, both left out when the height is not worth saying
  //   strip     false draws the voice alone, for a game that shows no compass
  //   clock     optional Split Wings header above the strip: { gameTime, date, season, realTime, night }
  //   width     the strip's width in full screen units (--uf): it keeps its length at any UI scale, and what is
  //             on it (letters, ticks, icons, its height) goes with the rest (--u)
  //   span      how many degrees it shows
  // Everything on the strip is placed by transform, so a turn lays nothing out again, and nothing that follows
  // the heading has a transition: it stands where the heading puts it in the same frame.
  import { fade } from 'svelte/transition';
  import Art from './Art.svelte';
  import { artBase } from '../paths.js';

  let { heading = 0, marks = [], label = null, units = 'feet', shout = 1, flash = 0, strip = true, clock = null, width = 760, span = 180 } = $props();

  const seasonLabels = { winter: 'Winter', spring: 'Spring', summer: 'Summer', autumn: 'Autumn' };
  const seasonKey = $derived(clock?.season && seasonLabels[clock.season] ? clock.season : 'winter');
  const gameClock = $derived.by(() => {
    const raw = String(clock?.gameTime ?? '').trim();
    const at = raw.lastIndexOf(' ');
    return at > 0 ? { main: raw.slice(0, at), suffix: raw.slice(at + 1) } : { main: raw, suffix: '' };
  });

  const letters = { 0: 'N', 90: 'E', 180: 'S', 270: 'W' };
  const ticks = Array.from({ length: 24 }, (_, at) => at * 15);

  // How near an end of the strip a quest's mark is held, as a part of half the strip.
  const hold = 0.9;

  // Where a bearing stands: units from the strip's middle, and how far it has faded towards an end. The way
  // round is always the short one, so a turn through north moves everything a little and nothing across.
  // held: it never fades, and stays at the nearer end while it lies beyond it.
  function place(bearing, held = false) {
    const off = ((((bearing - heading) % 360) + 540) % 360) - 180;
    const far = Math.abs(off) / (span / 2);
    if (held) return { x: (far > hold ? Math.sign(off) * hold * 0.5 : off / span) * width, show: true, fade: 1 };
    return { x: (off / span) * width, show: far < 1, fade: far < 0.68 ? 1 : (1 - far) / 0.32 };
  }

  const drawnTicks = $derived(ticks.map((bearing) => ({ bearing, ...place(bearing) })).filter((tick) => tick.show));
  const drawnMarks = $derived.by(() => {
    const seen = new Map();
    return marks
      .map((mark) => {
        let key = mark.key;
        if (!key) {
          const base = mark.id ? `id:${mark.id}` : `${mark.kind ?? ''}:${mark.art ?? ''}`;
          const count = (seen.get(base) ?? 0) + 1;
          seen.set(base, count);
          key = count === 1 ? base : `${base}#${count}`;
        }
        return { ...mark, key, ...place(mark.bearing, mark.kind === 'quest') };
      })
      .filter((mark) => mark.show);
  });

  // The label stands under the faced mark, as wide as it may be and still lie within the strip's ends.
  const focused = $derived(label ? drawnMarks.find((mark) => mark.focused) : undefined);
  const room = $derived(focused ? Math.max(width - 2 * Math.abs(focused.x), 0) : 0);

  // Format a strip marker's compact distance readout in feet or meters (without relying on Ultralight's Intl).
  function distLabel(feet) {
    if (units === 'meters') {
      const raw = Math.abs(feet) * 0.3048;
      const rounded = raw < 10 ? Math.round(raw) : raw < 1000 ? Math.round(raw / 5) * 5 : Math.round(raw / 10) * 10;
      return `${String(rounded).replace(/\B(?=(\d{3})+(?!\d))/g, ',')} m`;
    }
    return `${String(Math.round(Math.abs(feet))).replace(/\B(?=(\d{3})+(?!\d))/g, ',')} ft`;
  }

  // Decide which strip markers show their compact distance readout without overlapping each other or the
  // faced marker's label. Quest markers take priority over regular location markers.
  const shownDist = $derived.by(() => {
    const taken = [];
    if (focused) taken.push({ x: focused.x, pad: 44 });
    const priority = [...drawnMarks]
      .filter((m) => typeof m.feet === 'number' && !m.focused && m.kind !== 'foe')
      .sort((a, b) => (b.kind === 'quest' ? 1 : 0) - (a.kind === 'quest' ? 1 : 0) || Math.abs(a.x) - Math.abs(b.x));
    const keep = new Set();
    for (const mark of priority) {
      if (taken.some((slot) => Math.abs(mark.x - slot.x) < slot.pad)) continue;
      keep.add(mark.key);
      taken.push({ x: mark.x, pad: 46 });
    }
    return keep;
  });
</script>

<div class="compass" style:width="calc(var(--uf) * {width})">
  {#if strip && clock}
    <div class="wings" data-season={seasonKey}>
      <div class="wing left">
        <span class="season">
          <svg class="glyph" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.45" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            {#if seasonKey === 'winter'}
              <path d="M8 1.5v13M2.4 4.75l11.2 6.5M13.6 4.75l-11.2 6.5M6.3 3.1L8 4.4l1.7-1.3M6.3 12.9L8 11.6l1.7 1.3" />
            {:else if seasonKey === 'spring'}
              <path d="M8 14V7.5" /><path d="M8 9C4.5 9 3 6.5 3 3.5c3 0 5 1.5 5 5.5z" /><path d="M8 7.5c3.2 0 5-2 5-4.8-2.8 0-5 1.4-5 4.8z" />
            {:else if seasonKey === 'summer'}
              <circle cx="8" cy="8" r="3" /><path d="M8 1.5v2M8 12.5v2M1.5 8h2M12.5 8h2M3.4 3.4l1.4 1.4M11.2 11.2l1.4 1.4M12.6 3.4l-1.4 1.4M4.8 11.2l-1.4 1.4" />
            {:else}
              <path d="M13 3C8 3 4 6.2 3.5 12.5c6.3-.5 9.5-4.5 9.5-9.5z" /><path d="M3 13l5.5-5.5" />
            {/if}
          </svg>
          <span>{seasonLabels[seasonKey]}</span>
        </span>
        <span class="dot" aria-hidden="true"></span>
        <span class="date">{clock.date}</span>
      </div>
      <div class="fulcrum" aria-hidden="true"></div>
      <div class="wing right">
        <span class="game-time" class:night={!!clock.night}>
          <svg class="sky" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            {#if clock.night}
              <path d="M11.8 10.6A4.8 4.8 0 0 1 6.4 3.4a4.8 4.8 0 1 0 5.4 7.2z" /><circle cx="12.3" cy="4.1" r="1.15" fill="currentColor" stroke="none" />
            {:else}
              <circle cx="8" cy="8" r="2.7" /><path d="M8 2v1.6M8 12.4V14M2 8h1.6M12.4 8H14M3.8 3.8l1.1 1.1M11.1 11.1l1.1 1.1M12.2 3.8l-1.1 1.1M4.9 11.1l-1.1 1.1" />
            {/if}
          </svg>
          <span class="digits">{gameClock.main}{#if gameClock.suffix}<span class="ampm">{gameClock.suffix}</span>{/if}</span>
        </span>
        {#if clock.realTime}
          <span class="vrule" aria-hidden="true"></span>
          <span class="real-time"><span class="rl">RL</span>{clock.realTime}</span>
        {/if}
      </div>
    </div>
  {/if}
  <div class="strip">
    {#if strip}
      <div class="band"></div>
      {#each drawnTicks as tick (tick.bearing)}
        <span class="at" style:transform="translateX(calc(var(--uf) * {tick.x}))" style:opacity={tick.fade}>
          {#if letters[tick.bearing]}
            <span
              class="letter"
              class:north={tick.bearing === 0}
              style:background-image="url('{artBase()}icons/compass-{letters[tick.bearing].toLowerCase()}.png')"
            >{letters[tick.bearing]}</span>
          {:else}
            <span class="tick" class:long={tick.bearing % 45 === 0}></span>
          {/if}
        </span>
      {/each}
      {#each drawnMarks as mark (mark.key)}
        <span class="at" class:is-quest={mark.kind === 'quest'} style:transform="translateX(calc(var(--uf) * {mark.x}))" style:opacity={mark.fade * (mark.alpha ?? 1)}>
          {#if mark.kind === 'foe'}
            <span class="foe"></span>
          {:else if mark.unknown}
            <span class="unknown">?</span>
          {:else if mark.kind === 'undiscovered'}
            <span class="unfound"><Art name={mark.art} size={30} /></span>
          {:else if mark.kind === 'quest'}
            <span class="quest-mark">
              <span class="quest-pip" aria-hidden="true"></span>
              <span class="quest-halo" aria-hidden="true"></span>
              <Art name={mark.art} size={42} glow lit />
            </span>
          {:else}
            <Art name={mark.art} size={30} glow />
          {/if}
          {#if shownDist.has(mark.key)}
            <span class="mark-dist" class:quest={mark.kind === 'quest'}>{distLabel(mark.feet)}</span>
          {/if}
        </span>
      {/each}
      <span class="needle"></span>
      <span class="needle foot"></span>
      {#if focused}
        <div
          class="label"
          style:transform="translateX(calc(var(--uf) * {focused.x})) translateX(-50%)"
          style:max-width="calc(var(--uf) * {room})"
          transition:fade={{ duration: 340 }}
        >
          {#if label.name}<span class="name">{label.name}</span>{/if}
          <span class="far">
            {label.far}
            {#if label.rise}<span class="rise" data-rise={label.rise}><span class="arrow"></span>{label.climb}</span>{/if}
          </span>
        </div>
      {/if}
    {/if}
    <!-- Made anew at each flash, so its blink starts again. -->
    {#key flash}
      <div class="voice" class:back={shout >= 1} class:flash={flash !== 0}>
        <span style:transform="scaleX({Math.min(1, Math.max(0, shout))})"></span>
      </div>
    {/key}
  </div>
</div>

<style>
  .compass {
    position: relative;
  }

  .strip {
    position: relative;
    height: calc(var(--u) * 44);
  }

  /* Split Wings: season and Tamrielic date on the left, in-game and real-world clocks on the right,
     separated cleanly over the glowing center Lodestar needle. */
  .wings {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 26);
    margin-bottom: calc(var(--u) * 6);
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .96), 0 0 calc(var(--u) * 9) rgba(var(--ls-shadow-rgb), .78);
    background: linear-gradient(
      90deg,
      rgba(var(--ls-shadow-rgb), 0) 4%,
      rgba(var(--ls-shadow-rgb), .38) 26%,
      rgba(var(--ls-shadow-rgb), .40) 74%,
      rgba(var(--ls-shadow-rgb), 0) 96%
    );
    user-select: none;
  }

  .wing {
    flex: 1 1 0;
    min-width: 0;
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 9);
    white-space: nowrap;
  }

  .wing.left {
    justify-content: flex-end;
    padding-right: calc(var(--u) * 4);
  }

  .wing.right {
    justify-content: flex-start;
    padding-left: calc(var(--u) * 4);
  }

  .fulcrum {
    flex: none;
    width: calc(var(--u) * 26);
  }

  .season {
    display: inline-flex;
    align-items: center;
    gap: calc(var(--u) * 6);
    font-size: calc(var(--u) * 12.5);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
  }

  .wings[data-season='winter'] .season { color: #a6d8ff; }
  .wings[data-season='spring'] .season { color: #92e4b5; }
  .wings[data-season='summer'] .season { color: #f4ce84; }
  .wings[data-season='autumn'] .season { color: #eb9a67; }

  .glyph {
    width: calc(var(--u) * 15);
    height: calc(var(--u) * 15);
    flex: none;
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    transform: rotate(45deg);
    background: rgba(var(--ls-gold-rgb), .65);
  }

  .date {
    font-size: calc(var(--u) * 13.5);
    font-weight: 500;
    letter-spacing: .04em;
    color: var(--ls-ink-2);
  }

  .game-time {
    display: inline-flex;
    align-items: center;
    gap: calc(var(--u) * 6);
    color: var(--ls-ink);
  }

  .sky {
    width: calc(var(--u) * 16);
    height: calc(var(--u) * 16);
    flex: none;
    color: #f6e1b2;
  }

  .game-time.night .sky {
    color: var(--ls-ice);
  }

  .digits {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 16);
    font-weight: 600;
    letter-spacing: .04em;
    font-variant-numeric: tabular-nums;
    line-height: 1;
  }

  .ampm {
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .1em;
    color: var(--ls-ink-2);
    margin-left: calc(var(--u) * 3);
  }

  .vrule {
    flex: none;
    width: 1px;
    height: calc(var(--u) * 13);
    background: rgba(var(--ls-gold-rgb), .4);
  }

  .real-time {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    font-weight: 500;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink-2);
    opacity: .84;
  }

  .rl {
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 10.5);
    font-weight: 600;
    letter-spacing: .14em;
    text-transform: uppercase;
    opacity: .75;
    margin-right: calc(var(--u) * 5);
  }

  /* A gold line above and below, fading out at both ends, and a shade between them so the strip reads over snow. */
  .band {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .9) 24%, #f2f6fb 50%, rgba(var(--ls-gold-rgb), .9) 76%, rgba(var(--ls-gold-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .9) 24%, #f2f6fb 50%, rgba(var(--ls-gold-rgb), .9) 76%, rgba(var(--ls-gold-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-shadow-rgb), 0), rgba(var(--ls-shadow-rgb), .5) 24%, rgba(var(--ls-shadow-rgb), .5) 76%, rgba(var(--ls-shadow-rgb), 0));
  }

  /* A point on the strip: no width of its own, so what it holds is centred on the bearing. */
  .at {
    position: absolute;
    top: 0;
    left: 50%;
    display: flex;
    align-items: center;
    justify-content: center;
    width: 0;
    height: 100%;
  }

  .letter {
    display: block;
    flex: none;
    width: calc(var(--u) * 26);
    height: calc(var(--u) * 26);
    font-size: calc(var(--u) * 19);
    font-weight: 500;
    line-height: calc(var(--u) * 26);
    text-align: center;
    color: transparent;
    text-shadow: none;
    background-position: center;
    background-repeat: no-repeat;
    background-size: contain;
    user-select: none;
  }

  .letter.north {
    width: calc(var(--u) * 32);
    height: calc(var(--u) * 32);
    font-size: calc(var(--u) * 23);
    line-height: calc(var(--u) * 32);
    filter: drop-shadow(0 0 calc(var(--u) * 6) rgba(var(--ls-gold-rgb), .55));
  }

  .tick {
    flex: none;
    align-self: flex-end;
    width: 1px;
    height: calc(var(--u) * 7);
    margin-bottom: 1px;
    background: rgba(255, 255, 255, .5);
  }

  .tick.long {
    height: calc(var(--u) * 12);
    background: rgba(var(--ls-gold-rgb), .9);
  }

  /* A place not yet found: its icon, faint and unlit. */
  .unfound {
    flex: none;
    opacity: .6;
  }

  /* Quest markers: distinct gold beacon halo, dark contrast plate, and a top diamond pip so active quests
     stand out immediately on a crowded compass strip. */
  .at.is-quest {
    z-index: 3;
  }

  .quest-mark {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
  }

  .quest-halo {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 54);
    height: calc(var(--u) * 54);
    margin: calc(var(--u) * -27) 0 0 calc(var(--u) * -27);
    border-radius: 50%;
    background: radial-gradient(
      circle closest-side,
      rgba(var(--ls-shadow-rgb), .82) 0%,
      rgba(var(--ls-gold-rgb), .82) 48%,
      rgba(var(--ls-gold-rgb), .28) 74%,
      rgba(var(--ls-gold-rgb), 0) 100%
    );
    pointer-events: none;
  }

  .quest-pip {
    position: absolute;
    top: calc(var(--u) * -4);
    left: 50%;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-left: calc(var(--u) * -3);
    background: linear-gradient(135deg, #fff8dc, rgb(var(--ls-gold-rgb)) 55%, #7a5812);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .95), 0 1px 2px rgba(var(--ls-shadow-rgb), .95);
    transform: rotate(45deg);
    pointer-events: none;
  }

  /* Compact distance readout directly beneath strip markers (when enabled). */
  .mark-dist {
    position: absolute;
    top: calc(100% + var(--u) * 4);
    left: 50%;
    transform: translateX(-50%);
    font-size: calc(var(--u) * 10.5);
    font-weight: 500;
    line-height: 1;
    white-space: nowrap;
    color: var(--ls-mute);
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .98), 0 0 calc(var(--u) * 6) rgba(var(--ls-shadow-rgb), .85);
    pointer-events: none;
  }

  .mark-dist.quest {
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    color: var(--ls-gold-ink);
  }

  /* A place not yet found, drawn as the setting asks: a "?" that says nothing of what it is. */
  .unknown {
    flex: none;
    font-size: calc(var(--u) * 20);
    font-weight: 500;
    line-height: 1;
    color: var(--ls-ink);
    opacity: .6;
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .9);
  }

  /* What the faced mark is and how far, under the shout's line: the name on one line, cut short with an
     ellipsis before it leaves the strip, and the distance under it in gold. */
  .label {
    position: absolute;
    top: calc(100% + var(--u) * 20);
    left: 50%;
    display: flex;
    flex-direction: column;
    align-items: center;
    width: max-content;
    white-space: nowrap;
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .95), 0 0 calc(var(--u) * 8) rgba(var(--ls-shadow-rgb), .7);
    pointer-events: none;
  }

  .label .name {
    display: block;
    max-width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    font-size: calc(var(--u) * 17);
    line-height: 1.2;
    color: var(--ls-ink);
  }

  .label .far {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 10);
    font-size: calc(var(--u) * 13);
    line-height: 1.3;
    color: rgb(var(--ls-gold-rgb));
  }

  .label .rise {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 4);
  }

  /* Up or down: a small triangle, drawn with borders rather than a glyph the game's font may not have. */
  .label .arrow {
    width: 0;
    height: 0;
    border-left: calc(var(--u) * 5) solid transparent;
    border-right: calc(var(--u) * 5) solid transparent;
  }

  .label [data-rise='up'] .arrow {
    border-bottom: calc(var(--u) * 7) solid currentColor;
  }

  .label [data-rise='down'] .arrow {
    border-top: calc(var(--u) * 7) solid currentColor;
  }

  /* Someone who means harm: a red stone. */
  .foe {
    flex: none;
    width: calc(var(--u) * 9);
    height: calc(var(--u) * 9);
    background: linear-gradient(135deg, #ffd0d0, rgb(var(--ls-stone-ruby-rgb)) 45%, #6d1118);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-stone-ruby-rgb), .95), 0 1px 2px rgba(var(--ls-shadow-rgb), .9);
    transform: rotate(45deg);
  }

  /* The lodestar's mark on the upper line, where the player is facing, and a gold stud on the lower. */
  .needle {
    position: absolute;
    top: calc(var(--u) * -5);
    left: 50%;
    width: calc(var(--u) * 10);
    height: calc(var(--u) * 10);
    margin-left: calc(var(--u) * -5);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), .95), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .9);
    transform: rotate(45deg);
  }

  .needle.foot {
    top: auto;
    bottom: calc(var(--u) * -3);
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-left: calc(var(--u) * -3);
    background: linear-gradient(135deg, #f2f6fb, #a4b0bf 45%, #4a5563);
    box-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .85);
  }

  /* The voice coming back: a line under the strip that grows out from the middle, and goes when it is whole.
     Its length is the strip's kind of length (--uf); its thickness and its place under the strip are not. */
  .voice {
    position: absolute;
    bottom: calc(var(--u) * -11);
    left: 50%;
    width: calc(var(--uf) * 260);
    height: calc(var(--u) * 3);
    margin-left: calc(var(--uf) * -130);
    background: rgba(var(--ls-shadow-rgb), .55);
    transition: opacity var(--ls-t3) ease;
  }

  .voice.back {
    opacity: 0;
  }

  /* Called on before it is back: the line blinks twice. */
  .voice.flash {
    animation: compass-flash var(--ls-t3) ease 2;
  }

  @keyframes compass-flash {
    50% { opacity: .2; }
  }

  .voice span {
    display: block;
    height: 100%;
    background: linear-gradient(90deg, rgb(var(--ls-stone-turquoise-rgb)), #d8fffa 50%, rgb(var(--ls-stone-turquoise-rgb)));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-stone-turquoise-rgb), .9);
    transition: transform var(--ls-t2) linear;
  }
</style>
