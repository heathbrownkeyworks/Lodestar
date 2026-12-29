<script>
  // UIExtensions' wheel: eight places round a ring, where UIExtensions' movie put them (wheel.js): two arcs of
  // four, the top and the foot of the ring left open. Each place is a socket with the option's name beside it;
  // the hub in the middle says the highlighted option's name and its longer label, and a mark on the hub's rim
  // points at it. What the mod passed with the wheel (an actor, or a group of them) stands on a plate beside it,
  // with each one's health, magicka and stamina.
  //   menu       the plugin's { options, selected, form, serial } (docs/contracts/uiext.md)
  //   sent       the answer is on its way: nothing more is taken
  //   onfocus    (place): the highlight moved
  //   onanswer   (place): an enabled place was chosen; -1 when the player backed out
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Keys (wheel.js, step): up and down move along the arc the highlight is on; left and right cross to the
  // other arc at the same height. A stick pushed on a diagonal types both arrows, which move it a step each.
  // Accept chooses; cancel and Escape back out. The mouse points: the slice of the ring it is over, or a socket
  // or a name, highlights its place, and a click chooses it. A place that is not enabled is passed by.
  import { untrack } from 'svelte';
  import { pointerMoved } from '@lodestar/ui';
  import Art from '@lodestar/ui/Art.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import { angles, artFor, empty, inkOf, nearest, slicePath, slices, step, usable } from './wheel.js';

  let { menu, sent = false, onfocus, onanswer, hints = $bindable([]) } = $props();

  // The drawing, in screen units (--u) round the ring's middle.
  const RING = 250; // where the sockets stand
  const HUB = 162; // the hub's radius
  const RIM = 308; // the outer line
  const NAMES = 338; // where the names start, along each place's line
  const BAND = [HUB + 6, RIM + 18]; // the slices the mouse points with
  // Groups longer than this show their first ones and how many more.
  const MOST = 6;

  const options = $derived(menu.options ?? []);
  let at = $state(untrack(() => nearest(menu.options ?? [], menu.selected)));
  let serial = untrack(() => menu.serial);

  // The mod changed the wheel while it was up: the highlight stays while its place can still be chosen.
  $effect.pre(() => {
    const now = menu.serial;
    untrack(() => {
      if (now === serial) return;
      serial = now;
      if (!usable(options, at)) at = nearest(options, at >= 0 ? at : menu.selected);
    });
  });

  // Where the hub's mark points: turned the short way round from where it was.
  let turn = $state(untrack(() => (at >= 0 ? angles[at] : 0)));
  $effect(() => {
    if (at < 0) return;
    const was = untrack(() => turn);
    const by = ((((angles[at] - was) % 360) + 540) % 360) - 180;
    turn = was + by;
  });

  const round = (n) => Math.round(n * 100) / 100;
  const spot = (place, radius) => {
    const a = (angles[place] * Math.PI) / 180;
    return { x: round(Math.sin(a) * radius), y: round(-Math.cos(a) * radius) };
  };

  const places = $derived(
    angles.map((angle, place) => {
      const option = options[place] ?? {};
      const name = String(option.text ?? '').trim();
      const label = String(option.label ?? '').trim();
      return {
        place,
        left: place < 4,
        socket: spot(place, RING),
        name: spot(place, NAMES),
        text: name || label,
        label,
        art: artFor(option.icon),
        ink: option.enabled ? inkOf(option.textColor) : '',
        enabled: usable(options, place),
        empty: empty(option),
      };
    }),
  );

  const lit = $derived(at >= 0 ? places[at] : null);
  // The hub's words: the option's name, and its label when that says more.
  const says = $derived(lit ? { name: lit.text, more: lit.label && lit.label !== lit.text ? lit.label : '' } : null);

  const ticks = Array.from({ length: 48 }, (_, i) => {
    const a = (i * 7.5 * Math.PI) / 180;
    const from = RIM + (i % 6 ? 5 : 2);
    const to = RIM + 11;
    return { x1: round(Math.sin(a) * from), y1: round(-Math.cos(a) * from), x2: round(Math.sin(a) * to), y2: round(-Math.cos(a) * to) };
  });
  // The light on the highlighted place spans as much of the ring either side of it as the places are apart
  // (35 degrees), whatever room its slice has for the mouse.
  const SPAN = 17.5;
  const cuts = slices.map((slice) => {
    const angle = angles[slice.place];
    return { ...slice, d: slicePath(slice.from, slice.to, BAND[0], BAND[1]), glow: slicePath(angle - SPAN, angle + SPAN, HUB, RIM), lit: [angle - SPAN, angle + SPAN] };
  });
  const arcOf = (slice, r) => {
    const p = (deg) => {
      const a = (deg * Math.PI) / 180;
      return `${round(Math.sin(a) * r)} ${round(-Math.cos(a) * r)}`;
    };
    return `M${p(slice.lit[0] + 3)}A${r} ${r} 0 0 1 ${p(slice.lit[1] - 3)}`;
  };
  const litSlice = $derived(cuts.find((slice) => slice.place === at));

  function move(next) {
    if (sent || next === at || !usable(options, next)) return;
    at = next;
    onfocus?.(next);
  }

  function choose(place) {
    if (sent || !usable(options, place)) return;
    onanswer?.(place);
  }

  // The mouse on a slice, a socket or a name.
  function point(event, place) {
    if (pointerMoved(event)) move(place);
  }

  export function act(action, event) {
    if (action === 'up' || action === 'down' || action === 'left' || action === 'right') return move(step(options, at, action));
    if (event.repeat) return;
    if (action === 'accept') choose(at);
    else if (action === 'cancel' || action === 'back') onanswer?.(-1);
  }

  // ---- What the mod passed with the wheel ----

  const form = $derived(menu.form ?? null);
  const actors = $derived(form?.actors ?? []);
  const single = $derived(actors.length === 1);
  const percent = (part) => `${Math.round(Math.min(1, Math.max(0, Number(part) || 0)) * 100)}%`;
  const bars = [
    { key: 'health', label: 'Health' },
    { key: 'magicka', label: 'Magicka' },
    { key: 'stamina', label: 'Stamina' },
  ];

  $effect(() => {
    hints = [
      at >= 0 && { action: 'accept', label: 'Choose', onpick: () => choose(at) },
      { action: ['up', 'down', 'left', 'right'], label: 'Point' },
      { action: 'cancel', label: 'Back', onpick: () => onanswer?.(-1) },
    ].filter(Boolean);
  });
</script>

<div class="veil"></div>
<div class="stage">
  <div class="wheel" role="listbox" aria-label="Wheel">
    <svg class="ring" viewBox="-350 -350 700 700" aria-hidden="true">
      <defs>
        <!-- The light in the highlighted slice: strongest round the socket, gone at the hub and at the rim. -->
        <radialGradient id="uiext-glow" cx="0" cy="0" r={RIM} gradientUnits="userSpaceOnUse">
          <stop offset={round(HUB / RIM)} stop-color="#a9d4f5" stop-opacity="0" />
          <stop offset={round(RING / RIM)} stop-color="#a9d4f5" stop-opacity=".2" />
          <stop offset="1" stop-color="#a9d4f5" stop-opacity="0" />
        </radialGradient>
      </defs>
      <circle class="outer" r={RIM} />
      <circle class="track" r={RING} />
      <circle class="inner" r={HUB + 24} />
      {#each ticks as tick}<line class="tick" {...tick} />{/each}
      <!-- The open top and foot of the ring. -->
      <path class="stud" d="M0 {-RIM - 9}L7 {-RIM}L0 {-RIM + 9}L-7 {-RIM}Z" />
      <path class="stud" d="M0 {RIM - 9}L7 {RIM}L0 {RIM + 9}L-7 {RIM}Z" />
      {#if litSlice}
        <path class="glow" d={litSlice.glow} />
        <path class="arc" d={arcOf(litSlice, RIM)} />
      {/if}
      {#each cuts as slice (slice.place)}
        <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
        <path class="cut" d={slice.d} onmousemove={(event) => point(event, slice.place)} onclick={() => choose(slice.place)} />
      {/each}
    </svg>

    {#each places as p (p.place)}
      <!-- svelte-ignore a11y_click_events_have_key_events, a11y_interactive_supports_focus -->
      <div
        class="socket"
        class:lit={p.place === at}
        class:off={!p.enabled}
        class:bare={p.empty}
        role="option"
        aria-selected={p.place === at}
        aria-disabled={!p.enabled}
        aria-label={p.text}
        style:left="calc(50% + var(--u) * {p.socket.x})"
        style:top="calc(50% + var(--u) * {p.socket.y})"
        onmousemove={(event) => point(event, p.place)}
        onclick={() => choose(p.place)}
      >
        {#if p.art && !p.empty}<Art name={p.art} size={46} glow={p.place === at} lit={p.place === at} />{:else}<span class="mark"></span>{/if}
      </div>
      {#if !p.empty && p.text}
        <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
        <div
          class="name"
          class:left={p.left}
          class:lit={p.place === at}
          class:off={!p.enabled}
          style:left={p.left ? '' : `calc(50% + var(--u) * ${p.name.x})`}
          style:right={p.left ? `calc(50% + var(--u) * ${-p.name.x})` : ''}
          style:top="calc(50% + var(--u) * {p.name.y})"
          style:color={p.ink}
          onmousemove={(event) => point(event, p.place)}
          onclick={() => choose(p.place)}
        >
          {p.text}
        </div>
      {/if}
    {/each}

    <div class="hub">
      <div class="pointer" style:transform="rotate({turn}deg)" class:none={at < 0}><span></span></div>
      <div class="says">
        {#if says}
          {#key at}
            <div class="said">
              <div class="title">{says.name}</div>
              {#if says.more}<div class="more">{says.more}</div>{/if}
            </div>
          {/key}
        {:else}
          <div class="said">
            <Art name="lodestar" size={64} />
            <div class="more">Nothing here can be chosen.</div>
          </div>
        {/if}
      </div>
    </div>
  </div>

  {#if form}
    <div class="form">
      <Panel art={single ? 'person' : 'follower'} kicker={single ? '' : `${actors.length} ${actors.length === 1 ? 'member' : 'members'}`} title={form.name ?? ''}>
        {#if single}
          <div class="bars">
            {#each bars as bar}
              <Meter value={Number(actors[0][bar.key]) || 0} max={1} tone={bar.key} label={bar.label} text={percent(actors[0][bar.key])} />
            {/each}
          </div>
        {:else}
          <div class="group">
            {#each actors.slice(0, MOST) as actor}
              <div class="actor">
                <div class="who">{actor.name}</div>
                <div class="slim">
                  {#each bars as bar}<Meter value={Number(actor[bar.key]) || 0} max={1} tone={bar.key} slim />{/each}
                </div>
              </div>
            {/each}
            {#if actors.length > MOST}<div class="others">and {actors.length - MOST} more</div>{/if}
          </div>
        {/if}
      </Panel>
    </div>
  {/if}
</div>

<style>
  /* The world under the wheel, dimmed as under a dialog. */
  .veil {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: radial-gradient(ellipse at 50% 50%, rgba(4, 5, 7, .62), rgba(4, 5, 7, .86));
    animation: ls-fade var(--ls-t3) ease both;
  }

  .stage {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    padding-bottom: calc(var(--uf) * 40);
  }

  .wheel {
    position: relative;
    flex: none;
    width: calc(var(--u) * 1320);
    height: calc(var(--u) * 700);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
    transition: opacity var(--ls-t2) ease;
  }

  /* ---- The ring ---- */

  .ring {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 700);
    height: calc(var(--u) * 700);
    margin: calc(var(--u) * -350) 0 0 calc(var(--u) * -350);
    overflow: visible;
  }

  .outer {
    fill: none;
    stroke: rgba(255, 255, 255, .34);
    stroke-width: 1.2;
  }

  .inner {
    fill: none;
    stroke: rgba(255, 255, 255, .12);
    stroke-width: 1;
  }

  /* The line the sockets stand on. */
  .track {
    fill: none;
    stroke: rgba(255, 255, 255, .08);
    stroke-width: 1;
    stroke-dasharray: 2 6;
  }

  .tick {
    stroke: rgba(255, 255, 255, .22);
    stroke-width: 1;
  }

  .stud {
    fill: rgba(10, 12, 15, .9);
    stroke: rgba(255, 255, 255, .55);
    stroke-width: 1.2;
  }

  /* The highlighted place's slice: a breath of ice in it, and its stretch of the rim lit. */
  .glow {
    fill: url(#uiext-glow);
  }

  .arc {
    fill: none;
    stroke: #eef6fd;
    stroke-width: 2.4;
    stroke-linecap: round;
  }

  .cut {
    fill: rgba(0, 0, 0, 0);
    cursor: pointer;
  }

  /* ---- The places ---- */

  .socket {
    position: absolute;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 74);
    height: calc(var(--u) * 74);
    margin: calc(var(--u) * -37) 0 0 calc(var(--u) * -37);
    box-sizing: border-box;
    border: 1px solid rgba(255, 255, 255, .62);
    border-radius: 50%;
    background: radial-gradient(circle at 50% 38%, rgba(40, 48, 60, .96), rgba(9, 11, 14, .97) 70%);
    box-shadow: 0 0 0 calc(var(--u) * 4) rgba(8, 9, 11, .8), 0 0 0 calc(var(--u) * 5) rgba(255, 255, 255, .1), var(--ls-elevation);
    cursor: pointer;
    transition:
      transform var(--ls-t2) var(--ls-ease-out),
      border-color var(--ls-t2) ease,
      box-shadow var(--ls-t2) ease,
      opacity var(--ls-t2) ease;
  }

  .socket.lit {
    border-color: #ffffff;
    transform: scale(1.14);
    box-shadow: 0 0 0 calc(var(--u) * 4) rgba(8, 9, 11, .8), 0 0 0 calc(var(--u) * 5) rgba(169, 212, 245, .5), 0 0 calc(var(--u) * 30) rgba(169, 212, 245, .55), var(--ls-elevation);
  }

  /* A place that cannot be chosen now: a socket gone cold. */
  .socket.off {
    border-color: rgba(255, 255, 255, .22);
    cursor: default;
    opacity: .55;
  }

  .socket.bare {
    border-color: rgba(255, 255, 255, .2);
    border-style: dashed;
    opacity: .5;
  }

  /* A place with no picture: a small diamond, lit when highlighted. */
  .mark {
    width: calc(var(--u) * 11);
    height: calc(var(--u) * 11);
    border: 1px solid rgba(255, 255, 255, .8);
    background: rgba(169, 212, 245, .22);
    transform: rotate(45deg);
    transition: background-color var(--ls-t2) ease, box-shadow var(--ls-t2) ease;
  }

  .lit .mark {
    border-color: #ffffff;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 12) rgba(169, 212, 245, .9);
  }

  .off .mark {
    border-color: rgba(255, 255, 255, .35);
    background: none;
  }

  .bare .mark {
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    border-color: rgba(255, 255, 255, .3);
    background: none;
  }

  /* A name stands out from its socket along the place's line, away from the ring: to the left of the left arc's
     places, to the right of the right's. Two lines at most. */
  .name {
    position: absolute;
    max-width: calc(var(--u) * 290);
    transform: translateY(-50%);
    font-size: var(--ls-text-subhead);
    line-height: 1.2;
    color: var(--ls-ink-2);
    text-shadow: var(--ls-text-shadow);
    overflow-wrap: break-word;
    cursor: pointer;
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    transition: color var(--ls-t2) ease, opacity var(--ls-t2) ease;
  }

  .name.left {
    text-align: right;
  }

  .name.lit {
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 18) rgba(169, 212, 245, .6);
  }

  .name.off {
    color: var(--ls-faint);
    cursor: default;
    opacity: .75;
  }

  /* ---- The hub ---- */

  .hub {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 324);
    height: calc(var(--u) * 324);
    margin: calc(var(--u) * -162) 0 0 calc(var(--u) * -162);
    box-sizing: border-box;
    border: 1px solid rgba(255, 255, 255, .45);
    border-radius: 50%;
    background:
      radial-gradient(circle at 50% 0%, rgba(169, 212, 245, .16), rgba(169, 212, 245, 0) 58%),
      radial-gradient(circle at 50% 42%, rgba(24, 30, 39, .97), rgba(8, 10, 13, .97) 72%);
    box-shadow: 0 0 0 calc(var(--u) * 6) rgba(8, 9, 11, .85), 0 0 0 calc(var(--u) * 7) rgba(255, 255, 255, .16), var(--ls-elevation-high);
    pointer-events: none;
  }

  /* A second, fainter ring inside the hub's rim. */
  .hub::before {
    content: '';
    position: absolute;
    top: calc(var(--u) * 12);
    right: calc(var(--u) * 12);
    bottom: calc(var(--u) * 12);
    left: calc(var(--u) * 12);
    border: 1px solid rgba(255, 255, 255, .1);
    border-radius: 50%;
  }

  /* The mark on the hub's rim, turned to the highlighted place. */
  .pointer {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .pointer span {
    position: absolute;
    top: calc(var(--u) * -9);
    left: 50%;
    width: calc(var(--u) * 16);
    height: calc(var(--u) * 16);
    margin-left: calc(var(--u) * -8);
    border: 1px solid #ffffff;
    background: linear-gradient(135deg, #ffffff, #a9d4f5);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 14) rgba(169, 212, 245, .9);
  }

  .pointer.none {
    opacity: 0;
  }

  .says {
    position: absolute;
    top: calc(var(--u) * 38);
    right: calc(var(--u) * 34);
    bottom: calc(var(--u) * 38);
    left: calc(var(--u) * 34);
    display: flex;
    align-items: center;
    justify-content: center;
    text-align: center;
  }

  .said {
    display: flex;
    flex-direction: column;
    align-items: center;
    max-width: 100%;
    animation: ls-fade var(--ls-t2) ease both;
  }

  .title {
    max-width: 100%;
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
    overflow-wrap: break-word;
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 3;
  }

  .more {
    max-width: 100%;
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-small);
    line-height: 1.35;
    color: var(--ls-mute);
    overflow-wrap: break-word;
    display: -webkit-box;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 4;
  }

  /* ---- What the mod passed with it ---- */

  .form {
    flex: none;
    width: calc(var(--u) * 360);
    margin-left: calc(var(--u) * 8);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .bars {
    display: flex;
    flex-direction: column;
  }

  .bars :global(.meter) + :global(.meter) {
    margin-top: var(--ls-s4);
  }

  .actor + .actor {
    margin-top: var(--ls-s3);
    padding-top: var(--ls-s3);
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
  }

  .who {
    margin-bottom: calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    color: var(--ls-ink);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .slim {
    display: flex;
  }

  .slim :global(.meter) {
    flex: 1;
    min-width: 0;
  }

  .others {
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }
</style>
