<script>
  // One follower's unit frame in the HUD's follower frame, with Unit frames as portraits:
  // a small card with a dim steel edge. Their portrait, square, and
  // under it their health and then their magicka, a slimmer bar, edge to edge. No name is drawn (it is the card's
  // name for a reader of the page). The bars are the player's (Gauge): its colours and the pale trail of what was
  // just lost, without the caps, each shaded top to bottom as a lit band. While this follower talks, with the
  // player or a line of their own (an idle, a comment), the edge turns warm gold and glows. A follower who isn't near is dimmed, their picture grey and
  // their bars empty: their health and magicka are not read.
  //   name     who they are, for the reader of the page (never drawn, never markup)
  //   src      their picture's address (portraitUrl), or '' for none yet: a silhouette, a beast's for an animal
  //   near     loaded in the player's cell: false dims the card and empties the bars
  //   hp, mp   health and magicka as shares, 0 to 1; not read while away
  //   beast    an animal: no magicka, so its health bar takes both bars' room
  //   talking  in conversation with the player, or speaking a line of their own
  // Every length is in the frame's unit, --fu (the HUD page sets it): the portrait 76 square, the health 9 and
  // the magicka 6 under it with a dark line between, all inside a one-pixel edge: 76 across, 92 tall.
  import Gauge from './Gauge.svelte';
  import Portrait from './Portrait.svelte';

  let { name = '', src = '', near = true, hp = 0, mp = 0, beast = false, talking = false } = $props();

  const share = (value) => Math.min(1, Math.max(0, Number(value) || 0));
  const bars = $derived([
    { tone: 'health', part: share(hp), thick: beast ? 16 : 9 },
    ...(beast ? [] : [{ tone: 'magicka', part: share(mp), thick: 6 }]),
  ]);
</script>

<div class="unitframe" class:away={!near} class:talking role="group" aria-label={name}>
  <div class="picture"><Portrait {src} {beast} grey={!near} square /></div>
  {#each bars as bar (bar.tone)}
    <div class="bar {bar.tone}" style:--thick="calc(var(--u) * {bar.thick})">
      {#if near}
        <Gauge value={Math.round(bar.part * 100)} max={100} tone={bar.tone} thick={bar.thick} label={`${name} ${bar.tone}`} />
      {:else}
        <div class="empty"></div>
      {/if}
    </div>
  {/each}
</div>

<style>
  /* In the frame's unit (the HUD page sets --fu): Gauge measures in --u, so --u is the frame's here. The card:
     dark stone, a dim steel edge only faintly lit from the upper left, so it sits in the world rather than on
     it (subtle silver edge), and a shadow under it. */
  .unitframe {
    --u: var(--fu);
    position: relative;
    display: flex;
    flex-direction: column;
    width: calc(var(--u) * 76);
    border: 1px solid transparent;
    background:
      linear-gradient(#14171c, #0b0c0f) padding-box,
      linear-gradient(135deg, #6b7380, #3d434c 45%, #1c1f24) border-box;
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 8) rgba(var(--ls-shadow-rgb), .75);
    transition: box-shadow var(--ls-t3) ease;
  }

  /* Talking: the edge warm gold, as the screen's tan caps, with a soft light round it. */
  .talking {
    background:
      linear-gradient(#14171c, #0b0c0f) padding-box,
      linear-gradient(135deg, #fbf0d0, #e0bd73 45%, #8a6a32) border-box;
    box-shadow:
      0 0 0 calc(var(--u) * 1.5) rgba(236, 200, 120, .95),
      0 0 calc(var(--u) * 6) calc(var(--u) * 1) rgba(240, 205, 130, .75),
      0 0 calc(var(--u) * 18) rgba(240, 200, 120, .5),
      0 calc(var(--u) * 2) calc(var(--u) * 8) rgba(var(--ls-shadow-rgb), .75);
  }

  .picture {
    width: calc(var(--u) * 76);
    height: calc(var(--u) * 76);
  }

  /* Each bar the card's width, a dark line above it. */
  .bar {
    border-top: 1px solid rgba(0, 0, 0, .85);
  }

  /* The Gauge edge to edge: no caps, no side room for them, no shadow of its own. */
  .bar :global(.gauge) {
    padding: 0;
  }

  .bar :global(.gauge::before),
  .bar :global(.gauge::after) {
    content: none;
  }

  .bar :global(.groove) {
    box-shadow: none;
  }

  /* Each bar shaded top to bottom, as a lit band: a bright edge along its top, its colour deepening to its
     foot, and a little lighter towards its leading edge. */
  .bar :global(.fill) {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .28), rgba(255, 255, 255, .06) 18%, rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .28)),
      linear-gradient(90deg, var(--deep), var(--base) 70%, var(--top));
  }

  /* Away: the grooves alone, their health and magicka not read. */
  .empty {
    height: var(--thick);
    background: rgba(8, 8, 10, .62);
  }

  /* Away, the card stays as it is, so it never turns to glass over snow; what is in it dims. */
  .picture,
  .bar {
    transition: opacity var(--ls-t3) ease;
  }

  .away .picture,
  .away .bar {
    opacity: .62;
  }
</style>
