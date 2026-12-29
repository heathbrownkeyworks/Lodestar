<script>
  // Frost Aperture follower row: a borderless feathered circular live portrait (64u halo) with bare
  // dual-polarity Health and stepped Magicka hairlines to its right. Matches Frost Aperture's player
  // frame cleanly without card chrome.
  //   talking  halo turns warm antique gold with a warm-tinted name
  //   away     dims, portrait desaturates, bars show empty dark hairline grooves (no meters read)
  //   beast    no magicka bar; health hairline thickens slightly
  import { untrack } from 'svelte';
  import Hairline from '../player/Hairline.svelte';

  let { name = '', src = '', near = true, hp = 0, mp = 0, beast = false, talking = false } = $props();

  const share = (value) => Math.min(1, Math.max(0, Number(value) || 0));
  const hpPart = $derived(share(hp));
  const mpPart = $derived(share(mp));
  const hpPct = $derived(Math.round(hpPart * 100));
  const mpPct = $derived(Math.round(mpPart * 100));
  const lowHp = $derived(near && hpPart > 0 && hpPart <= 0.25);

  const ringColor = $derived(talking ? '#e6c27a' : lowHp ? '#e2584f' : 'rgba(235, 242, 250, 0.30)');
  const ringWidth = $derived(talking ? '2.0' : '1.4');

  // Zero-flash portrait loader (matches Portrait.svelte's state machine at 1.0x live crop framing).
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
  const animal = 'M30 30l6-14 9 12h10l9-12 6 14c3 5 4 10 4 16 0 14-10 26-24 26S26 60 26 46c0-6 1-11 4-16zM22 100c3-14 14-22 28-22s25 8 28 22z';
</script>

<div class="unitframe frost" class:away={!near} class:talking role="group" aria-label={name}>
  <div class="portrait" class:grey={!near}>
    <svg class="halo" viewBox="0 0 58 58" aria-hidden="true">
      <circle cx="29" cy="29" r="27" fill="none" stroke={ringColor} stroke-width={ringWidth} />
    </svg>
    <div class="face">
      {#if !shown}
        <svg class="silhouette" class:beast viewBox="0 0 100 100" aria-hidden="true"><path d={beast ? animal : person} /></svg>
      {/if}
      {#each pictures as picture (picture.src)}
        <img class:waiting={!picture.ready} src={picture.src} alt="" onload={() => loaded(picture)} onerror={() => failed(picture)} />
      {/each}
      <div class="vignette" aria-hidden="true"></div>
    </div>
  </div>

  <div class="meta">
    <div class="name-row">
      <span class="name">{name}</span>
      {#if !near}
        <span class="away-tag">Away</span>
      {/if}
    </div>

    <div class="bar health">
      {#if near}
        <Hairline value={hpPct} max={100} tone="health" thick={beast ? 8 : 6} minPx={4} midTick label={`${name} health`} />
      {:else}
        <div class="empty" style:height="calc(var(--u) * {beast ? 8 : 6})"></div>
      {/if}
    </div>

    {#if !beast}
      <div class="bar magicka">
        {#if near}
          <Hairline value={mpPct} max={100} tone="magicka" thick={4} minPx={3} label={`${name} magicka`} />
        {:else}
          <div class="empty" style:height="calc(var(--u) * 4)"></div>
        {/if}
      </div>
    {/if}
  </div>
</div>

<style>
  .unitframe {
    --u: var(--fu);
    position: relative;
    display: flex;
    align-items: center;
    width: calc(var(--u) * 220);
    height: calc(var(--u) * 64);
    transition: opacity var(--ls-t3) ease;
  }

  .unitframe.away {
    opacity: .56;
  }

  .portrait {
    position: relative;
    flex: none;
    width: calc(var(--u) * 64);
    height: calc(var(--u) * 64);
  }

  .halo {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: visible;
    filter: drop-shadow(0 calc(var(--u) * 2) calc(var(--u) * 6) rgba(0, 0, 0, .85));
  }

  .talking .halo {
    filter:
      drop-shadow(0 0 calc(var(--u) * 6) rgba(230, 194, 122, .88))
      drop-shadow(0 calc(var(--u) * 2) calc(var(--u) * 6) rgba(0, 0, 0, .85));
  }

  .face {
    position: absolute;
    top: calc(var(--u) * 4.5);
    right: calc(var(--u) * 4.5);
    bottom: calc(var(--u) * 4.5);
    left: calc(var(--u) * 4.5);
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

  .grey .face img {
    filter: grayscale(1) brightness(.74);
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
    background: radial-gradient(circle, transparent 50%, rgba(4, 5, 8, .78) 98%);
    pointer-events: none;
  }

  .meta {
    display: flex;
    flex-direction: column;
    justify-content: center;
    width: calc(var(--u) * 144);
    margin-left: calc(var(--u) * 12);
    min-width: 0;
  }

  .name-row {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 6);
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 6) rgba(0, 0, 0, .78);
  }

  .name {
    min-width: 0;
    overflow: hidden;
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .1em;
    line-height: 1.15;
    text-transform: uppercase;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: #edf0f4;
  }

  .talking .name {
    color: #f5dc99;
  }

  .away-tag {
    flex: none;
    margin-left: calc(var(--u) * 6);
    font-size: calc(var(--u) * 9.5);
    font-weight: 600;
    letter-spacing: .1em;
    text-transform: uppercase;
    color: rgba(210, 220, 232, .68);
  }

  .bar.health {
    width: 100%;
    margin-bottom: calc(var(--u) * 5);
  }

  .bar.health:last-child {
    margin-bottom: 0;
  }

  .bar.magicka {
    width: calc(var(--u) * 112);
  }

  .empty {
    width: 100%;
    min-height: 3px;
    background: rgba(8, 10, 14, .74);
    box-shadow: 0 0 0 1px rgba(4, 5, 8, .92);
  }
</style>
