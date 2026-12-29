<script>
  // One of Lodestar's painted icons: a PNG in the mod's shared folder, cut from the masters by
  // tools/icons/sizes.py. The names are in art.js. size is in screen units.
  //   dim    for a row that cannot be chosen
  //   glow   a soft light behind it, in the colour of the stone it is set with
  //   lit    it is the chosen one: the light is full and the icon steps forward
  // The path is the one every view has to the shared folder, as for tokens.css.
  import { stones } from '../art.js';
  import { artBase } from '../paths.js';

  let { name, size = 32, dim = false, glow = false, lit = false } = $props();
</script>

<span class="art" class:dim class:lit style:width="calc(var(--u) * {size})" style:height="calc(var(--u) * {size})">
  {#if glow}<span class="glow {stones[name] ?? 'turquoise'}"></span>{/if}
  <img class="image" src="{artBase()}icons/{name}.png" alt="" draggable="false" />
</span>

<style>
  .art {
    position: relative;
    display: block;
    flex: none;
    transition: opacity var(--ls-t2) ease;
  }

  .image {
    position: relative;
    display: block;
    width: 100%;
    height: 100%;
    transition: transform var(--ls-t2) var(--ls-ease-spring);
  }

  .glow {
    --stone: var(--ls-stone-turquoise-rgb);
    position: absolute;
    top: -30%;
    left: -30%;
    width: 160%;
    height: 160%;
    background: radial-gradient(circle closest-side, rgba(var(--stone), .62), rgba(var(--stone), .2) 55%, rgba(var(--stone), 0));
    opacity: .55;
    transition: opacity var(--ls-t2) ease, transform var(--ls-t3) var(--ls-ease-out);
  }

  .ruby { --stone: var(--ls-stone-ruby-rgb); }
  .sapphire { --stone: var(--ls-stone-sapphire-rgb); }
  .emerald { --stone: var(--ls-stone-emerald-rgb); }
  .amethyst { --stone: var(--ls-stone-amethyst-rgb); }
  .amber { --stone: var(--ls-stone-amber-rgb); }
  .moonstone { --stone: var(--ls-stone-moonstone-rgb); }
  .onyx { --stone: var(--ls-stone-onyx-rgb); }

  .lit .glow {
    opacity: 1;
    transform: scale(1.18);
  }

  .lit .image {
    transform: scale(1.14);
  }

  .dim {
    opacity: .4;
  }
</style>
