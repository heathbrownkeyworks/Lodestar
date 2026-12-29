<script>
  // The whole screen under a menu: the type every part inherits, and what lies between the menu and the
  // game's world. scrim darkens the world; ambient adds the aurora in the corners and the settling snow.
  // inline draws it where it stands in the page, one screen tall, for a sheet of the design.
  let { scrim = true, ambient = false, inline = false, children } = $props();
</script>

<div class="screen" class:inline>
  {#if scrim}<div class="layer scrim"></div>{/if}
  {#if ambient}
    <div class="layer aura"></div>
    <div class="layer snow"><div class="fall"></div></div>
  {/if}
  <div class="layer content">{@render children?.()}</div>
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  .screen {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    font-family: var(--ls-font);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    -webkit-font-smoothing: antialiased;
    user-select: none;
    -webkit-user-select: none;
    cursor: default;
  }

  .screen.inline {
    position: relative;
    height: 100vh;
    overflow: hidden;
  }

  .layer {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  /* Darker at the top and the foot, where the menu's own bars are. */
  .scrim {
    background:
      linear-gradient(180deg, rgba(4, 5, 7, .5), rgba(4, 5, 7, 0) 22%, rgba(4, 5, 7, 0) 74%, rgba(4, 5, 7, .62)),
      var(--ls-scrim);
    animation: ls-fade var(--ls-t3) ease both;
  }

  .aura {
    background: var(--ls-aura);
    animation: ls-fade var(--ls-t4) ease both;
  }

  .snow {
    overflow: hidden;
    opacity: .5;
    pointer-events: none;
  }

  /* One tile wider and taller than the screen, moving one tile down and to the left, for ever. */
  .fall {
    position: absolute;
    top: -420px;
    right: -210px;
    bottom: 0;
    left: 0;
    background:
      radial-gradient(circle at 16% 12%, #fff 0, #fff 1px, rgba(255, 255, 255, 0) 2.4px),
      radial-gradient(circle at 72% 31%, #fff 0, #fff .7px, rgba(255, 255, 255, 0) 1.8px),
      radial-gradient(circle at 41% 58%, #fff 0, #fff 1.3px, rgba(63, 214, 176, .26) 2.6px, rgba(63, 214, 176, 0) 6px),
      radial-gradient(circle at 86% 83%, #fff 0, #fff .8px, rgba(255, 255, 255, 0) 2px);
    background-size: 210px 420px;
    animation: ls-snow 34s linear infinite;
  }
</style>
