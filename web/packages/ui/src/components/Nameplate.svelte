<script>
  // The bar that floats over someone's head in the world: their name in small spaced capitals with their level
  // after it, a flat bar of their health, and what is working on them. The view that draws it moves it and
  // sizes it by transform.
  //   name, level   who it is, and their level
  //   value, max    their health
  //   was           their health a moment ago (the bar keeps its own trail; kept for the page's calls)
  //   tone          'foe' (ruby), 'friend' (emerald), 'passive' (gray, non-aggressive animals) or 'calm' (gold)
  //   aimed         the crosshair is on them: the name is white and lit. The others are quieter.
  //   far           too far away to read: the bar alone, and shorter
  //   effects       painted icons (Art.svelte) under the bar
  import Art from './Art.svelte';
  import Gauge from './Gauge.svelte';

  let {
    name = '',
    level = '',
    value = 0,
    max = 100,
    was = null,
    tone = 'foe',
    aimed = false,
    far = false,
    effects = [],
    healthColor = '',
    healthFlash = 0,
    healthFlashLong = false,
    special = null,
    specialColor = '',
    specialFlash = 0,
    specialFlashLong = false,
  } = $props();
</script>

<div class="nameplate {tone}" class:aimed class:far>
  {#if !far}
    <div class="head">
      <span class="stone"></span>
      <span class="name">{name}</span>
      {#if level !== ''}<span class="level">{level}</span>{/if}
    </div>
  {/if}
  <div class="bar">
    <Gauge
      {value}
      {max}
      tone={tone === 'friend' ? 'friend' : tone === 'passive' ? 'passive' : 'health'}
      thick={far ? 4 : 5}
      color={healthColor}
      flash={healthFlash}
      flashLong={healthFlashLong}
    />
  </div>
  {#if special !== null && special !== undefined}
    <div class="special-bar">
      <Gauge
        value={special}
        max={1}
        tone="special"
        thick={far ? 2.5 : 3}
        label="Special"
        color={specialColor}
        flash={specialFlash}
        flashLong={specialFlashLong}
      />
    </div>
  {/if}
  {#if effects.length && !far}
    <div class="effects">
      {#each effects as art}<span><Art name={art} size={22} /></span>{/each}
    </div>
  {/if}
</div>

<style>
  .nameplate {
    --tone: var(--ls-stone-ruby-rgb);
    display: inline-flex;
    flex-direction: column;
    align-items: center;
    width: calc(var(--u) * 176);
    text-shadow: 0 1px 1px rgba(var(--ls-shadow-rgb), .95);
  }

  .friend {
    --tone: var(--ls-stone-emerald-rgb);
  }

  .passive {
    --tone: 158, 164, 173;
  }

  .calm {
    --tone: var(--ls-gold-rgb);
  }

  .far {
    width: calc(var(--u) * 96);
  }

  .head {
    display: flex;
    flex: none;
    align-items: baseline;
    max-width: calc(var(--u) * 260);
    margin-bottom: calc(var(--u) * 5);
  }

  /* A small stone in the tone before the name: who they are to the player. */
  .stone {
    flex: none;
    align-self: center;
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    margin-right: calc(var(--u) * 7);
    background: linear-gradient(135deg, #ffffff, rgb(var(--tone)) 45%, rgba(var(--ls-shadow-rgb), .6));
    transform: rotate(45deg);
  }

  .aimed .stone {
    box-shadow: 0 0 calc(var(--u) * 6) rgba(var(--tone), .9);
  }

  .name {
    min-width: 0;
    overflow: hidden;
    font-size: calc(var(--u) * 14);
    font-weight: 500;
    letter-spacing: .16em;
    line-height: 1.3;
    text-overflow: ellipsis;
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-mute);
  }

  .aimed .name {
    color: var(--ls-ink);
  }

  .level {
    flex: none;
    margin-left: calc(var(--u) * 4);
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    color: var(--ls-mute);
  }

  .bar {
    width: 100%;
  }

  .special-bar {
    width: 100%;
    margin-top: calc(var(--u) * 2.5);
  }

  .effects {
    display: flex;
    margin-top: calc(var(--u) * 5);
  }

  .effects span {
    margin: 0 calc(var(--u) * 2);
  }
</style>
