<script>
  // Theme-matched Main Menu atmospheric snow, dust, ash, and rolling mist (Skyrim, Regal, Obsidian, Frost).
  // Pure CSS GPU-composited layers (transform + opacity keyframes only: 100% Ultralight 2.0 safe, zero JS loop).
  let { dimmed = false } = $props();

  function mulberry32(seed) {
    let a = seed >>> 0;
    return () => {
      a = (a + 0x6d2b79f5) >>> 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  function makeLayer(count, seed, cfg) {
    const rand = mulberry32(seed);
    const out = [];
    for (let i = 0; i < count; i++) {
      const x = ((i + rand()) / count) * 124 - 10;
      const size = cfg.minSize + rand() * (cfg.maxSize - cfg.minSize);
      const dur = cfg.minDur + rand() * (cfg.maxDur - cfg.minDur);
      const delay = -(rand() * dur);
      const opacity = cfg.minAlpha + rand() * (cfg.maxAlpha - cfg.minAlpha);
      const accent = rand() < cfg.accentChance;
      const glint = cfg.glintChance ? rand() < cfg.glintChance : false;
      out.push({
        id: `${cfg.plane}-${i}`,
        x: x.toFixed(2),
        size: size.toFixed(1),
        dur: dur.toFixed(2),
        delay: delay.toFixed(2),
        opacity: opacity.toFixed(2),
        accent,
        glint,
      });
    }
    return out;
  }

  // Three parallax planes: fine distant flecks, crisp mid flakes, large soft foreground bokeh flurries.
  const far = makeLayer(64, 0x51a701, { plane: 'far', minSize: 2.8, maxSize: 4.8, minDur: 24, maxDur: 38, minAlpha: 0.52, maxAlpha: 0.86, accentChance: 0.30 });
  const mid = makeLayer(48, 0x9b421f, { plane: 'mid', minSize: 5.4, maxSize: 9.2, minDur: 13, maxDur: 22, minAlpha: 0.66, maxAlpha: 0.96, accentChance: 0.38, glintChance: 0.25 });
  const near = makeLayer(24, 0xc3e907, { plane: 'near', minSize: 12.0, maxSize: 22.0, minDur: 8, maxDur: 13, minAlpha: 0.36, maxAlpha: 0.68, accentChance: 0.45 });
</script>

<div class="atmo" class:dimmed aria-hidden="true">
  <!-- Upper atmospheric shimmer (aurora on Skyrim, sovereign sheen on Regal, frost veil on Frost) -->
  <div class="sky"></div>

  <!-- Rolling multi-layer low-lying mist banks replacing vanilla MistMenu fog -->
  <div class="mist mist-back"></div>
  <div class="mist mist-mid"></div>
  <div class="mist mist-front"></div>

  <!-- Far depth plane -->
  <div class="plane far">
    {#each far as p (p.id)}
      <span
        class="flake"
        class:accent={p.accent}
        style="left:{p.x}%;width:{p.size}px;height:{p.size}px;opacity:{p.opacity};animation-duration:{p.dur}s;animation-delay:{p.delay}s;"
      ></span>
    {/each}
  </div>

  <!-- Mid depth plane -->
  <div class="plane mid">
    {#each mid as p (p.id)}
      <span
        class="flake"
        class:accent={p.accent}
        class:glint={p.glint}
        style="left:{p.x}%;width:{p.size}px;height:{p.size}px;opacity:{p.opacity};animation-duration:{p.dur}s;animation-delay:{p.delay}s;"
      ></span>
    {/each}
  </div>

  <!-- Near foreground bokeh plane -->
  <div class="plane near">
    {#each near as p (p.id)}
      <span
        class="flake bokeh"
        class:accent={p.accent}
        style="left:{p.x}%;width:{p.size}px;height:{p.size}px;opacity:{p.opacity};animation-duration:{p.dur}s;animation-delay:{p.delay}s;"
      ></span>
    {/each}
  </div>
</div>

<style>
  /* Skyrim (Default): Northern snowfall, emerald-teal borealis glow above, cool rolling mountain mist below. */
  .atmo {
    --atmo-core: 255, 255, 255;
    --atmo-halo: 186, 228, 250;
    --atmo-accent: 88, 236, 208;
    --atmo-sky:
      radial-gradient(60% 42% at 26% 0%, rgba(63, 214, 176, .28), rgba(63, 214, 176, 0) 74%),
      radial-gradient(52% 38% at 74% 4%, rgba(122, 198, 242, .22), rgba(122, 198, 242, 0) 72%);
    --atmo-mist-a: rgba(186, 222, 244, .34);
    --atmo-mist-b: rgba(74, 214, 184, .18);
    --atmo-mist-c: rgba(220, 238, 250, .28);
    --atmo-mist-base: rgba(8, 14, 22, .42);
    --atmo-plane-alpha: 1;
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
    pointer-events: none;
    z-index: 0;
    transition: opacity var(--ls-t3) ease;
  }

  .atmo.dimmed {
    opacity: .32;
  }

  /* Regal: Gilded warm champagne-gold & ivory starlit dust drifting through deep velvet cathedral mist. */
  :global(html[data-theme='regal']) .atmo {
    --atmo-core: 255, 244, 210;
    --atmo-halo: 242, 192, 98;
    --atmo-accent: 255, 212, 118;
    --atmo-sky:
      radial-gradient(64% 42% at 50% 0%, rgba(240, 194, 106, .24), rgba(240, 194, 106, 0) 74%),
      radial-gradient(46% 34% at 18% 6%, rgba(214, 220, 232, .14), rgba(214, 220, 232, 0) 70%);
    --atmo-mist-a: rgba(232, 196, 130, .22);
    --atmo-mist-b: rgba(206, 214, 226, .16);
    --atmo-mist-c: rgba(248, 224, 174, .16);
    --atmo-mist-base: rgba(6, 5, 4, .56);
    --atmo-plane-alpha: .98;
  }

  /* Obsidian: Stark architectural monochrome squall — razor-white snow sparks & dark rolling charcoal smoke. */
  :global(html[data-theme='obsidian']) .atmo {
    --atmo-core: 255, 255, 255;
    --atmo-halo: 214, 216, 222;
    --atmo-accent: 22, 24, 28;
    --atmo-sky:
      radial-gradient(68% 42% at 50% 0%, rgba(0, 0, 0, .54), rgba(0, 0, 0, 0) 78%),
      radial-gradient(48% 32% at 84% 0%, rgba(255, 255, 255, .12), rgba(255, 255, 255, 0) 72%);
    --atmo-mist-a: rgba(10, 11, 14, .54);
    --atmo-mist-b: rgba(242, 244, 248, .18);
    --atmo-mist-c: rgba(16, 18, 22, .44);
    --atmo-mist-base: rgba(0, 0, 0, .62);
    --atmo-plane-alpha: .96;
  }

  /* Frost: Luminous glacial blizzard — brisk crystalline ice-blue flurries, sparkling frost stars, icy horizon veil. */
  :global(html[data-theme='frost']) .atmo {
    --atmo-core: 255, 255, 255;
    --atmo-halo: 132, 206, 255;
    --atmo-accent: 170, 228, 255;
    --atmo-sky:
      radial-gradient(68% 46% at 18% 0%, rgba(154, 214, 255, .36), rgba(154, 214, 255, 0) 74%),
      radial-gradient(56% 40% at 84% 0%, rgba(214, 242, 255, .26), rgba(214, 242, 255, 0) 70%);
    --atmo-mist-a: rgba(164, 218, 255, .38);
    --atmo-mist-b: rgba(236, 248, 255, .30);
    --atmo-mist-c: rgba(120, 194, 252, .32);
    --atmo-mist-base: rgba(10, 20, 36, .34);
    --atmo-plane-alpha: 1;
  }

  /* OStim: Nocturnal rose-quartz & twilight-blue starlit dust drifting through velvet dusk mist. */
  :global(html[data-theme='ostim']) .atmo {
    --atmo-core: 255, 244, 248;
    --atmo-halo: 119, 158, 203;
    --atmo-accent: 255, 182, 193;
    --atmo-sky:
      radial-gradient(64% 44% at 78% 0%, rgba(255, 182, 193, .24), rgba(255, 182, 193, 0) 74%),
      radial-gradient(56% 40% at 18% 4%, rgba(119, 158, 203, .28), rgba(119, 158, 203, 0) 72%);
    --atmo-mist-a: rgba(255, 182, 193, .22);
    --atmo-mist-b: rgba(119, 158, 203, .26);
    --atmo-mist-c: rgba(255, 206, 216, .16);
    --atmo-mist-base: rgba(9, 8, 13, .56);
    --atmo-plane-alpha: .98;
  }

  .sky {
    position: absolute;
    top: 0;
    right: 0;
    left: 0;
    height: 46%;
    background: var(--atmo-sky);
    animation: atmo-sky-breathe 22s ease-in-out infinite;
  }

  .mist {
    position: absolute;
    left: -22%;
    right: -22%;
    bottom: -12%;
    pointer-events: none;
  }

  .mist-back {
    height: 54%;
    background:
      linear-gradient(0deg, var(--atmo-mist-base), rgba(0, 0, 0, 0) 68%),
      radial-gradient(46% 62% at 22% 86%, var(--atmo-mist-a), rgba(0, 0, 0, 0) 72%),
      radial-gradient(44% 58% at 76% 90%, var(--atmo-mist-b), rgba(0, 0, 0, 0) 74%);
    animation: atmo-mist-a 36s ease-in-out infinite;
  }

  .mist-mid {
    height: 44%;
    background:
      radial-gradient(40% 60% at 48% 94%, var(--atmo-mist-c), rgba(0, 0, 0, 0) 70%),
      radial-gradient(36% 52% at 86% 84%, var(--atmo-mist-a), rgba(0, 0, 0, 0) 72%);
    animation: atmo-mist-b 26s ease-in-out infinite;
  }

  .mist-front {
    height: 32%;
    background:
      radial-gradient(34% 64% at 16% 98%, var(--atmo-mist-c), rgba(0, 0, 0, 0) 72%),
      radial-gradient(38% 60% at 64% 96%, var(--atmo-mist-a), rgba(0, 0, 0, 0) 70%);
    animation: atmo-mist-c 19s ease-in-out infinite;
  }

  .plane {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    opacity: var(--atmo-plane-alpha);
    will-change: transform;
  }

  .flake {
    position: absolute;
    top: -26px;
    border-radius: 50%;
    background: radial-gradient(
      circle at 50% 50%,
      rgba(var(--atmo-core), 1) 0%,
      rgba(var(--atmo-core), .92) 44%,
      rgba(var(--atmo-halo), .55) 72%,
      rgba(var(--atmo-halo), 0) 100%
    );
  }

  .flake.accent {
    background: radial-gradient(
      circle at 50% 50%,
      rgba(var(--atmo-core), 1) 0%,
      rgba(var(--atmo-accent), .88) 48%,
      rgba(var(--atmo-accent), 0) 100%
    );
  }

  /* Obsidian accent particles are dark charcoal ash embers contrasting against bright white snow sparks. */
  :global(html[data-theme='obsidian']) .flake.accent {
    border-radius: 30%;
    background: radial-gradient(
      circle at 50% 50%,
      rgba(16, 18, 22, .92) 0%,
      rgba(48, 52, 58, .72) 55%,
      rgba(48, 52, 58, 0) 100%
    );
  }

  /* Regal, Frost & OStim mid-plane star/crystal glints: brighter radial core without per-flake box-shadow. */
  :global(html[data-theme='regal']) .flake.glint,
  :global(html[data-theme='frost']) .flake.glint,
  :global(html[data-theme='ostim']) .flake.glint {
    background: radial-gradient(
      circle at 50% 50%,
      rgba(var(--atmo-core), 1) 0%,
      rgba(var(--atmo-core), .98) 32%,
      rgba(var(--atmo-accent), .86) 62%,
      rgba(var(--atmo-accent), 0) 100%
    );
  }

  .flake.bokeh {
    background: radial-gradient(
      circle at 50% 50%,
      rgba(var(--atmo-core), .72) 0%,
      rgba(var(--atmo-halo), .38) 38%,
      rgba(var(--atmo-halo), .12) 68%,
      rgba(var(--atmo-halo), 0) 100%
    );
  }

  .flake.bokeh.accent {
    background: radial-gradient(
      circle at 50% 50%,
      rgba(var(--atmo-core), .78) 0%,
      rgba(var(--atmo-accent), .46) 36%,
      rgba(var(--atmo-accent), .14) 68%,
      rgba(var(--atmo-accent), 0) 100%
    );
  }

  :global(html[data-theme='obsidian']) .flake.bokeh.accent {
    background: radial-gradient(
      circle at 50% 50%,
      rgba(12, 14, 18, .58) 0%,
      rgba(28, 30, 34, .26) 55%,
      rgba(28, 30, 34, 0) 100%
    );
  }

  .far .flake {
    animation-name: atmo-fall-far;
    animation-timing-function: linear;
    animation-iteration-count: infinite;
  }

  .mid .flake {
    animation-name: atmo-fall-mid;
    animation-timing-function: linear;
    animation-iteration-count: infinite;
  }

  .near .flake {
    animation-name: atmo-fall-near;
    animation-timing-function: linear;
    animation-iteration-count: infinite;
  }

  /* Regal & OStim motes float gently downward with graceful drift. */
  :global(html[data-theme='regal']) .far .flake,
  :global(html[data-theme='regal']) .mid .flake,
  :global(html[data-theme='ostim']) .far .flake,
  :global(html[data-theme='ostim']) .mid .flake {
    animation-name: atmo-drift-regal;
  }

  :global(html[data-theme='regal']) .near .flake,
  :global(html[data-theme='ostim']) .near .flake {
    animation-name: atmo-drift-regal-near;
  }

  /* Frost gets a sharper wind-swept alpine flurry. */
  :global(html[data-theme='frost']) .mid .flake {
    animation-name: atmo-fall-frost;
  }

  :global(html[data-theme='frost']) .near .flake {
    animation-name: atmo-fall-frost-near;
  }

  @keyframes atmo-fall-far {
    0% {
      transform: translate3d(0, -4vh, 0);
    }
    50% {
      transform: translate3d(-52px, 52vh, 0);
    }
    100% {
      transform: translate3d(-118px, 108vh, 0);
    }
  }

  @keyframes atmo-fall-mid {
    0% {
      transform: translate3d(0, -5vh, 0);
    }
    33% {
      transform: translate3d(-66px, 34vh, 0);
    }
    66% {
      transform: translate3d(-112px, 71vh, 0);
    }
    100% {
      transform: translate3d(-178px, 110vh, 0);
    }
  }

  @keyframes atmo-fall-near {
    0% {
      transform: translate3d(0, -6vh, 0);
    }
    50% {
      transform: translate3d(-140px, 54vh, 0);
    }
    100% {
      transform: translate3d(-280px, 112vh, 0);
    }
  }

  @keyframes atmo-drift-regal {
    0% {
      transform: translate3d(0, -4vh, 0);
    }
    35% {
      transform: translate3d(-20px, 34vh, 0);
    }
    70% {
      transform: translate3d(16px, 70vh, 0);
    }
    100% {
      transform: translate3d(-10px, 108vh, 0);
    }
  }

  @keyframes atmo-drift-regal-near {
    0% {
      transform: translate3d(0, -6vh, 0);
    }
    50% {
      transform: translate3d(-28px, 52vh, 0);
    }
    100% {
      transform: translate3d(14px, 110vh, 0);
    }
  }

  @keyframes atmo-fall-frost {
    0% {
      transform: translate3d(0, -5vh, 0) scaleX(1.25) rotate(-18deg);
    }
    50% {
      transform: translate3d(-135px, 54vh, 0) scaleX(1.25) rotate(-18deg);
    }
    100% {
      transform: translate3d(-270px, 110vh, 0) scaleX(1.25) rotate(-18deg);
    }
  }

  @keyframes atmo-fall-frost-near {
    0% {
      transform: translate3d(0, -6vh, 0) scaleX(1.35) rotate(-20deg);
    }
    50% {
      transform: translate3d(-200px, 54vh, 0) scaleX(1.35) rotate(-20deg);
    }
    100% {
      transform: translate3d(-400px, 112vh, 0) scaleX(1.35) rotate(-20deg);
    }
  }

  @keyframes atmo-sky-breathe {
    0% {
      opacity: .72;
      transform: translate3d(-2%, 0, 0);
    }
    50% {
      opacity: 1;
      transform: translate3d(2%, 0, 0);
    }
    100% {
      opacity: .72;
      transform: translate3d(-2%, 0, 0);
    }
  }

  @keyframes atmo-mist-a {
    0% {
      transform: translate3d(-4%, 0, 0);
      opacity: .76;
    }
    50% {
      transform: translate3d(5%, -2%, 0);
      opacity: 1;
    }
    100% {
      transform: translate3d(-4%, 0, 0);
      opacity: .76;
    }
  }

  @keyframes atmo-mist-b {
    0% {
      transform: translate3d(5%, 0, 0);
      opacity: .94;
    }
    50% {
      transform: translate3d(-5%, -2.5%, 0);
      opacity: .66;
    }
    100% {
      transform: translate3d(5%, 0, 0);
      opacity: .94;
    }
  }

  @keyframes atmo-mist-c {
    0% {
      transform: translate3d(-3%, 1%, 0);
      opacity: .64;
    }
    50% {
      transform: translate3d(4%, -1.5%, 0);
      opacity: .96;
    }
    100% {
      transform: translate3d(-3%, 1%, 0);
      opacity: .64;
    }
  }
</style>
