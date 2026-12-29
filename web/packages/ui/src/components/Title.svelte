<script>
  // A whole-screen menu's name, at the top left: light and widely spaced, over a rule that starts in the colour
  // of its icon's stone.
  //   name   the menu's name
  //   art    a painted icon (Art.svelte) before it
  import Art from './Art.svelte';
  import { stones } from '../art.js';

  let { name = '', art = '' } = $props();

  const stone = $derived(art ? (stones[art] ?? 'turquoise') : '');
</script>

<div class="title {stone}">
  {#if art}<span class="art"><Art name={art} size={84} glow lit /></span>{/if}
  <div class="words">
    <h1>{name}</h1>
    <div class="under"><span class="pip"></span></div>
  </div>
</div>

<style>
  .title {
    --stone: var(--ls-ice-rgb);
    display: inline-flex;
    align-items: center;
  }

  .turquoise { --stone: var(--ls-stone-turquoise-rgb); }
  .ruby { --stone: var(--ls-stone-ruby-rgb); }
  .sapphire { --stone: var(--ls-stone-sapphire-rgb); }
  .emerald { --stone: var(--ls-stone-emerald-rgb); }
  .amethyst { --stone: var(--ls-stone-amethyst-rgb); }
  .amber { --stone: var(--ls-stone-amber-rgb); }
  .moonstone { --stone: var(--ls-stone-moonstone-rgb); }
  .onyx { --stone: var(--ls-stone-onyx-rgb); }

  .art {
    flex: none;
    margin-right: calc(var(--u) * 20);
  }

  h1 {
    margin: 0;
    font-size: var(--ls-text-display);
    font-weight: 300;
    letter-spacing: .06em;
    line-height: var(--ls-leading-tight);
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 34) rgba(var(--stone), .55);
  }

  /* The rule under the name: it starts in the stone's colour, with the lodestar's mark at its head. */
  .under {
    position: relative;
    height: 1px;
    margin-top: calc(var(--u) * 6);
    background: linear-gradient(90deg, rgba(var(--stone), .9), rgba(255, 255, 255, .4) 40%, rgba(255, 255, 255, 0));
  }

  .pip {
    position: absolute;
    top: calc(var(--u) * -3);
    left: 0;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--stone), .9), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
  }
</style>
