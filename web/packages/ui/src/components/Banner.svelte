<script>
  // What the game announces at the middle of the HUD: a quest begun or done, a place found, a skill gained.
  // The icon, a word in gold, the name set large and light, and a marked rule under it.
  //   status   the word above the name: 'Completed', 'Discovered'
  //   title    the name
  //   art      a painted icon (Art.svelte) above them
  //   note     a line under the rule: an objective, a level
  //   children more under that, the page's own: several objectives, a meter
  import Art from './Art.svelte';
  import Rule from './Rule.svelte';
  import { stones } from '../art.js';

  let { status = '', title = '', art = '', note = '', children } = $props();

  const stone = $derived(art ? (stones[art] ?? 'turquoise') : '');
</script>

<div class="banner {stone}">
  {#if art}<span class="art"><Art name={art} size={92} glow lit /></span>{/if}
  {#if status}<div class="status">{status}</div>{/if}
  <div class="title">{title}</div>
  <div class="rule"><Rule mark /></div>
  {#if note}<div class="note">{note}</div>{/if}
  {@render children?.()}
</div>

<style>
  .banner {
    --stone: var(--ls-ice-rgb);
    display: inline-flex;
    flex-direction: column;
    align-items: center;
    padding: calc(var(--u) * 20) calc(var(--u) * 120) calc(var(--u) * 26);
    box-sizing: border-box;
    background: radial-gradient(50% 50% at 50% 55%, rgba(var(--ls-shadow-rgb), .55), rgba(var(--ls-shadow-rgb), .3) 55%, rgba(var(--ls-shadow-rgb), 0));
    text-align: center;
    text-shadow: var(--ls-text-shadow);
  }

  .turquoise { --stone: var(--ls-stone-turquoise-rgb); }
  .ruby { --stone: var(--ls-stone-ruby-rgb); }
  .sapphire { --stone: var(--ls-stone-sapphire-rgb); }
  .emerald { --stone: var(--ls-stone-emerald-rgb); }
  .amethyst { --stone: var(--ls-stone-amethyst-rgb); }
  .amber { --stone: var(--ls-stone-amber-rgb); }
  .moonstone { --stone: var(--ls-stone-moonstone-rgb); }
  .onyx { --stone: var(--ls-stone-onyx-rgb); }

  .status {
    margin-top: calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .title {
    font-size: var(--ls-text-title);
    font-weight: 300;
    letter-spacing: .06em;
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow), 0 0 calc(var(--u) * 34) rgba(var(--stone), .7);
  }

  .rule {
    width: calc(var(--u) * 440);
    margin-top: calc(var(--u) * 8);
  }

  .note {
    margin-top: calc(var(--u) * 10);
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }
</style>
