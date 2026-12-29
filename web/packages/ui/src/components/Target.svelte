<script>
  // Who the player is fighting or looking at, under the compass: their name in spaced capitals with their level
  // after it and a small stone in their tone before it, a flat bar of their health, and the numbers under its
  // right end.
  //   name         who it is
  //   value, max   their health. Leave value out for someone whose health is not shown.
  //   tone         'foe' (ruby), 'friend' (emerald) or 'calm' (gold): the stone, the name's light and the bar
  //   art          a painted icon (Art.svelte) before the name
  //   level        their level, small after the name; 0 for none
  import Art from './Art.svelte';
  import Gauge from './Gauge.svelte';

  let {
    name = '',
    value = null,
    max = 100,
    tone = 'foe',
    art = '',
    level = 0,
    color = '',
    trailColor = '',
    bgColor = '',
    flashColor = '',
    flash = 0,
    flashLong = false,
    special = null,
  } = $props();
</script>

<div class="target {tone}">
  <div class="name">
    <span class="stone"></span>
    {#if art}<span class="art"><Art name={art} size={30} glow /></span>{/if}
    <span class="word">{name}</span>
    {#if level}<span class="level">{level}</span>{/if}
  </div>
  {#if value !== null}
    <div class="bar">
      <Gauge
        {value}
        {max}
        tone={tone === 'friend' ? 'friend' : 'health'}
        thick={7}
        {color}
        {trailColor}
        {bgColor}
        {flashColor}
        {flash}
        {flashLong}
      />
    </div>
    {#if special && special.max > 0}
      <div class="special-bar">
        <Gauge
          value={special.value}
          max={special.max}
          tone="special"
          thick={4}
          label="Special"
          color={special.color ?? ''}
          trailColor={special.trail ?? ''}
          bgColor={special.bg ?? ''}
          flashColor={special.flashColor ?? ''}
          flash={special.flash ?? 0}
          flashLong={!!special.flashLong}
        />
      </div>
    {/if}
    <div class="under"><span class="figures">{value} <i>/</i> {max}</span></div>
  {/if}
</div>

<style>
  .target {
    --tone: var(--ls-stone-ruby-rgb);
    display: inline-flex;
    flex-direction: column;
    align-items: center;
    text-shadow: var(--ls-text-shadow);
  }

  .friend {
    --tone: var(--ls-stone-emerald-rgb);
  }

  .calm {
    --tone: var(--ls-gold-rgb);
  }

  .name {
    display: flex;
    align-items: baseline;
    max-width: calc(var(--u) * 900);
  }

  .word {
    overflow: hidden;
    font-size: calc(var(--u) * 21);
    font-weight: 500;
    letter-spacing: .26em;
    line-height: var(--ls-leading-heading);
    text-overflow: ellipsis;
    text-transform: uppercase;
    white-space: nowrap;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 18) rgba(var(--tone), .55);
  }

  .level {
    flex: none;
    margin-left: calc(var(--u) * 4);
    font-size: calc(var(--u) * 13);
    font-weight: 600;
    letter-spacing: .04em;
    color: var(--ls-ink-2);
  }

  .art {
    align-self: center;
    margin-right: calc(var(--u) * 8);
  }

  .stone {
    flex: none;
    align-self: center;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-right: calc(var(--u) * 12);
    background: linear-gradient(135deg, #ffffff, rgb(var(--tone)) 45%, rgba(var(--ls-shadow-rgb), .6));
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--tone), .9), 0 1px 2px rgba(var(--ls-shadow-rgb), .9);
    transform: rotate(45deg);
  }

  /* The bar keeps its full length (--uf) at any UI scale; only its thickness goes with the rest. */
  .bar {
    width: calc(var(--uf) * 400);
    margin-top: calc(var(--u) * 7);
  }

  .special-bar {
    width: calc(var(--uf) * 400);
    margin-top: calc(var(--u) * 4);
  }

  .under {
    display: flex;
    justify-content: flex-end;
    width: calc(var(--uf) * 400);
    margin-top: calc(var(--u) * 5);
  }

  .figures {
    padding-right: calc(var(--u) * 3);
    font-size: calc(var(--u) * 13);
    font-weight: 500;
    letter-spacing: .06em;
    color: var(--ls-ink-2);
  }

  .figures i {
    font-style: normal;
    color: var(--ls-faint);
  }
</style>
