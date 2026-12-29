<script>
  // A character's portrait in a circle on a dark disc, with a thin silver rim, or square: the player's frame
  // (the HUD's PlayerFrame) and each follower's frame (FollowerFrame) draw it square. It fills the box it is given.
  //   src    their picture's address (portraitUrl), or '' for none yet: a silhouette, a beast's for an animal
  //   beast  an animal: the silhouette is a beast's head
  //   grey   the picture drawn grey and dim (a follower who isn't near)
  //   square a square picture, edge to edge, with no rim (a follower's frame)
  import { untrack } from 'svelte';

  let { src = '', beast = false, grey = false, square = false } = $props();

  // The pictures, as <img>s: the one drawn (ready), and the newest picture loading unseen behind it until it
  // has loaded, when it takes the old one's place. So the disc never goes blank between two pictures, and shows
  // the silhouette, not an empty disc, until its first one has loaded. Only the newest picture failing leaves
  // the silhouette; an older one failing changes nothing while the newest is on its way.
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

  // A person's head and shoulders; a beast's pricked ears and muzzle.
  const person = 'M50 24c-10 0-17 8-17 19s7 21 17 21 17-10 17-21-7-19-17-19zM20 100c2-18 14-30 30-30s28 12 30 30z';
  const animal = 'M30 30l6-14 9 12h10l9-12 6 14c3 5 4 10 4 16 0 14-10 26-24 26S26 60 26 46c0-6 1-11 4-16zM22 100c3-14 14-22 28-22s25 8 28 22z';
</script>

<div class="portrait" class:grey class:square>
  <div class="face">
    {#if !shown}
      <svg class="silhouette" class:beast viewBox="0 0 100 100" aria-hidden="true"><path d={beast ? animal : person} /></svg>
    {/if}
    {#each pictures as picture (picture.src)}
      <img class:waiting={!picture.ready} src={picture.src} alt="" onload={() => loaded(picture)} onerror={() => failed(picture)} />
    {/each}
  </div>
</div>

<style>
  .portrait {
    position: relative;
    width: 100%;
    height: 100%;
  }

  /* The picture's circle on a dark disc: live captures are already framed tightly on the face at 1.0x. */
  .face {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
    border-radius: 50%;
    background: radial-gradient(circle at 50% 35%, rgba(var(--ls-ink-rgb), .16), rgba(var(--ls-shadow-rgb), .85) 70%);
  }

  /* The rim: a thin silver line just outside the circle, over its edge. */
  .portrait::after {
    content: '';
    position: absolute;
    top: -1.5%;
    right: -1.5%;
    bottom: -1.5%;
    left: -1.5%;
    border: 1px solid rgba(255, 255, 255, .42);
    border-radius: 50%;
    pointer-events: none;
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

  /* A new picture, loading where it will be drawn. */
  .face img.waiting {
    visibility: hidden;
  }

  .silhouette path {
    fill: rgba(var(--ls-ink-rgb), .26);
  }

  .square .face {
    border-radius: 0;
  }

  .square::after {
    content: none;
  }

  .grey .face img {
    filter: grayscale(1) brightness(.7);
  }
</style>
