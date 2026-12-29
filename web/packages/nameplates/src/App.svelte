<script>
  // Nameplates: a plate over the head of every enemy, of anyone fighting, and of whoever the crosshair is on.
  // The plugin sends every plate on 'plates' as JSON, each frame that one of them moved or changed, and an
  // empty text when it hides the view (docs/contracts/nameplates.md). A plate's place is a share of this
  // page's own box, so the page knows no resolution. The page sends nothing.
  //
  // A plate keeps its element for as long as its actor has one, and is moved by transform alone, with no
  // transition: it stands where the last message put it. It fades in when it comes and out when it goes.
  import { onMount } from 'svelte';
  import { bridge, connectCore } from '@lodestar/ui';
  import Nameplate from '@lodestar/ui/Nameplate.svelte';

  const LEAVE_MS = 160; // a plate that has gone fades for this long, and then its element goes too

  // The plates drawn, in the order they came: { i, x, y, s, h, t, n, l, a, f, gone, goneAt }.
  // i the actor's id; x, y where the plate's point is, 0 to 1 from the left and the top; s its size; h its
  // health, 0 to 1; t its tone; n and l its name and level; a aimed at; f far off, the bar alone.
  let plates = $state([]);
  const byId = new Map();

  // The page's box in pixels: the plates' shares are of this.
  let root;
  let box = $state({ w: 0, h: 0 });
  function measure() {
    box.w = root?.clientWidth ?? 0;
    box.h = root?.clientHeight ?? 0;
  }

  bridge.onRaw('plates', (raw) => {
    // The view is hidden: nothing is left to fade.
    if (!raw) {
      plates = [];
      byId.clear();
      return;
    }
    if (!box.w || !box.h) measure();

    const here = new Set();
    for (const row of JSON.parse(raw)) {
      here.add(row.i);
      let plate = byId.get(row.i);
      if (!plate) {
        plates.push({ i: row.i, gone: false, goneAt: 0 });
        plate = plates[plates.length - 1];
        byId.set(row.i, plate);
      }
      plate.x = row.x;
      plate.y = row.y;
      plate.s = row.s;
      plate.h = row.h;
      plate.t = row.t;
      plate.n = row.n ?? '';
      plate.l = row.l ?? '';
      plate.a = !!row.a;
      plate.f = !!row.f;
      plate.sp = typeof row.sp === 'number' ? row.sp : null;
      plate.sc = row.sc ?? '';
      plate.sf = typeof row.sf === 'number' ? row.sf : 0;
      plate.sl = !!row.sl;
      plate.hc = row.hc ?? '';
      plate.hf = typeof row.hf === 'number' ? row.hf : 0;
      plate.hl = !!row.hl;
      plate.gone = false;
    }

    let left = false;
    for (const plate of plates) {
      if (plate.gone || here.has(plate.i)) continue;
      plate.gone = true;
      plate.goneAt = performance.now();
      left = true;
    }
    if (left) setTimeout(sweep, LEAVE_MS + 20);
  });

  // Takes out the plates that have faded.
  function sweep() {
    const now = performance.now();
    for (let at = plates.length - 1; at >= 0; at--) {
      const plate = plates[at];
      if (!plate.gone || now - plate.goneAt < LEAVE_MS) continue;
      byId.delete(plate.i);
      plates.splice(at, 1);
    }
  }

  // Whole tenths of a pixel: a plate that has not moved writes no new style.
  const px = (share, of) => Math.round(share * of * 10) / 10;

  onMount(() => {
    measure();
    window.addEventListener('resize', measure);
    connectCore();
    return () => window.removeEventListener('resize', measure);
  });
</script>

<div class="world" bind:this={root}>
  {#each plates as plate (plate.i)}
    <!-- The nearer plate lies over the farther, and the aimed one over all. -->
    <div
      class="at"
      class:gone={plate.gone}
      data-plate={plate.i}
      style:transform="translate({px(plate.x, box.w)}px, {px(plate.y, box.h)}px)"
      style:z-index={Math.round(plate.s * 100) + (plate.a ? 1000 : 0)}
    >
      <div class="plate" style:transform="translateX(-50%) scale({plate.s})">
        <Nameplate
          name={plate.n}
          level={plate.l}
          value={plate.h}
          max={1}
          was={plate.h}
          tone={plate.t}
          aimed={plate.a}
          far={plate.f}
          healthColor={plate.hc}
          healthFlash={plate.hf}
          healthFlashLong={plate.hl}
          special={plate.sp}
          specialColor={plate.sc}
          specialFlash={plate.sf}
          specialFlashLong={plate.sl}
        />
      </div>
    </div>
  {/each}
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* The page's box: the screen. Every length of a plate is in units of a 1080-line screen at the UI's scale:
     a plate is what is drawn, not a frame. */
  .world {
    --uf: calc(100vh / 1080);
    --u: calc(var(--uf) * var(--ls-scale, .8));
    position: fixed;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: hidden;
    pointer-events: none;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
  }

  /* A plate's point on the screen: a box of no size, so that moving it dirties only the plate. */
  .at {
    position: absolute;
    top: 0;
    left: 0;
    width: 0;
    height: 0;
    opacity: 1;
    transition: opacity .15s linear;
    animation: arrive .15s ease-out;
  }

  .at.gone {
    opacity: 0;
  }

  /* The plate stands on its point: its foot's middle is there, and it grows and shrinks about it. */
  .plate {
    position: absolute;
    bottom: 0;
    left: 0;
    transform-origin: 50% 100%;
  }

  @keyframes arrive {
    from {
      opacity: 0;
    }
  }
</style>
