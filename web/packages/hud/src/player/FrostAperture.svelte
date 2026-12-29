<script>
  // Frost Aperture + XP: a borderless editorial player frame at the lower left.
  // Left: feathered circular live portrait (1.0x framing) inside a 1px halo ring traced clockwise by a
  // gold SVG XP arc feeding into the 4:30 tangent Level pip (no XP% text).
  // Right: tracked player name over a fading hairline rule, bare Health/Magicka/Stamina hairline bars
  // with delayed damage trails and figures, and a pre-reserved bottom micro-strip showing enchanted
  // weapon charges (weapon icon + %) and equipped arrows/bolts when drawn.
  import { untrack } from 'svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Hairline from './Hairline.svelte';

  let { me, src = '', bars, ammo, percent } = $props();

  const vitals = [
    { name: 'health', thick: 8, minPx: 5, ticks: true, wide: 210 },
    { name: 'magicka', thick: 5, minPx: 3, ticks: false, wide: 174 },
    { name: 'stamina', thick: 5, minPx: 3, ticks: false, wide: 174 },
  ];

  const hands = $derived(['left', 'right'].filter((hand) => bars[hand]));
  const kit = $derived(hands.length > 0 || !!ammo);
  const kitUp = $derived(hands.some((hand) => bars[hand].up) || !!ammo?.up);

  const xp = $derived(Math.min(100, Math.max(0, typeof me.xp === 'number' ? me.xp : 0)));
  const levelReady = $derived(xp >= 100);
  const hpPart = $derived(bars.health && bars.health.max > 0 ? bars.health.value / bars.health.max : 1);
  const lowHp = $derived(!!bars.health?.up && hpPart > 0 && hpPart <= 0.25);

  // Exact SVG arc path sweeping clockwise from 12 o'clock (Ultralight-safe: avoids stroke-dasharray on <circle>).
  function arcPath(cx, cy, r, startDeg, sweepDeg) {
    if (sweepDeg <= 0.5) return '';
    const clamped = Math.min(sweepDeg, 359.8);
    const rad1 = (startDeg * Math.PI) / 180;
    const rad2 = ((startDeg + clamped) * Math.PI) / 180;
    const x1 = cx + r * Math.cos(rad1);
    const y1 = cy + r * Math.sin(rad1);
    const x2 = cx + r * Math.cos(rad2);
    const y2 = cy + r * Math.sin(rad2);
    const large = clamped > 180 ? 1 : 0;
    return `M ${x1.toFixed(2)} ${y1.toFixed(2)} A ${r} ${r} 0 ${large} 1 ${x2.toFixed(2)} ${y2.toFixed(2)}`;
  }
  const xpArc = $derived(xp > 0 && xp < 100 ? arcPath(44, 44, 42, -90, 360 * (xp / 100)) : '');

  // Zero-flash portrait loader (matches Portrait.svelte's state machine without its 1.35x studio zoom).
  let pictures = $state.raw([]);
  $effect(() => {
    const next = src;
    untrack(() => {
      const drawn = pictures.find((picture) => picture.ready);
      if (!next) pictures = [];
      else if (drawn?.src === next) pictures = [drawn];
      else if (!pictures.some((picture) => picture.src === next)) pictures = [...(drawn ? [drawn] : []), { src: next, ready: false }];
    });
  });
  function loaded(picture) {
    if (picture.ready || !pictures.includes(picture)) return;
    pictures = [{ src: picture.src, ready: true }];
  }
  function failed(picture) {
    if (!pictures.includes(picture)) return;
    pictures = picture.src === src ? [] : pictures.filter((other) => other !== picture);
  }
  const shown = $derived(pictures.some((picture) => picture.ready));
  const person = 'M50 24c-10 0-17 8-17 19s7 21 17 21 17-10 17-21-7-19-17-19zM20 100c2-18 14-30 30-30s28 12 30 30z';
</script>

<div class="me frost">
  <div class="aperture">
    <svg
      class="halo"
      viewBox="0 0 88 88"
      role="meter"
      aria-label="Experience"
      aria-valuemin="0"
      aria-valuemax="100"
      aria-valuenow={xp}
    >
      <circle
        class="ring-track"
        class:low={lowHp}
        cx="44"
        cy="44"
        r="42"
        fill="none"
        stroke={lowHp ? '#e2584f' : 'rgba(235, 242, 250, 0.28)'}
        stroke-width="1.5"
      />
      {#if levelReady}
        <circle cx="44" cy="44" r="42" fill="none" stroke="#f5dc99" stroke-width="2.4" />
      {:else if xpArc}
        <path d={xpArc} fill="none" stroke="#e6c27a" stroke-width="2.2" stroke-linecap="butt" />
      {/if}
    </svg>

    <div class="face">
      {#if !shown}
        <svg class="silhouette" viewBox="0 0 100 100" aria-hidden="true"><path d={person} /></svg>
      {/if}
      {#each pictures as picture (picture.src)}
        <img class:waiting={!picture.ready} src={picture.src} alt="" onload={() => loaded(picture)} onerror={() => failed(picture)} />
      {/each}
      <div class="vignette" aria-hidden="true"></div>
    </div>

    {#if me.level}
      <div class="pip" class:ready={levelReady}>
        <span class="level">{Math.min(me.level, 9999)}</span>
      </div>
    {/if}
  </div>

  <div class="body">
    <div class="head">
      <span class="name">{me.name}</span>
    </div>
    <div class="rule" aria-hidden="true"></div>

    {#each vitals as vital (vital.name)}
      <div class="vital {vital.name}" class:off={!bars[vital.name]?.up} style:--thick="calc(var(--u) * {vital.thick})">
        {#if bars[vital.name]}
          <div class="bar" style:width="calc(var(--uf) * {vital.wide})">
            <Hairline
              value={bars[vital.name].value}
              max={bars[vital.name].max}
              tone={vital.name}
              thick={vital.thick}
              minPx={vital.minPx}
              ticks={vital.ticks}
              label={vital.name[0].toUpperCase() + vital.name.slice(1)}
              color={bars[vital.name].color ?? ''}
              trailColor={bars[vital.name].trail ?? ''}
              bgColor={bars[vital.name].bg ?? ''}
              flashColor={bars[vital.name].flashColor ?? ''}
              flash={bars[vital.name].flash ?? 0}
              flashLong={!!bars[vital.name].flashLong}
            />
          </div>
          <span class="figures">{bars[vital.name].value} <i>/</i> {bars[vital.name].max}</span>
        {/if}
      </div>
    {/each}

    {#if bars.special}
      <div class="vital special" class:off={!bars.special.up} style:--thick="calc(var(--u) * 4)">
        <div class="bar" style:width="calc(var(--uf) * 174)">
          <Hairline
            value={bars.special.value}
            max={bars.special.max}
            tone="special"
            thick={4}
            minPx={3}
            label="Special"
            color={bars.special.color ?? ''}
            trailColor={bars.special.trail ?? ''}
            bgColor={bars.special.bg ?? ''}
            flashColor={bars.special.flashColor ?? ''}
            flash={bars.special.flash ?? 0}
            flashLong={!!bars.special.flashLong}
          />
        </div>
        <span class="figures">{bars.special.value} <i>/</i> {bars.special.max}</span>
      </div>
    {/if}

    <div class="kit-slot">
      {#if kit}
        <div class="kit" class:off={!kitUp}>
          {#each hands as hand (hand)}
            <span class="charge {hand}" class:off={!bars[hand].up} class:low={percent(bars[hand]) < 20}>
              <Art name={bars[hand].art} size={20} glow />
              <span class="share">{percent(bars[hand])}%</span>
            </span>
          {/each}
          {#if ammo}
            <span class="ammo" class:off={!ammo.up}>
              <Art name="arrow" size={20} />
              <span class="ammo-name">{ammo.name}</span>
              <span class="share">{ammo.count}</span>
            </span>
          {/if}
        </div>
      {/if}
    </div>
  </div>
</div>

<style>
  .me {
    position: relative;
    display: flex;
    align-items: center;
  }

  /* Left: circular feathered live portrait with orbital gold XP halo and 4:30 level pip. */
  .aperture {
    position: relative;
    flex: none;
    width: calc(var(--u) * 88);
    height: calc(var(--u) * 88);
  }

  .halo {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: visible;
    filter: drop-shadow(0 calc(var(--u) * 2) calc(var(--u) * 8) rgba(0, 0, 0, .85));
  }

  .ring-track.low {
    opacity: .92;
  }

  .face {
    position: absolute;
    top: calc(var(--u) * 6);
    right: calc(var(--u) * 6);
    bottom: calc(var(--u) * 6);
    left: calc(var(--u) * 6);
    border-radius: 50%;
    overflow: hidden;
    background: radial-gradient(circle at 50% 35%, rgba(var(--ls-ink-rgb), .14), rgba(var(--ls-shadow-rgb), .86) 72%);
    -webkit-mask-image: radial-gradient(circle, #000 62%, rgba(0, 0, 0, .85) 82%, transparent 100%);
    mask-image: radial-gradient(circle, #000 62%, rgba(0, 0, 0, .85) 82%, transparent 100%);
  }

  .face img,
  .silhouette {
    position: absolute;
    top: 0;
    left: 0;
    display: block;
    width: 100%;
    height: 100%;
  }

  .face img {
    object-fit: cover;
    object-position: 50% 50%;
  }

  .face img.waiting {
    visibility: hidden;
  }

  .silhouette path {
    fill: rgba(var(--ls-ink-rgb), .26);
  }

  .vignette {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border-radius: 50%;
    background: radial-gradient(circle, transparent 52%, rgba(4, 5, 8, .76) 98%);
    pointer-events: none;
  }

  .pip {
    position: absolute;
    right: 0;
    bottom: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    min-width: calc(var(--u) * 24);
    height: calc(var(--u) * 24);
    padding: 0 calc(var(--u) * 4.5);
    box-sizing: border-box;
    border-radius: calc(var(--u) * 12);
    background: rgba(8, 10, 14, .94);
    border: 1px solid rgba(230, 194, 122, .78);
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 6) rgba(0, 0, 0, .9);
  }

  .pip.ready {
    border-color: #f5dc99;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(240, 211, 140, .75), 0 calc(var(--u) * 2) calc(var(--u) * 6) rgba(0, 0, 0, .9);
  }

  .level {
    font-size: calc(var(--u) * 11.5);
    font-weight: 700;
    line-height: 1;
    color: #e6c27a;
  }

  .pip.ready .level {
    color: #fff0c4;
  }

  /* Right: floating editorial name, bare hairline bars, and pre-reserved weapon/arrow micro-strip. */
  .body {
    display: flex;
    flex-direction: column;
    justify-content: center;
    margin-left: calc(var(--u) * 14);
    min-width: 0;
  }

  .head {
    display: flex;
    align-items: baseline;
  }

  /* Never cut: a long name widens the frame cleanly on one line. */
  .name {
    font-size: calc(var(--u) * 13);
    line-height: calc(var(--u) * 16);
    font-weight: 600;
    letter-spacing: .1em;
    text-transform: uppercase;
    white-space: nowrap;
    color: #edf0f4;
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 8) rgba(0, 0, 0, .72);
  }

  .rule {
    height: 1px;
    margin: calc(var(--u) * 5) 0 calc(var(--u) * 9);
    background: linear-gradient(90deg, rgba(235, 242, 250, .4), rgba(235, 242, 250, .1) 75%, transparent);
    box-shadow: 0 1px 2px rgba(0, 0, 0, .9);
  }

  .vital {
    display: flex;
    align-items: center;
    height: var(--thick);
    margin-bottom: calc(var(--u) * 8);
  }

  .vital.stamina {
    margin-bottom: 0;
  }

  .vital.special {
    margin-top: calc(var(--u) * 8);
    margin-bottom: 0;
  }

  .bar {
    flex: none;
  }

  .figures {
    min-width: calc(var(--u) * 74);
    margin-left: calc(var(--u) * 10);
    font-size: calc(var(--u) * 12);
    font-weight: 500;
    letter-spacing: .04em;
    line-height: 1;
    white-space: nowrap;
    color: #edf0f4;
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 6) rgba(0, 0, 0, .72);
  }

  .vital.magicka .figures,
  .vital.stamina .figures,
  .vital.special .figures {
    font-size: calc(var(--u) * 11.5);
    color: #dce4ee;
  }

  .figures i {
    font-style: normal;
    color: rgba(237, 240, 244, .56);
  }

  /* Pre-reserved slot for weapon charges & arrows so drawing/sheathing causes zero vertical shift. */
  .kit-slot {
    position: relative;
    width: 0;
    min-width: 100%;
    height: calc(var(--u) * 24);
    margin-top: calc(var(--u) * 6);
  }

  .kit {
    display: flex;
    align-items: center;
    width: 100%;
    height: 100%;
    white-space: nowrap;
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 6) rgba(0, 0, 0, .82);
  }

  .charge,
  .ammo {
    display: flex;
    flex: none;
    align-items: center;
    margin-right: calc(var(--u) * 14);
  }

  .ammo {
    flex: 0 1 auto;
    min-width: 0;
    margin-right: 0;
  }

  .share {
    flex: none;
    margin-left: calc(var(--u) * 4);
    font-size: calc(var(--u) * 12);
    font-weight: 600;
    letter-spacing: .04em;
    color: var(--ls-ice);
  }

  .low .share {
    color: var(--ls-loss);
  }

  .ammo .share {
    color: #edf0f4;
  }

  .ammo-name {
    min-width: 0;
    max-width: calc(var(--u) * 160);
    overflow: hidden;
    margin-left: calc(var(--u) * 5);
    font-size: calc(var(--u) * 11.5);
    letter-spacing: .04em;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .vital,
  .kit,
  .charge,
  .ammo {
    transition: opacity var(--ls-t3) ease, visibility 0s linear 0s;
  }

  .off {
    opacity: 0;
    visibility: hidden;
    transition: opacity var(--ls-t4) ease, visibility 0s linear var(--ls-t4);
  }

  .charge.off,
  .ammo.off {
    max-width: 0;
    margin-right: 0;
    overflow: hidden;
  }
</style>
