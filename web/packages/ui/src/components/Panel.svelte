<script>
  // A plate over the game's world: a gold knot at two corners, a lit top edge with a second line under it, and
  // a heading that stands in its own band of light.
  //   title, kicker   its heading, and the small capitals above it
  //   art             a painted icon (Art.svelte) beside the heading. The band is lit in its stone's colour,
  //                   and the rule under the heading carries the lodestar's mark below it.
  //   tone            'plate' lets a little of the world through; 'deep' almost none; 'bare' is no plate at
  //                   all, for a heading over an open part of the screen
  //   lift            the shadow under it
  //   flush           no padding round the body, for a list that runs edge to edge
  //   aside           what stands at the right of the heading
  import Art from './Art.svelte';
  import { stones } from '../art.js';
  import { artBase } from '../paths.js';

  let { title = '', kicker = '', art = '', tone = 'plate', lift = true, flush = false, aside, children } = $props();

  const stone = $derived(art ? (stones[art] ?? 'turquoise') : '');
</script>

<section class="panel {tone} {stone}" data-part="frame" class:lift={lift && tone !== 'bare'}>
  {#if title || kicker || aside}
    <header class:lit={art} data-part="head">
      {#if art}<span class="art"><Art name={art} size={60} glow /></span>{/if}
      <div class="heading">
        {#if kicker}<div class="kicker">{kicker}</div>{/if}
        {#if title}<h2>{title}</h2>{/if}
      </div>
      {#if aside}<div class="aside">{@render aside()}</div>{/if}
    </header>
    <div class="under">{#if art}<span class="pip"></span>{/if}</div>
  {/if}
  <div class="body" class:flush data-part="body">{@render children?.()}</div>
  {#if tone !== 'bare'}
    <img class="corner" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <img class="corner far" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    <span class="trim-crown" data-part="crown"></span>
    <span class="trim-foot" data-part="foot"></span>
  {/if}
</section>

<style>
  .panel {
    --stone: var(--ls-ice-rgb);
    position: relative;
    display: flex;
    flex-direction: column;
    min-width: 0;
    min-height: 0;
    box-sizing: border-box;
    color: var(--ls-ink);
  }

  .turquoise { --stone: var(--ls-stone-turquoise-rgb); }
  .ruby { --stone: var(--ls-stone-ruby-rgb); }
  .sapphire { --stone: var(--ls-stone-sapphire-rgb); }
  .emerald { --stone: var(--ls-stone-emerald-rgb); }
  .amethyst { --stone: var(--ls-stone-amethyst-rgb); }
  .amber { --stone: var(--ls-stone-amber-rgb); }
  .moonstone { --stone: var(--ls-stone-moonstone-rgb); }
  .onyx { --stone: var(--ls-stone-onyx-rgb); }

  .plate {
    background: var(--ls-frame), var(--ls-sides), var(--ls-toplight), var(--ls-mist), var(--ls-plate-fall);
  }

  .deep {
    background: var(--ls-frame), var(--ls-sides), var(--ls-toplight), var(--ls-mist), var(--ls-plate-deep);
  }

  .lift {
    box-shadow: var(--ls-elevation);
  }

  /* The gold knot at the top left and, turned round, at the bottom right. It sits astride the plate's edge, and is
     the frame's, so it keeps its size at any UI scale (--uf). */
  .corner {
    position: absolute;
    top: calc(var(--uf) * -9);
    left: calc(var(--uf) * -9);
    width: calc(var(--uf) * 80);
    height: calc(var(--uf) * 80);
    pointer-events: none;
  }

  .corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -9);
    bottom: calc(var(--uf) * -9);
    transform: rotate(180deg);
  }

  /* The trim along the top edge and the foot, for a theme that draws its plates with lines in the knots' place
     (shared/themes/). The default theme draws neither. */
  .trim-crown,
  .trim-foot {
    display: none;
    position: absolute;
    left: 0;
    right: 0;
    pointer-events: none;
  }

  .trim-crown {
    top: 0;
  }

  .trim-foot {
    bottom: 0;
  }

  /* The heading's band: light from above, and from the left in the stone's colour. */
  header {
    display: flex;
    align-items: flex-end;
    flex: none;
    padding: var(--ls-s5) var(--ls-s5) var(--ls-s3);
    background:
      radial-gradient(ellipse 52% 180% at 0% 0%, rgba(var(--stone), .1), rgba(var(--stone), 0)),
      linear-gradient(180deg, rgba(255, 255, 255, .045), rgba(255, 255, 255, 0));
  }

  header.lit {
    background:
      radial-gradient(ellipse 58% 190% at 0% 0%, rgba(var(--stone), .26), rgba(var(--stone), 0)),
      linear-gradient(180deg, rgba(255, 255, 255, .045), rgba(255, 255, 255, 0));
  }

  .bare header {
    padding-left: 0;
    padding-right: 0;
    background: none;
  }

  .art {
    flex: none;
    margin: 0 var(--ls-s4) calc(var(--u) * -4) calc(var(--u) * 4);
  }

  .heading {
    flex: 1;
    min-width: 0;
  }

  .kicker {
    margin-bottom: calc(var(--u) * 2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .lit .kicker {
    color: rgb(var(--stone));
  }

  /* Two lines at most: a longer heading ends in an ellipsis. */
  h2 {
    display: -webkit-box;
    margin: 0;
    overflow: hidden;
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
  }

  .aside {
    flex: none;
    margin-left: var(--ls-s4);
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  /* The rule under the heading: it starts in the stone's colour and fades out to the right. */
  .under {
    position: relative;
    flex: none;
    height: 1px;
    background: linear-gradient(90deg, rgba(var(--stone), .75), rgba(255, 255, 255, .34) 34%, rgba(255, 255, 255, .12) 72%, rgba(255, 255, 255, 0));
  }

  /* The lodestar's mark, under the middle of the icon. */
  .pip {
    position: absolute;
    top: calc(var(--u) * -3);
    left: calc(var(--u) * 54.5);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--stone), .9), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
  }

  .body {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    padding: var(--ls-s5);
  }

  .bare .body {
    padding-left: 0;
    padding-right: 0;
  }

  .body.flush {
    padding: 0;
  }
</style>
