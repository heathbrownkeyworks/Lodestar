<script>
  // Celestial Astrolabe loading spinner: SVG counterpart to data/Interface/loadwaitspinner.swf
  // (tools/spinner/build_loadwaitspinner.py), rendered on Lodestar's loading screen overlay so every
  // load screen (travel, save, new game) shows smooth 60 fps loading activity via Magelight's page thread.
  //
  // Ultralight-safe: every animated layer is its own stacked SVG animated strictly with CSS transform
  // and opacity keyframes (docs/ultralight-risks.md).
  let { size = 64 } = $props();

  const TAU = Math.PI * 2;
  const DEG = Math.PI / 180;
  const f = (n) => n.toFixed(2);

  function rot(pts, ang) {
    const c = Math.cos(ang);
    const s = Math.sin(ang);
    return pts.map(([x, y]) => [x * c - y * s, x * s + y * c]);
  }

  function poly(pts) {
    return pts.map(([x, y]) => `${f(x)},${f(y)}`).join(' ');
  }

  function diamond(rx, ry, cy = 0) {
    return [
      [0, -ry + cy],
      [rx, cy],
      [0, ry + cy],
      [-rx, cy],
    ];
  }

  // 8 antique-gold inward compass ticks (skipping the 4 cardinal finials).
  const outerR = 14.55;
  const tickHw = 0.25;
  const tickIn = outerR - 2.1;
  const tickOut = outerR - 0.45;
  const tickPad = 0.14;
  const ticks = [];
  for (let i = 0; i < 12; i++) {
    if (i % 3 === 0) continue;
    const ang = (i / 12) * TAU;
    const outline = rot(
      [
        [tickIn - tickPad, -(tickHw + tickPad)],
        [tickOut, -(tickHw + tickPad)],
        [tickOut, tickHw + tickPad],
        [tickIn - tickPad, tickHw + tickPad],
      ],
      ang,
    );
    const gold = rot(
      [
        [tickIn, -tickHw * 0.65],
        [tickOut, -tickHw],
        [tickOut, tickHw],
        [tickIn, tickHw * 0.65],
      ],
      ang,
    );
    ticks.push({ outline: poly(outline), gold: poly(gold) });
  }

  // 4 cardinal antique-gold & sapphire diamond finials (outermost tip at r = 16.40).
  const finials = [0, 1, 2, 3].map((i) => {
    const ang = i * Math.PI * 0.5;
    const cy = -outerR;
    return {
      outline: poly(rot(diamond(1.24, 1.85, cy), ang)),
      leftGold: poly(
        rot(
          [
            [0, -1.62 + cy],
            [0, 1.62 + cy],
            [-1.04, cy],
          ],
          ang,
        ),
      ),
      rightGold: poly(
        rot(
          [
            [0, -1.62 + cy],
            [1.04, cy],
            [0, 1.62 + cy],
          ],
          ang,
        ),
      ),
      sapOuter: poly(rot(diamond(0.54, 0.88, cy), ang)),
      sapCore: poly(rot(diamond(0.28, 0.46, cy), ang)),
    };
  });

  // Twin opposite tapered comet arcs (burnished gold & glacial sapphire).
  const trackR = 11.85;
  function buildComet(headAngle) {
    const span = Math.PI * 0.72;
    const steps = 28;
    const maxHw = 0.56;
    const tailAngle = headAngle - span;

    const outer = [];
    const inner = [];
    for (let i = 0; i <= steps; i++) {
      const t = i / steps;
      const a = tailAngle + span * t;
      const hw = maxHw * (0.08 + 0.92 * Math.pow(t, 0.85));
      const ca = Math.cos(a);
      const sa = Math.sin(a);
      outer.push([ca * (trackR + hw), sa * (trackR + hw)]);
      inner.push([ca * (trackR - hw), sa * (trackR - hw)]);
    }

    const hx = Math.cos(headAngle) * trackR;
    const hy = Math.sin(headAngle) * trackR;
    const tx = -Math.sin(headAngle);
    const ty = Math.cos(headAngle);
    const nx = Math.cos(headAngle);
    const ny = Math.sin(headAngle);
    const cap = [];
    for (let k = 1; k < 5; k++) {
      const phi = (k / 5) * Math.PI;
      cap.push([
        hx + (nx * Math.cos(phi) + tx * Math.sin(phi)) * maxHw,
        hy + (ny * Math.cos(phi) + ty * Math.sin(phi)) * maxHw,
      ]);
    }

    const ribbon = [...outer, ...cap, ...inner.reverse()];
    return {
      points: poly(ribbon),
      x1: f(Math.cos(tailAngle) * trackR),
      y1: f(Math.sin(tailAngle) * trackR),
      x2: f(hx),
      y2: f(hy),
      hx: f(hx),
      hy: f(hy),
    };
  }

  const goldComet = buildComet(-Math.PI * 0.5);
  const iceComet = buildComet(Math.PI * 0.5);

  // 4 diagonal secondary silver-steel blades.
  const bladeLen = 7.45;
  const bladeW = 2.15;
  const innerY = -1.3;
  const diagBlades = [0, 1, 2, 3].map((i) => {
    const ang = 45 * DEG + i * 90 * DEG;
    const tip = rot([[0, -bladeLen]], ang)[0];
    const leftEnd = rot([[-bladeW, -bladeW * 0.55]], ang)[0];
    const rightEnd = rot([[bladeW, -bladeW * 0.55]], ang)[0];
    return {
      id: i,
      outline: poly(
        rot(
          [
            [0, -(bladeLen + 0.36)],
            [bladeW + 0.28, -bladeW * 0.52],
            [0, 0],
            [-(bladeW + 0.28), -bladeW * 0.52],
          ],
          ang,
        ),
      ),
      left: poly(
        rot(
          [
            [0, -bladeLen],
            [0, innerY],
            [-bladeW, -bladeW * 0.58],
          ],
          ang,
        ),
      ),
      right: poly(
        rot(
          [
            [0, -bladeLen],
            [bladeW, -bladeW * 0.58],
            [0, innerY],
          ],
          ang,
        ),
      ),
      tipX: f(tip[0]),
      tipY: f(tip[1]),
      lx: f(leftEnd[0]),
      ly: f(leftEnd[1]),
      rx: f(rightEnd[0]),
      ry: f(rightEnd[1]),
    };
  });

  // 4 upright cardinal Lodestar arms + antique-gold central spine ridges.
  const starR = 10.65;
  const wingW = 2.55;
  const goldW = 0.92;
  const cardinalArms = [0, 1, 2, 3].map((i) => {
    const ang = i * Math.PI * 0.5;
    const tip = rot([[0, -starR]], ang)[0];
    const lw = rot([[-wingW, -2.6]], ang)[0];
    const rw = rot([[wingW, -2.6]], ang)[0];
    return {
      id: i,
      outline: poly(
        rot(
          [
            [0, -(starR + 0.42)],
            [wingW + 0.3, -2.7],
            [0, 0],
            [-(wingW + 0.3), -2.7],
          ],
          ang,
        ),
      ),
      left: poly(
        rot(
          [
            [0, -starR],
            [0, -2.05],
            [-wingW, -2.8],
          ],
          ang,
        ),
      ),
      right: poly(
        rot(
          [
            [0, -starR],
            [wingW, -2.8],
            [0, -2.05],
          ],
          ang,
        ),
      ),
      goldLeft: poly(
        rot(
          [
            [0, -starR * 0.94],
            [0, -1.75],
            [-goldW, -2.65],
          ],
          ang,
        ),
      ),
      goldRight: poly(
        rot(
          [
            [0, -starR * 0.94],
            [goldW, -2.65],
            [0, -1.75],
          ],
          ang,
        ),
      ),
      tipX: f(tip[0]),
      tipY: f(tip[1]),
      lx: f(lw[0]),
      ly: f(lw[1]),
      rx: f(rw[0]),
      ry: f(rw[1]),
    };
  });

  // Central sapphire gem, octagonal facet ring, and 4 cardinal gold clasps.
  const gemR = 2.95;
  const bezelR = gemR * 1.26;
  const octPts = [];
  for (let i = 0; i < 8; i++) {
    const a = (i / 8) * TAU + Math.PI / 8;
    octPts.push([Math.cos(a) * gemR * 0.62, Math.sin(a) * gemR * 0.62]);
  }
  const octRing = poly(octPts);

  const clasps = [0, 1, 2, 3].map((i) => {
    const ang = i * Math.PI * 0.5;
    return {
      outline: poly(
        rot(
          [
            [0, -gemR * 1.54],
            [gemR * 0.28, -gemR * 1.15],
            [0, -gemR * 0.84],
            [-gemR * 0.28, -gemR * 1.15],
          ],
          ang,
        ),
      ),
      gold: poly(
        rot(
          [
            [0, -gemR * 1.44],
            [gemR * 0.2, -gemR * 1.15],
            [0, -gemR * 0.92],
            [-gemR * 0.2, -gemR * 1.15],
          ],
          ang,
        ),
      ),
    };
  });

  // Crisp 4-ray white specular starlight gleam inside the sapphire heart.
  const glintV = poly(diamond(0.36, 2.65));
  const glintH = poly(diamond(2.65, 0.36));
</script>

<div
  class="astrolabe"
  role="status"
  aria-label="Loading"
  style:width="calc(var(--u) * {size})"
  style:height="calc(var(--u) * {size})"
>
  <!-- Layer 0: Soft dark grounding shadow so the emblem reads over bright art -->
  <svg class="layer" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      <radialGradient id="ls-astro-halo" cx="0" cy="0" r="16.4" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#05080c" stop-opacity="0.6" />
        <stop offset="72%" stop-color="#05080c" stop-opacity="0.27" />
        <stop offset="100%" stop-color="#05080c" stop-opacity="0" />
      </radialGradient>
    </defs>
    <circle cx="0" cy="0" r="16.4" fill="url(#ls-astro-halo)" />
  </svg>

  <!-- Layer 1: Slowly rotating graduated frosted-silver bezel, 8 gold ticks & 4 sapphire finials (12s CW) -->
  <svg class="layer bezel" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      <linearGradient id="ls-astro-rim" x1="-14.55" y1="-14.55" x2="14.55" y2="14.55" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#f0f6fc" />
        <stop offset="37%" stop-color="#9eabba" />
        <stop offset="69%" stop-color="#586676" />
        <stop offset="100%" stop-color="#dce6f2" />
      </linearGradient>
    </defs>
    <circle cx="0" cy="0" r="14.55" fill="none" stroke="rgba(10, 14, 20, 0.84)" stroke-width="1.7" />
    <circle cx="0" cy="0" r="14.55" fill="none" stroke="url(#ls-astro-rim)" stroke-width="1.12" />
    <circle cx="0" cy="0" r="14" fill="none" stroke="rgba(236, 244, 252, 0.45)" stroke-width="0.14" />
    {#each ticks as tick}
      <polygon points={tick.outline} fill="rgba(10, 14, 20, 0.75)" />
      <polygon points={tick.gold} fill="rgba(236, 198, 116, 0.94)" />
    {/each}
    {#each finials as fin}
      <polygon points={fin.outline} fill="rgba(10, 14, 20, 0.92)" />
      <polygon points={fin.leftGold} fill="#f6d68a" />
      <polygon points={fin.rightGold} fill="#b68430" />
      <polygon points={fin.sapOuter} fill="#2cb2f6" />
      <polygon points={fin.sapCore} fill="#c3f4ff" />
    {/each}
  </svg>

  <!-- Layer 2: Twin orbital comet arcs — burnished gold & glacial sapphire (2.2s CW) -->
  <svg class="layer comets" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      <linearGradient id="ls-astro-gold-arc" x1={goldComet.x1} y1={goldComet.y1} x2={goldComet.x2} y2={goldComet.y2} gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#f2ce80" stop-opacity="0" />
        <stop offset="30%" stop-color="#f2ce80" stop-opacity="0.26" />
        <stop offset="65%" stop-color="#f2ce80" stop-opacity="0.73" />
        <stop offset="100%" stop-color="#f2ce80" stop-opacity="0.96" />
      </linearGradient>
      <radialGradient id="ls-astro-gold-spark" cx={goldComet.hx} cy={goldComet.hy} r="2.05" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#ffffff" stop-opacity="0.94" />
        <stop offset="35%" stop-color="#f2ce80" stop-opacity="0.59" />
        <stop offset="100%" stop-color="#f2ce80" stop-opacity="0" />
      </radialGradient>
      <linearGradient id="ls-astro-ice-arc" x1={iceComet.x1} y1={iceComet.y1} x2={iceComet.x2} y2={iceComet.y2} gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#5cd6ff" stop-opacity="0" />
        <stop offset="30%" stop-color="#5cd6ff" stop-opacity="0.26" />
        <stop offset="65%" stop-color="#5cd6ff" stop-opacity="0.73" />
        <stop offset="100%" stop-color="#5cd6ff" stop-opacity="0.96" />
      </linearGradient>
      <radialGradient id="ls-astro-ice-spark" cx={iceComet.hx} cy={iceComet.hy} r="2.05" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#ffffff" stop-opacity="0.94" />
        <stop offset="35%" stop-color="#5cd6ff" stop-opacity="0.59" />
        <stop offset="100%" stop-color="#5cd6ff" stop-opacity="0" />
      </radialGradient>
    </defs>
    <circle cx="0" cy="0" r="11.85" fill="none" stroke="rgba(214, 224, 236, 0.165)" stroke-width="0.32" />
    <polygon points={goldComet.points} fill="url(#ls-astro-gold-arc)" />
    <circle cx={goldComet.hx} cy={goldComet.hy} r="2.05" fill="url(#ls-astro-gold-spark)" />
    <polygon points={iceComet.points} fill="url(#ls-astro-ice-arc)" />
    <circle cx={iceComet.hx} cy={iceComet.hy} r="2.05" fill="url(#ls-astro-ice-spark)" />
  </svg>

  <!-- Layer 3: Counter-rotating diagonal steel blades (9s CCW) -->
  <svg class="layer blades" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      {#each diagBlades as b}
        <linearGradient id="ls-astro-dl-{b.id}" x1={b.tipX} y1={b.tipY} x2={b.lx} y2={b.ly} gradientUnits="userSpaceOnUse">
          <stop offset="0%" stop-color="#f4f8fc" />
          <stop offset="55%" stop-color="#bacee2" />
          <stop offset="100%" stop-color="#78a8ce" />
        </linearGradient>
        <linearGradient id="ls-astro-dr-{b.id}" x1={b.tipX} y1={b.tipY} x2={b.rx} y2={b.ry} gradientUnits="userSpaceOnUse">
          <stop offset="0%" stop-color="#cedae8" />
          <stop offset="61%" stop-color="#768698" />
          <stop offset="100%" stop-color="#404c5c" />
        </linearGradient>
      {/each}
    </defs>
    {#each diagBlades as b}
      <polygon points={b.outline} fill="rgba(10, 14, 20, 0.88)" />
      <polygon points={b.left} fill="url(#ls-astro-dl-{b.id})" />
      <polygon points={b.right} fill="url(#ls-astro-dr-{b.id})" />
    {/each}
  </svg>

  <!-- Layer 4: Upright breathing 4-point Lodestar cross with gold bezel & sapphire heart (2.2s) -->
  <svg class="layer core" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      {#each cardinalArms as arm}
        <linearGradient id="ls-astro-cl-{arm.id}" x1={arm.tipX} y1={arm.tipY} x2={arm.lx} y2={arm.ly} gradientUnits="userSpaceOnUse">
          <stop offset="0%" stop-color="#ffffff" />
          <stop offset="47%" stop-color="#dae6f4" />
          <stop offset="100%" stop-color="#84b8e0" />
        </linearGradient>
        <linearGradient id="ls-astro-cr-{arm.id}" x1={arm.tipX} y1={arm.tipY} x2={arm.rx} y2={arm.ry} gradientUnits="userSpaceOnUse">
          <stop offset="0%" stop-color="#e0eaf5" />
          <stop offset="53%" stop-color="#8a9aac" />
          <stop offset="100%" stop-color="#4a586a" />
        </linearGradient>
      {/each}
      <linearGradient id="ls-astro-bezel" x1={f(-bezelR)} y1={f(-bezelR)} x2={f(bezelR)} y2={f(bezelR)} gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#fce4a4" />
        <stop offset="50%" stop-color="#c69238" />
        <stop offset="100%" stop-color="#6c4816" />
      </linearGradient>
      <radialGradient id="ls-astro-gem" cx={f(-gemR * 0.14)} cy={f(-gemR * 0.14)} r={f(gemR * 1.05)} gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#ffffff" />
        <stop offset="28%" stop-color="#90ecff" />
        <stop offset="69%" stop-color="#2496e8" />
        <stop offset="100%" stop-color="#0b3c82" />
      </radialGradient>
    </defs>
    {#each cardinalArms as arm}
      <polygon points={arm.outline} fill="rgba(10, 14, 20, 0.94)" />
      <polygon points={arm.left} fill="url(#ls-astro-cl-{arm.id})" />
      <polygon points={arm.right} fill="url(#ls-astro-cr-{arm.id})" />
      <polygon points={arm.goldLeft} fill="#f6da90" />
      <polygon points={arm.goldRight} fill="#ba8630" />
    {/each}
    <circle cx="0" cy="0" r={f(bezelR + 0.3)} fill="rgba(10, 14, 20, 0.92)" />
    <circle cx="0" cy="0" r={f(bezelR)} fill="url(#ls-astro-bezel)" />
    <circle cx="0" cy="0" r={f(gemR)} fill="url(#ls-astro-gem)" />
    <polygon points={octRing} fill="none" stroke="rgba(225, 248, 255, 0.65)" stroke-width="0.34" />
    {#each clasps as clasp}
      <polygon points={clasp.outline} fill="rgba(12, 16, 22, 0.84)" />
      <polygon points={clasp.gold} fill="#f6d88e" />
    {/each}
  </svg>

  <!-- Layer 5: Pulsing sapphire aura + 4-ray specular starlight gleam (2.2s) -->
  <svg class="layer flare" viewBox="-17.5 -17.5 35 35" aria-hidden="true">
    <defs>
      <radialGradient id="ls-astro-bloom" cx="0" cy="0" r="6.2" gradientUnits="userSpaceOnUse">
        <stop offset="0%" stop-color="#a5f0ff" stop-opacity="0.53" />
        <stop offset="43%" stop-color="#38b2f8" stop-opacity="0.22" />
        <stop offset="100%" stop-color="#145ab4" stop-opacity="0" />
      </radialGradient>
    </defs>
    <circle cx="0" cy="0" r="6.2" fill="url(#ls-astro-bloom)" />
    <polygon points={glintV} fill="rgba(255, 255, 255, 0.92)" />
    <polygon points={glintH} fill="rgba(255, 255, 255, 0.92)" />
  </svg>
</div>

<style>
  .astrolabe {
    position: relative;
    flex: none;
  }

  .layer {
    position: absolute;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    display: block;
  }

  .bezel {
    animation: ls-turn 12s linear infinite;
  }

  .comets {
    animation: ls-turn 2.2s linear infinite;
  }

  .blades {
    animation: astro-ccw 9s linear infinite;
  }

  .core {
    animation: astro-core 2.2s ease-in-out infinite;
  }

  .flare {
    animation: astro-flare 2.2s ease-in-out infinite;
  }

  @keyframes astro-ccw {
    to {
      transform: rotate(-360deg);
    }
  }

  @keyframes astro-core {
    0%, 100% {
      transform: scale(0.968);
    }
    50% {
      transform: scale(1.032);
    }
  }

  @keyframes astro-flare {
    0%, 100% {
      opacity: 0.62;
      transform: scale(0.86);
    }
    50% {
      opacity: 1;
      transform: scale(1.18);
    }
  }
</style>
