<script>
  // Hover tooltip for a world-map or local-map marker, replacing map.swf's vanilla MarkerDescriptionHolder.
  // Positioned beside the hovered marker (flipping left near the right screen edge and clamping above the bottom bar),
  // themed with Lodestar's plate tokens so it matches Inventory, Journal, and Finder across every theme.
  import Art from '@lodestar/ui/Art.svelte';
  import { placeArt } from '@lodestar/ui/places';
  import { artBase } from '@lodestar/ui/paths';
  import { kindOf } from './find.js';

  let { tip } = $props();

  const specialKinds = {
    61: 'Passage',
    62: 'Quest objective',
    63: 'Quest objective',
    64: 'Quest objectives',
    65: 'Custom destination',
    66: 'Your location',
  };

  const iconArt = $derived.by(() => {
    if (!tip) return '';
    if (tip.art) return tip.art;
    if (tip.type >= 62 && tip.type <= 64) return 'quest-marker';
    if (tip.type === 65) return 'map-custom';
    if (tip.type === 66) return 'map-player';
    if (tip.type > 0) return placeArt(tip.type, tip.title);
    return '';
  });

  const subtitle = $derived.by(() => {
    if (!tip || !tip.type) return '';
    return tip.kind || specialKinds[tip.type] || kindOf(tip.type, tip.title);
  });

  const lines = $derived(Array.isArray(tip?.lines) ? tip.lines : []);
  const flipLeft = $derived((tip?.x ?? 0) > 0.7);
  const posX = $derived(`${(Math.min(0.96, Math.max(0.04, tip?.x ?? 0.5)) * 100).toFixed(2)}%`);
  const posY = $derived(`${(Math.min(0.79, Math.max(0.12, tip?.y ?? 0.5)) * 100).toFixed(2)}%`);

  function isClearedLine(line) {
    return !line.item && /^cleared$/i.test(String(line.value ?? '').trim());
  }
</script>

{#if tip && tip.title}
  <div class="anchor" class:flip={flipLeft} style="left: {posX}; top: {posY};">
    <div class="tip" data-part="frame">
      <div class="head">
        {#if iconArt}
          <span class="art" class:unfound={tip.unfound}><Art name={iconArt} size={38} glow /></span>
        {/if}
        <div class="titles">
          <div class="title">{tip.title}</div>
          {#if subtitle || tip.unfound}
            <div class="meta">
              {#if subtitle}<span>{subtitle}</span>{/if}
              {#if subtitle && tip.unfound}<span class="dot"></span>{/if}
              {#if tip.unfound}<span class="unfound-tag">Undiscovered</span>{/if}
            </div>
          {/if}
        </div>
      </div>
      {#if lines.length}
        <div class="rule"></div>
        <div class="lines">
          {#each lines as line}
            {#if isClearedLine(line)}
              <div class="line cleared"><span class="pip"></span>{line.value}</div>
            {:else if line.item && line.value}
              <div class="line"><span class="key">{line.item}</span><span class="val">{line.value}</span></div>
            {:else}
              <div class="line solo">{line.value || line.item}</div>
            {/if}
          {/each}
        </div>
      {/if}
      <img class="corner" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
      <img class="corner far" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    </div>
  </div>
{/if}

<style>
  .anchor {
    position: absolute;
    z-index: 20;
    pointer-events: none;
    transform: translate(calc(var(--uf) * 28), -50%);
  }

  .anchor.flip {
    transform: translate(calc(-100% - var(--uf) * 28), -50%);
  }

  .tip {
    position: relative;
    min-width: calc(var(--u) * 210);
    max-width: calc(var(--u) * 420);
    padding: calc(var(--u) * 14) calc(var(--u) * 18);
    box-sizing: border-box;
    color: var(--ls-ink);
    background: var(--ls-frame), var(--ls-sides), var(--ls-toplight), var(--ls-mist), var(--ls-plate-deep);
    box-shadow: var(--ls-elevation);
    animation: ls-fade var(--ls-t2) ease both;
  }

  .head {
    display: flex;
    align-items: center;
  }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 12);
  }

  .art.unfound {
    opacity: .58;
  }

  .titles {
    min-width: 0;
  }

  .title {
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    line-height: 1.22;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    word-wrap: break-word;
  }

  .meta {
    display: flex;
    align-items: center;
    margin-top: calc(var(--u) * 3);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 7);
    border-radius: 50%;
    background: var(--ls-faint);
  }

  .unfound-tag {
    color: var(--ls-mute);
  }

  .rule {
    height: 1px;
    margin: calc(var(--u) * 10) 0 calc(var(--u) * 8);
    background: linear-gradient(90deg, rgba(var(--ls-gold-rgb), 0), rgba(var(--ls-gold-rgb), .5) 16%, rgba(var(--ls-gold-rgb), .5) 84%, rgba(var(--ls-gold-rgb), 0));
  }

  .lines {
    display: flex;
    flex-direction: column;
  }

  .line {
    display: flex;
    align-items: baseline;
    font-size: var(--ls-text-small);
    line-height: 1.38;
    color: var(--ls-ink-2);
  }

  .line + .line {
    margin-top: calc(var(--u) * 4);
  }

  .key {
    flex: none;
    margin-right: calc(var(--u) * 8);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .val,
  .solo {
    min-width: 0;
    word-wrap: break-word;
  }

  .cleared {
    align-items: center;
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gain);
  }

  .pip {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-right: calc(var(--u) * 7);
    border-radius: 50%;
    background: var(--ls-gain);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gain-rgb), .75);
  }

  .corner {
    position: absolute;
    top: calc(var(--uf) * -5);
    left: calc(var(--uf) * -5);
    width: calc(var(--uf) * 34);
    height: calc(var(--uf) * 34);
    pointer-events: none;
    opacity: .9;
  }

  .corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -5);
    bottom: calc(var(--uf) * -5);
    transform: rotate(180deg);
  }
</style>
