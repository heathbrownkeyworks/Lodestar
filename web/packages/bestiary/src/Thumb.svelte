<script>
  // A creature's picture, small, in its row of the list: asked for as the row is drawn, and a quiet mark until it
  // has come, or when there is none.
  //   key    the picture's path, or '' when the creature has none
  //   url    what the plugin answered: a URL, null for none, undefined while it is coming
  //   ask    (key): asks the plugin for it; asking twice is the asker's to stop
  //   lit    the row is the chosen one
  import Icon from '@lodestar/ui/Icon.svelte';

  let { key = '', url, ask, lit = false } = $props();

  $effect(() => {
    if (key && url === undefined) ask(key);
  });
</script>

<span class="thumb" class:lit>
  {#if url}
    <img src={url} alt="" draggable="false" />
  {:else}
    <span class="none"><Icon name="eye" size={18} /></span>
  {/if}
</span>

<style>
  /* A round of soft light, the creature standing in it. */
  .thumb {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 52);
    height: calc(var(--u) * 52);
    border-radius: 50%;
    background: radial-gradient(circle at 50% 60%, rgba(var(--ls-ice-rgb), .16), rgba(var(--ls-ice-rgb), 0) 70%);
    transition: background var(--ls-t2) ease;
  }

  .thumb.lit {
    background: radial-gradient(circle at 50% 60%, rgba(var(--ls-ice-rgb), .32), rgba(var(--ls-ice-rgb), 0) 72%);
  }

  img {
    width: calc(var(--u) * 56);
    height: calc(var(--u) * 56);
    object-fit: contain;
    filter: drop-shadow(0 calc(var(--u) * 2) calc(var(--u) * 3) rgba(0, 0, 0, .8));
  }

  .none {
    display: flex;
    color: var(--ls-mute);
    opacity: .5;
  }
</style>
