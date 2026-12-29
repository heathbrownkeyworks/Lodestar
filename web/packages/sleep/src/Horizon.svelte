<script>
  // The wait menu ("Horizon"): the next day as a band of sky across the
  // screen, now at its left end. The hours to pass are the sky lit from now to when they end, where the sun or
  // the moons stand over the band; the rest lies in shadow, and what is past the most the game allows is
  // hatched. The band is the slider: click or drag along it (whole days already counted are kept). Under it
  // the count between an hour fewer and an hour more (and a day, when more than a day may pass), the clock now
  // and when the hours end, and the five parts of the day, each a jump to its start.
  //
  // Everything here is drawn from what App.svelte gives it; it says nothing to the game itself.
  //   end    when the hours end (sky.js endAt): worked out anew while choosing, kept as it was while they pass
  import Art from '@lodestar/ui/Art.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import { figure } from '@lodestar/ui';
  import { PHASES, skyAt, skyGradient, reach, hourMark, written } from './sky.js';

  let { sleeping, time, hours, top, waiting, total, now, end, keys, hints, set, step, go, leave } = $props();

  // A figure of more than this many characters is set smaller.
  const LONG = 4;

  // The band is a day long; without the hour of the day, it is the most the player may say, up to a day.
  const span = $derived(now ? 24 : Math.max(1, Math.min(top, 24)));
  const amount = $derived(figure(hours));
  // Whole days already counted before the band's day: the band moves the hours within it.
  const days = $derived(Math.max(0, Math.floor((hours - 1) / span)));
  // Where the hours end along the band, 0 to 1, and how much of it is lit.
  const place = $derived(Math.min(1, Math.max(0, hours > 0 ? (((hours - 1) % span) + 1) / span : 0)));
  const lit = $derived(hours > span ? 1 : place);
  // Past the most the game allows, when that is within the band.
  const reachable = $derived(waiting || top >= span ? 1 : top / span);
  const sky = $derived(now ? skyGradient(now.hour, 24) : '');
  const long = $derived(amount.length > LONG);

  // The whole hours of the day along the band, named every third; without the hour of the day, the hours
  // from now ("3h").
  const marks = $derived(
    now
      ? Array.from({ length: 24 }, (_, k) => {
          const h = Math.ceil(now.hour + 1e-9) + k;
          return { at: (h - now.hour) / 24, major: h % 3 === 0, name: hourMark(h, now.halves) };
        }).filter((mark) => mark.at < 1)
      : Array.from({ length: span - 1 }, (_, k) => ({ at: (k + 1) / span, major: (k + 1) % 3 === 0, name: `${k + 1}h` })),
  );
  const starts = $derived(now ? PHASES.map((phase) => ({ phase, at: ((((phase.at - now.hour) % 24) + 24) % 24) / 24 })) : []);

  // Along the band with the mouse.
  let band;
  let activeDrop = null;
  $effect(() => () => activeDrop?.());
  function point(event) {
    if (!band) return;
    const box = band.getBoundingClientRect();
    if (box.width <= 0) return;
    const part = Math.min(1, Math.max(0, (event.clientX - box.left) / box.width));
    set(days * span + Math.min(span, Math.max(1, Math.round(part * span))));
  }
  function grab(event) {
    if (waiting) return;
    event.preventDefault();
    activeDrop?.();
    point(event);
    const drop = () => {
      activeDrop = null;
      window.removeEventListener('mousemove', point);
      window.removeEventListener('mouseup', drop);
    };
    activeDrop = drop;
    window.addEventListener('mousemove', point);
    window.addEventListener('mouseup', drop);
  }
</script>

<div class="horizon" class:sleeping class:passing={waiting}>
  <div class="middle">
    <header>
      <div class="kicker">{waiting ? (sleeping ? 'Resting' : 'Time passes') : sleeping ? 'Rest' : 'Pass the time'}</div>
      <h1>{waiting ? (sleeping ? 'Sleeping' : 'Waiting') : sleeping ? 'Sleep how long?' : 'Wait how long?'}</h1>
      <div class="rule"><Rule mark /></div>
      {#if time}<div class="date">{time}</div>{/if}
    </header>

    <div class="stage">
      <div class="above">
        {#each starts as start}
          <span class="start" class:on={end?.phase === start.phase} style="left: {start.at * 100}%">
            <i class="gem" style="background: {skyAt(start.phase.at + 1.5)}"></i>{start.phase.name}
          </span>
        {/each}
        <div class="rail" style="transform: translateX({place * 100}%)">
          <span class="sun"><Art name={end ? (end.dark ? 'moons' : 'sun') : sleeping ? 'sleep' : 'wait'} size={72} glow lit /></span>
        </div>
      </div>

      <div
        class="band"
        bind:this={band}
        onmousedown={grab}
        role={waiting ? 'meter' : 'slider'}
        aria-label={waiting ? 'Hours left' : 'Hours'}
        aria-valuemin={waiting ? 0 : 1}
        aria-valuemax={waiting ? total : top}
        aria-valuenow={hours}
        tabindex="-1"
      >
        <div class="clip">
          <div class="sky" style={sky ? `background: ${sky}` : ''}></div>
          <div class="glow" style="transform: scaleX({lit})"></div>
          <div class="shade" style="transform: translateX({lit * 100}%)"></div>
          {#if reachable < 1}<div class="beyond" style="transform: translateX({reachable * 100}%)"></div>{/if}
          {#each starts as start}<span class="bound" style="left: {start.at * 100}%"></span>{/each}
        </div>
        <span class="now"></span>
        <div class="rail" style="transform: translateX({place * 100}%)"><span class="end"></span></div>
      </div>

      <div class="below">
        {#each marks as mark}
          <span class="tick" class:major={mark.major} style="left: {mark.at * 100}%">
            {#if mark.major && mark.at > 0.05 && mark.at < 0.95}<span class="hour">{mark.name}</span>{/if}
          </span>
        {/each}
        {#if now}<span class="label">Now</span>{/if}
      </div>
    </div>

    <div class="readout">
      <div class="amount">
        {#if top > 24}
          <button class="step day" aria-label="A day fewer" disabled={waiting || hours <= 1} onclick={() => step(-24)}><Icon name="left" size={20} /><Icon name="left" size={20} /></button>
        {/if}
        <button class="step" aria-label="An hour fewer" disabled={waiting || hours <= 1} onclick={() => step(-1)}><Icon name="left" size={24} /></button>
        <div class="count">
          {#key waiting ? hours : 0}<span class="number" class:long>{amount}</span>{/key}
          <span class="unit">{hours === 1 ? 'hour' : 'hours'}{waiting ? ' left' : ''}</span>
        </div>
        <button class="step" aria-label="An hour more" disabled={waiting || hours >= top} onclick={() => step(1)}><Icon name="right" size={24} /></button>
        {#if top > 24}
          <button class="step day" aria-label="A day more" disabled={waiting || hours >= top} onclick={() => step(24)}><Icon name="right" size={20} /><Icon name="right" size={20} /></button>
        {/if}
      </div>
      {#if end}
        <div class="line"></div>
        <div class="then">
          <div class="clocks">
            <span class="from">{written(now.hour, now.halves)}</span><span class="arrow">→</span><span class="to">{end.clock}</span>
          </div>
          <div class="when"><i class="gem" style="background: {skyAt(end.phase.at + 1.5)}"></i><span>{end.phase.name}{end.day ? ` · ${end.day}` : ''}</span></div>
        </div>
      {/if}
    </div>

    {#if !waiting && now}
      <div class="jumps">
        {#each PHASES as phase}
          {@const count = reach(now, phase)}
          <button class="jump" class:on={end?.phase === phase} disabled={count > top} onclick={() => set(count)}>
            <span class="name">{phase.name}</span><span class="plus">+{count}</span>
          </button>
        {/each}
      </div>
    {/if}

    <div class="answers">
      {#if waiting}
        <Button kind="ghost" label="Stop" onpick={leave} />
      {:else}
        <Button art={sleeping ? 'sleep' : 'wait'} label={sleeping ? 'Sleep' : 'Wait'} onpick={go} />
        <Button kind="ghost" label="Back" onpick={leave} />
      {/if}
    </div>
  </div>

  <div class="foot"><HintBar bound={keys} {hints} /></div>
</div>

<style>
  /* Where the pieces stand is the frame's (--uf); what is in them follows the UI scale (--u). */
  .horizon {
    --tone: var(--ls-stone-amber-rgb);
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 40) calc(var(--uf) * 96) calc(var(--uf) * 18);
    text-align: center;
    /* A dark band across the middle of the screen, as a letterbox, so the sky and the words read over snow. */
    background: linear-gradient(180deg, rgba(4, 6, 10, .2), rgba(4, 6, 10, .82) 22%, rgba(4, 6, 10, .86) 78%, rgba(4, 6, 10, .3));
    animation: ls-fade var(--ls-t4) ease both;
  }

  /* Waiting is lit in the hourglass's amber, sleeping in the moonstone of the bedroll's moon. */
  .sleeping {
    --tone: var(--ls-stone-moonstone-rgb);
  }

  .middle {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    flex: 1;
    min-height: 0;
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  header {
    display: flex;
    flex-direction: column;
    align-items: center;
    max-width: 100%;
  }

  .kicker {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: rgb(var(--tone));
  }

  h1 {
    max-width: 100%;
    margin: 0;
    font-size: var(--ls-text-title);
    font-weight: 300;
    letter-spacing: .05em;
    line-height: var(--ls-leading-heading);
    color: var(--ls-gold-ink);
  }

  .rule {
    width: calc(var(--u) * 520);
    max-width: 100%;
    margin-top: calc(var(--u) * 6);
  }

  /* The game's own date and time, as it wrote them. However long, it is all there. */
  .date {
    max-width: calc(var(--u) * 1000);
    margin-top: calc(var(--u) * 10);
    font-size: calc(var(--u) * 24);
    font-weight: 300;
    letter-spacing: .03em;
    color: var(--ls-ink);
    overflow-wrap: break-word;
    word-break: break-word;
  }

  /* ---- The band ---- */

  .stage {
    position: relative;
    width: calc(var(--u) * 1440);
    max-width: 100%;
    margin-top: calc(var(--u) * 24);
  }

  .above {
    position: relative;
    height: calc(var(--u) * 112);
  }

  /* Each part of the day, named over the place on the band where it starts. */
  .start {
    position: absolute;
    bottom: calc(var(--u) * 8);
    display: flex;
    align-items: center;
    font-size: calc(var(--u) * 15);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
    transform: translateX(calc(var(--u) * -5));
  }

  .start.on {
    color: var(--ls-gold-ink);
  }

  .gem {
    flex: none;
    width: calc(var(--u) * 9);
    height: calc(var(--u) * 9);
    margin-right: calc(var(--u) * 8);
    transform: rotate(45deg);
  }

  /* What moves along the band rides a rail as wide as the band, moved by a transform: the one thing the game
     animates, with opacity. */
  .rail {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    transition: transform var(--ls-t2) var(--ls-ease-out);
    pointer-events: none;
  }

  .sun {
    position: absolute;
    bottom: calc(var(--u) * 26);
    left: 0;
    transform: translateX(-50%);
  }

  .passing .sun {
    animation: ls-breathe 2s ease-in-out infinite;
  }

  .band {
    position: relative;
    height: calc(var(--u) * 68);
    border: 1px solid rgba(var(--ls-gold-rgb), .55);
    background: #0b0d12;
    box-shadow: 0 0 0 calc(var(--u) * 4) rgba(4, 6, 10, .6), 0 calc(var(--u) * 10) calc(var(--u) * 40) rgba(0, 0, 0, .6);
    cursor: pointer;
    outline: none;
  }

  .passing .band {
    cursor: default;
  }

  .clip {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
  }

  /* Without the hour of the day there is no sky: the band is lit in the menu's own colour. */
  .sky {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: linear-gradient(90deg, rgba(var(--tone), .9), rgba(var(--tone), .5));
  }

  /* A light along the top of what is lit. */
  .glow {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 45%;
    background: linear-gradient(180deg, rgba(255, 255, 255, .34), rgba(255, 255, 255, 0));
    transform-origin: 0 0;
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  /* What is past the end lies in shadow. */
  .shade,
  .beyond {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .shade {
    background: rgba(6, 8, 12, .66);
  }

  /* Past the most the game allows: hatched, darker still. */
  .beyond {
    background:
      repeating-linear-gradient(135deg, rgba(var(--ls-gold-rgb), .16) 0 2px, rgba(0, 0, 0, 0) 2px 12px),
      rgba(4, 5, 8, .7);
  }

  .bound {
    position: absolute;
    top: 0;
    bottom: 0;
    width: 1px;
    background: rgba(10, 10, 14, .55);
  }

  .now {
    position: absolute;
    top: calc(var(--u) * -10);
    bottom: calc(var(--u) * -10);
    left: 0;
    width: 3px;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 10) rgba(255, 255, 255, .7);
  }

  .end {
    position: absolute;
    top: calc(var(--u) * -18);
    bottom: calc(var(--u) * -18);
    left: 0;
    width: 3px;
    margin-left: -1.5px;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--tone), 1);
  }

  .below {
    position: relative;
    height: calc(var(--u) * 44);
  }

  .tick {
    position: absolute;
    top: calc(var(--u) * 4);
    width: 1px;
    height: calc(var(--u) * 6);
    background: rgba(var(--ls-ink-rgb), .3);
  }

  .tick.major {
    height: calc(var(--u) * 10);
    background: rgba(var(--ls-gold-rgb), .8);
  }

  .tick .hour {
    position: absolute;
    top: calc(var(--u) * 14);
    left: 0;
    font-size: calc(var(--u) * 16);
    font-weight: 400;
    white-space: nowrap;
    color: var(--ls-ink-2);
    transform: translateX(-50%);
  }

  .label {
    position: absolute;
    top: calc(var(--u) * 18);
    left: 0;
    font-size: calc(var(--u) * 15);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: #ffffff;
  }

  /* ---- How many, and until when ---- */

  .readout {
    display: flex;
    align-items: center;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 12);
  }

  .amount {
    display: flex;
    align-items: center;
  }

  .count {
    display: flex;
    align-items: baseline;
    margin: 0 calc(var(--u) * 20);
  }

  .number {
    font-size: calc(var(--u) * 112);
    font-weight: 300;
    line-height: 1;
    color: var(--ls-gold-ink);
    text-shadow: 0 0 calc(var(--u) * 40) rgba(var(--tone), .45);
  }

  .number.long {
    font-size: calc(var(--u) * 84);
  }

  /* Each hour that passes, the count comes down into place. */
  .passing .number {
    animation: sleep-tick var(--ls-t3) var(--ls-ease-out) both;
  }

  @keyframes sleep-tick {
    from { opacity: .45; transform: translateY(calc(100vh / 1080 * -8)); }
    to { opacity: 1; transform: none; }
  }

  .unit {
    margin-left: calc(var(--u) * 14);
    font-size: calc(var(--u) * 20);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
  }

  .passing .unit {
    color: rgb(var(--tone));
  }

  /* An hour, or a day, fewer and more: the mouse's way to what the band does not reach. */
  .step {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 46);
    height: calc(var(--u) * 46);
    margin: 0 calc(var(--u) * 4);
    padding: 0;
    border: 1px solid rgba(var(--ls-gold-rgb), .42);
    border-radius: 50%;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .3);
    cursor: pointer;
    transition: color var(--ls-t2) ease, border-color var(--ls-t2) ease, opacity var(--ls-t2) ease, transform var(--ls-t1) ease;
  }

  .step.day {
    width: calc(var(--u) * 58);
    border-radius: calc(var(--u) * 23);
  }

  .step.day :global(.icon + .icon) {
    margin-left: calc(var(--u) * -10);
  }

  .step:hover:enabled {
    border-color: rgba(var(--ls-gold-rgb), .95);
    color: var(--ls-ink);
  }

  .step:active:enabled {
    transform: translateY(calc(var(--u) * 2));
  }

  .step:disabled {
    opacity: .3;
    cursor: default;
  }

  /* While the hours pass there is nothing to step. */
  .passing .step {
    opacity: 0;
  }

  .line {
    flex: none;
    width: 1px;
    height: calc(var(--u) * 80);
    margin: 0 calc(var(--u) * 36);
    background: linear-gradient(180deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .7), rgba(var(--ls-gold-rgb), 0));
  }

  .then {
    display: flex;
    flex-direction: column;
    align-items: flex-start;
    min-width: 0;
  }

  .clocks {
    font-size: calc(var(--u) * 34);
    font-weight: 300;
    white-space: nowrap;
    color: var(--ls-ink);
  }

  .from {
    color: var(--ls-ink-2);
  }

  .arrow {
    margin: 0 calc(var(--u) * 12);
    color: var(--ls-gold-lit);
  }

  .when {
    display: flex;
    align-items: center;
    margin-top: calc(var(--u) * 4);
    font-size: calc(var(--u) * 16);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-align: left;
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  /* ---- The parts of the day ---- */

  .jumps {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    max-width: 100%;
    margin-top: calc(var(--u) * 20);
  }

  .jump {
    display: flex;
    align-items: baseline;
    margin: calc(var(--u) * 3) calc(var(--u) * 6);
    padding: calc(var(--u) * 7) calc(var(--u) * 16);
    border: 1px solid rgba(var(--ls-gold-rgb), .28);
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .4);
    font: inherit;
    cursor: pointer;
    transition: color var(--ls-t2) ease, border-color var(--ls-t2) ease;
  }

  .jump .name {
    font-size: calc(var(--u) * 16);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
  }

  .jump .plus {
    margin-left: calc(var(--u) * 10);
    font-size: calc(var(--u) * 16);
    color: var(--ls-mute);
  }

  .jump:hover:enabled,
  .jump.on {
    border-color: rgba(var(--ls-gold-rgb), .9);
    color: var(--ls-gold-ink);
  }

  .jump:disabled {
    opacity: .3;
    cursor: default;
  }

  .answers {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    margin-top: calc(var(--u) * 20);
  }

  .answers :global(.button) {
    margin: 0 calc(var(--u) * 9);
  }

  .foot {
    flex: none;
  }
</style>
