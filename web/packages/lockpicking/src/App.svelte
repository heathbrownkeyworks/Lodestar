<script>
  import { onMount } from 'svelte';
  import { bridge, connectCore } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import Panel from '@lodestar/ui/Panel.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';

  const gemRgb = {
    novice: '62, 192, 112',
    apprentice: '78, 132, 242',
    adept: '64, 201, 190',
    expert: '168, 104, 234',
    master: '226, 66, 76',
  };

  let state = $state(null);
  let snapFlash = $state(false);
  let snapTimer = null;
  let lastBroken = 0;

  // High-frequency micro-tremor phase driven ONLY while actively straining against resistance
  let tremor = $state(0);

  onMount(() => {
    const off = bridge.onRaw('lockpicking', (raw) => {
      if (!raw) {
        state = null;
        lastBroken = 0;
        snapFlash = false;
        return;
      }
      try {
        const next = JSON.parse(raw);
        if (next && typeof next === 'object') {
          if (state && typeof next.broken === 'number' && next.broken > lastBroken) {
            snapFlash = true;
            if (snapTimer) clearTimeout(snapTimer);
            snapTimer = setTimeout(() => (snapFlash = false), 720);
          }
          lastBroken = next.broken ?? 0;
          state = next;
        }
      } catch {}
    });

    connectCore();
    return () => {
      off?.();
      if (snapTimer) clearTimeout(snapTimer);
    };
  });

  // Animate pick tremor ONLY while actively forcing the lock against resistance (straining).
  // Resting, moving the pick, or smoothly turning the cylinder keeps tremor at 0.
  const strainingActive = $derived(!!state && !state.unlocked && !!state.straining);

  $effect(() => {
    if (!strainingActive) {
      tremor = 0;
      return;
    }
    let raf = 0;
    let lastTs = performance.now();
    let elapsed = 0;
    const tick = (now) => {
      const dt = Math.min(0.05, Math.max(0.001, (now - lastTs) / 1000));
      lastTs = now;
      elapsed += dt;
      const s = state?.stress ?? 0;
      const skel = !!state?.skeletonKey;
      // Time-based frequency (Hz) so 60/120/240fps look identical:
      // gentle buzz at first resistance (~14 Hz, ±0.4°), escalating to rapid
      // desperate rattle (~24 Hz, ±2.8°) only as the pick approaches snapping.
      const intensity = skel ? 0.1 : Math.pow(Math.min(1, Math.max(0, s)), 1.35);
      const freq = 14 + intensity * 10;
      const amp = skel ? 0.45 : 0.4 + intensity * 2.5;
      const primary = Math.sin(elapsed * freq * Math.PI * 2);
      const harmonic = Math.sin(elapsed * (freq * 1.73) * Math.PI * 2) * 0.3;
      tremor = (primary + harmonic) * amp * 0.77;
      raf = requestAnimationFrame(tick);
    };
    raf = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(raf);
  });

  // Unified realistic vault door & lock hardware (same across every theme;
  // only the flanking HUD windows, top banner, and bottom hint bar follow the active theme)
  const assetDir = $derived(`${artBase()}lockpicking/`);
  const doorBgSrc = $derived(`${assetDir}door-bg.png`);
  const lockplateSrc = $derived(`${assetDir}lockplate.png`);
  const cylinderSrc = $derived(`${assetDir}cylinder.png`);
  const pickSrc = $derived(`${assetDir}${state?.skeletonKey ? 'skeleton-key' : 'pick'}.png`);
  const wrenchSrc = $derived(`${assetDir}wrench.png`);

  const gemName = $derived(state?.gem && gemRgb[state.gem] ? state.gem : 'adept');
  const stoneRgb = $derived(gemRgb[gemName] ?? gemRgb.adept);

  const pickAngle = $derived(state?.pickAngle ?? 0); // -90 .. +90 (0 = top)
  const lockAngle = $derived(state?.lockAngle ?? 0); // 0 .. 90
  const stress = $derived(state?.stress ?? 0);       // 0 .. 1
  const straining = $derived(!!state?.straining);
  const unlocked = $derived(!!state?.unlocked);
  const hide3D = $derived(state?.hide3D !== false);
  const showDegrees = $derived(state?.showDegrees !== false);

  // Pick visual angle: CSS 0deg points RIGHT, so -90deg points UP (Skyrim's pickAngle = 0)
  const pickRot = $derived(pickAngle - 90 + tremor);

  // Stress color interpolation: cool theme accent -> warm amber -> crimson
  const stressTone = $derived(
    unlocked ? 'var(--ls-gain)' : stress >= 0.72 ? '#e65a50' : stress >= 0.38 ? '#e5b25c' : `rgb(${stoneRgb})`,
  );

  // Calibrated engraved brass protractor geometry in 640x640 lockstage viewBox.
  // lockplate.png's inlaid antique-brass arch spans r = 192..254 and visual angle -79°..+79°.
  // Mapping Skyrim's pickAngle (-90°..+90°) onto visual angle (-66°..+66°) keeps all ticks,
  // engraved numerals (-90° .. +90°), and the brass pointer needle comfortably inside the recessed brass plate.
  const cx = 320;
  const cy = 320;
  const dialMaxVis = 66;
  const toVisDeg = (deg) => (deg / 90) * dialMaxVis;

  // Keep the pick tip seated dead-center inside the upper keyhole bore even as the cylinder rotates 0° -> 90°
  const boreOffset = $derived.by(() => {
    const rad = (lockAngle * Math.PI) / 180;
    const r = 1.8; // % of lock-stage above cylinder center (50%, 50%)
    return {
      left: 50 + Math.sin(rad) * r,
      top: 50 - Math.cos(rad) * r,
    };
  });

  const arcOuterR = 247;
  const arcInnerR = 198;
  const labelR = 213;

  function polar(r, visDeg) {
    const rad = ((visDeg - 90) * Math.PI) / 180;
    return {
      x: cx + Math.cos(rad) * r,
      y: cy + Math.sin(rad) * r,
    };
  }

  function arcPath(r, startVis, endVis) {
    const p1 = polar(r, startVis);
    const p2 = polar(r, endVis);
    return `M ${p1.x.toFixed(2)} ${p1.y.toFixed(2)} A ${r} ${r} 0 0 1 ${p2.x.toFixed(2)} ${p2.y.toFixed(2)}`;
  }

  const outerArcD = arcPath(arcOuterR, -dialMaxVis - 3, dialMaxVis + 3);
  const innerArcD = arcPath(arcInnerR, -dialMaxVis - 3, dialMaxVis + 3);
  const hybridArcD = arcPath(276, -90, 90);

  // 37 engraved brass ticks (every 5° from -90° to +90°)
  const ticks = Array.from({ length: 37 }, (_, i) => {
    const deg = -90 + i * 5;
    const visDeg = toVisDeg(deg);
    const major = deg % 15 === 0;
    const cardinal = deg % 45 === 0;
    const innerR = arcOuterR - (cardinal ? 18 : major ? 12 : 7);
    const p1 = polar(innerR, visDeg);
    const p2 = polar(arcOuterR, visDeg);
    const lbl = polar(labelR, visDeg);
    return {
      deg,
      visDeg,
      major,
      cardinal,
      x1: p1.x,
      y1: p1.y,
      x2: p2.x,
      y2: p2.y,
      lx: lbl.x,
      ly: lbl.y,
      label: deg === 0 ? '0°' : `${deg > 0 ? '+' : ''}${deg}°`,
    };
  });

  // Hybrid-mode ticks (true 180° arc around 3D Skyrim lock when hide3D=false)
  const hybridTicks = Array.from({ length: 37 }, (_, i) => {
    const deg = -90 + i * 5;
    const major = deg % 15 === 0;
    const cardinal = deg % 45 === 0;
    const p1 = polar(276 - (cardinal ? 14 : major ? 10 : 5), deg);
    const p2 = polar(276, deg);
    const lbl = polar(298, deg);
    return {
      deg,
      major,
      cardinal,
      x1: p1.x,
      y1: p1.y,
      x2: p2.x,
      y2: p2.y,
      lx: lbl.x,
      ly: lbl.y,
      label: deg === 0 ? '0°' : `${deg > 0 ? '+' : ''}${deg}°`,
    };
  });

  // Live mechanical brass pointer angle on the inlaid protractor
  const needleVisDeg = $derived(toVisDeg(pickAngle + tremor * 0.65));
  const hybridMarkerPos = $derived(polar(276, pickAngle));

  // Subtle turn-progress arc tucked right inside the cylinder bezel rim (0° -> 90°)
  const turnR = 166;
  const lockArcLen = 2 * Math.PI * turnR * 0.25;
  const lockArcDash = $derived((lockAngle / 90) * lockArcLen);
  const formattedDeg = $derived(pickAngle === 0 ? '0°' : `${pickAngle > 0 ? '+' : ''}${Math.round(pickAngle)}°`);
</script>

{#if state}
  <div class="stage-root" class:unlocked class:snap={snapFlash} style="--stone: {stoneRgb}; --stress-color: {stressTone};">
    {#if hide3D}
      <!-- Unified photorealistic Skyrim vault door backdrop -->
      <img src={doorBgSrc} alt="" class="door-bg" aria-hidden="true" />
      <div class="vignette" aria-hidden="true"></div>
    {:else}
      <!-- Hybrid mode: dimmed surround with clear center for Skyrim's 3D lock -->
      <div class="vignette hybrid" aria-hidden="true"></div>
    {/if}

    <!-- Top Difficulty Crest Header (Standard Lodestar Themed Banner) -->
    <header class="top-banner">
      <div class="banner-plate">
        <span class="wing left" aria-hidden="true"></span>
        <div class="banner-core">
          <div class="banner-kicker">
            <span class="gem-dot"></span>
            <span class="diff-label">{state.difficultyLabel} Lock</span>
            <span class="gem-dot"></span>
          </div>
          {#if state.target}
            <div class="target-name">{state.target}</div>
          {/if}
          {#if state.crime}
            <div class="crime-badge">TRESPASS / CRIME</div>
          {/if}
        </div>
        <span class="wing right" aria-hidden="true"></span>
      </div>
    </header>

    <!-- Main 3-Column Stage: Left Themed Card | Center Realistic Vault Lock | Right Themed Card -->
    <main class="arena">
      <!-- Left Card: Lockpicks & Pick Stress (Standard Lodestar Themed Panel) -->
      <div class="side-col left">
        <Panel kind="plate" title={state.skeletonKey ? 'Skeleton Key' : 'Lockpicks'} kicker="TOOLS">
          <div class="card-inner">
            <div class="tool-preview">
              <img src={pickSrc} alt="" class="tool-img" class:skel={state.skeletonKey} />
            </div>

            {#if state.skeletonKey}
              <div class="big-stat unbreakable">UNBREAKABLE</div>
              <div class="sub-stat">Daedric Artifact</div>
            {:else}
              <div class="big-stat" class:low={state.picks <= 2}>
                <span class="num">{state.picks}</span>
                <span class="unit">REMAINING</span>
              </div>
              {#if state.broken > 0}
                <div class="sub-stat warn">{state.broken} broken on this lock</div>
              {:else}
                <div class="sub-stat">Ready</div>
              {/if}
            {/if}

            <div class="divider"></div>

            <div class="meter-block">
              <div class="meter-head">
                <span class="m-label">PICK STRESS</span>
                <span class="m-val">{state.skeletonKey ? '0%' : `${Math.round(stress * 100)}%`}</span>
              </div>
              <div class="meter-track">
                <div
                  class="meter-fill stress-fill"
                  style:width="{state.skeletonKey ? 0 : Math.min(100, Math.round(stress * 100))}%"
                ></div>
              </div>
              <div class="stress-caption" class:danger={((straining && stress >= 0.65) || stress >= 0.72) && !state.skeletonKey}>
                {state.stressLabel}
              </div>
            </div>
          </div>
        </Panel>
      </div>

      <!-- Center: Unified Realistic Vault Door Lock Mechanism -->
      <section class="lock-stage" aria-label="Lock Mechanism">
        {#if hide3D}
          <!-- Grounded contact shadow anchoring the heavy steel lockplate onto the oak door -->
          <div class="plate-shadow" aria-hidden="true"></div>

          <!-- Dark jet-black backing behind keyhole interior -->
          <div class="keyhole-back" aria-hidden="true"></div>

          <!-- Rotating Inner Blued-Steel & Brass Keyhole Cylinder (0° -> 90°) -->
          <div class="cylinder-wrap" style:transform="rotate({lockAngle}deg)">
            <img src={cylinderSrc} alt="" class="cylinder-img" />
          </div>

          <!-- Stationary Chamfered Octagonal Blued-Steel Lockplate with Inlaid Brass Arch -->
          <img src={lockplateSrc} alt="" class="bezel-img" />

          <!-- Engraved Brass Vernier Scale + Mechanical Pointer Needle (overlaid directly on brass arch) -->
          <svg class="dial-svg" viewBox="0 0 640 640" aria-hidden="true">
            <defs>
              <linearGradient id="brass-needle-grad" x1="0" y1="0" x2="1" y2="0">
                <stop offset="0%" stop-color="#8b6528" />
                <stop offset="46%" stop-color="#f1d38a" />
                <stop offset="56%" stop-color="#c49546" />
                <stop offset="100%" stop-color="#5e4116" />
              </linearGradient>
              <radialGradient id="brass-pin-grad" cx="38%" cy="32%" r="65%">
                <stop offset="0%" stop-color="#f7dfa0" />
                <stop offset="55%" stop-color="#b4843a" />
                <stop offset="100%" stop-color="#4d3411" />
              </radialGradient>
            </defs>

            <!-- Subtle warm/emerald turn-progress arc tucked cleanly along cylinder recess -->
            {#if lockAngle > 0.5}
              <circle
                cx={cx}
                cy={cy}
                r={turnR}
                class="turn-arc"
                stroke-dasharray="{lockArcDash} 1400"
                transform="rotate(-90 {cx} {cy})"
              />
            {/if}

            {#if showDegrees}
              <!-- Engraved hairline borders on the inlaid antique-brass plate -->
              <path d={outerArcD} class="deg-arc engraved-arc" />
              <path d={innerArcD} class="engraved-arc inner" />

              {#each ticks as t}
                <line
                  x1={t.x1}
                  y1={t.y1}
                  x2={t.x2}
                  y2={t.y2}
                  class="engraved-tick"
                  class:major={t.major}
                  class:cardinal={t.cardinal}
                />
                {#if t.cardinal}
                  <text
                    x={t.lx}
                    y={t.ly}
                    class="engraved-label"
                    text-anchor="middle"
                    dominant-baseline="central"
                  >
                    {t.label}
                  </text>
                {/if}
              {/each}

              <!-- Mechanical machined antique-brass pointer needle tracking pickAngle -->
              <g transform="rotate({needleVisDeg} {cx} {cy})">
                <!-- Crisp directional contact shadow cast onto the brass plate -->
                <polygon
                  points="{cx + 3},{cy - 249} {cx + 8},{cy - 189} {cx + 3},{cy - 180} {cx - 2},{cy - 189}"
                  class="needle-shadow"
                />
                <!-- Tapered machined brass pointer blade -->
                <polygon
                  points="{cx},{cy - 251} {cx + 5.5},{cy - 191} {cx},{cy - 182} {cx - 5.5},{cy - 191}"
                  fill="url(#brass-needle-grad)"
                  stroke="#2a1c0a"
                  stroke-width="1"
                />
                <!-- Center specular ridge -->
                <line
                  x1={cx}
                  y1={cy - 248}
                  x2={cx}
                  y2={cy - 188}
                  stroke="rgba(255, 240, 196, 0.55)"
                  stroke-width="0.9"
                />
                <!-- Riveted pivot boss at inner edge of brass plate -->
                <circle
                  cx={cx}
                  cy={cy - 192}
                  r="6.2"
                  fill="url(#brass-pin-grad)"
                  stroke="#241708"
                  stroke-width="1.2"
                />
                <circle cx={cx} cy={cy - 192} r="2.1" fill="#2a1b0a" />
              </g>
            {/if}
          </svg>

          <!-- Tension Wrench orbiting with cylinder center so its tip stays locked in the lower keyhole ward -->
          <div class="wrench-rotor" style:transform="rotate({lockAngle}deg)">
            <div class="wrench-pivot">
              <img src={wrenchSrc} alt="" class="wrench-img" />
            </div>
          </div>

          <!-- Forged Lockpick / Skeleton Key pivoted directly inside the rotating upper keyhole bore -->
          <div
            class="pick-pivot"
            class:snapped={snapFlash}
            class:straining
            style:left="{boreOffset.left}%"
            style:top="{boreOffset.top}%"
            style:transform="rotate({pickRot}deg)"
          >
            <img src={pickSrc} alt="" class="pick-img" class:skel={state.skeletonKey} />
          </div>
        {:else}
          <!-- Hybrid mode: Skyrim's 3D lock shows in center; clean floating degree arc above -->
          <svg class="dial-svg" viewBox="0 0 640 640" aria-hidden="true">
            <circle
              cx={cx}
              cy={cy}
              r={turnR}
              class="turn-arc"
              stroke-dasharray="{lockArcDash} 1400"
              transform="rotate(-90 {cx} {cy})"
            />
            {#if showDegrees}
              <path d={hybridArcD} class="deg-arc hybrid-arc" />
              {#each hybridTicks as t}
                <line
                  x1={t.x1}
                  y1={t.y1}
                  x2={t.x2}
                  y2={t.y2}
                  class="hybrid-tick"
                  class:major={t.major}
                  class:cardinal={t.cardinal}
                />
                {#if t.major}
                  <text
                    x={t.lx}
                    y={t.ly}
                    class="hybrid-label"
                    class:cardinal={t.cardinal}
                    text-anchor="middle"
                    dominant-baseline="central"
                  >
                    {t.label}
                  </text>
                {/if}
              {/each}
              <g transform="translate({hybridMarkerPos.x}, {hybridMarkerPos.y}) rotate({pickAngle})">
                <circle r="11" class="angle-glow" />
                <polygon points="0,-9 6.5,0 0,9 -6.5,0" class="angle-diamond" />
              </g>
            {/if}
          </svg>
        {/if}

        <!-- Ephemeral Status Callouts -->
        {#if snapFlash}
          <div class="status-pop broken">LOCKPICK BROKEN</div>
        {/if}
        {#if unlocked}
          <div class="status-pop opened">UNLOCKED</div>
        {/if}
      </section>

      <!-- Right Card: Lockpicking Skill, XP & Active Perks (Standard Lodestar Themed Panel) -->
      <div class="side-col right">
        <Panel kind="plate" title="Lockpicking" kicker="SKILL">
          <div class="card-inner">
            <div class="skill-hero">
              <span class="skill-num">{state.skill}</span>
              {#if showDegrees}
                <span class="angle-chip" title="Current pick angle">{formattedDeg}</span>
              {/if}
            </div>

            <div class="meter-block">
              <div class="meter-head">
                <span class="m-label">XP TO {state.skill + 1}</span>
                <span class="m-val">{Math.round((state.xp ?? 0) * 100)}%</span>
              </div>
              <div class="meter-track">
                <div class="meter-fill xp-fill" style:width="{Math.min(100, Math.round((state.xp ?? 0) * 100))}%"></div>
              </div>
            </div>

            <div class="divider"></div>

            <div class="perks-block">
              <div class="m-label">ACTIVE PERKS</div>
              {#if state.perks?.length}
                <div class="perk-list">
                  {#each state.perks.slice(0, 4) as perk}
                    <span class="perk-pill">{perk}</span>
                  {/each}
                </div>
              {:else}
                <div class="sub-stat">No lockpicking perks active</div>
              {/if}
            </div>
          </div>
        </Panel>
      </div>
    </main>

    <!-- Bottom Hint Strip (Standard Lodestar Themed Bar) -->
    <footer class="bottom-bar">
      <div class="bar-rule"><span class="bar-pip"></span></div>
      <div class="hints-row">
        {#if state.gamepad}
          <span class="h-item"><KeyCap label="LS" pad /><span class="h-txt">Move Pick</span></span>
          <span class="h-dot"></span>
          <span class="h-item"><KeyCap label="RS" pad /><span class="h-txt">Turn Lock</span></span>
          <span class="h-dot"></span>
          <span class="h-item"><KeyCap label="B" pad /><span class="h-txt">Exit</span></span>
        {:else}
          <span class="h-item"><KeyCap label="Mouse" /><span class="h-txt">Move Pick</span></span>
          <span class="h-dot"></span>
          <span class="h-item"><KeyCap label="A" /><KeyCap label="D" /><span class="h-txt">Turn Lock</span></span>
          <span class="h-dot"></span>
          <span class="h-item"><KeyCap label="Tab" /><span class="h-txt">Exit</span></span>
        {/if}
      </div>
    </footer>
  </div>
{/if}

<style>
  :global(html, body) {
    margin: 0;
    padding: 0;
    width: 100%;
    height: 100%;
    overflow: hidden;
    background: transparent;
    user-select: none;
  }

  .stage-root {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    font-family: var(--ls-font);
    color: var(--ls-ink);
    pointer-events: none;
    animation: ls-fade var(--ls-t2) var(--ls-ease-out) both;
  }

  /* Full-bleed weathered Skyrim vault door backdrop */
  .door-bg {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    height: 100%;
    object-fit: cover;
    object-position: center top;
    z-index: 0;
    display: block;
  }

  /* Soft peripheral vignette over the vault door so themed HUD panels stay crisp and legible */
  .vignette {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: 1;
    background:
      radial-gradient(circle at 50% 50%, rgba(4, 5, 8, 0) 0%, rgba(4, 5, 8, .16) 44%, rgba(3, 4, 7, .58) 78%, rgba(2, 3, 5, .78) 100%),
      linear-gradient(180deg, rgba(2, 3, 5, .52) 0%, rgba(2, 3, 5, 0) 18%, rgba(2, 3, 5, 0) 82%, rgba(2, 3, 5, .64) 100%);
  }

  .vignette.hybrid {
    background:
      radial-gradient(circle at 50% 52%, rgba(5, 8, 12, 0) 0%, rgba(5, 8, 12, 0) 26%, rgba(4, 6, 10, .62) 56%, rgba(3, 4, 7, .82) 100%);
  }

  /* ===================== TOP HEADER CREST ===================== */
  .top-banner {
    position: relative;
    z-index: 4;
    display: flex;
    justify-content: center;
    padding-top: calc(var(--uf) * 28);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .banner-plate {
    display: flex;
    align-items: center;
  }

  .wing {
    width: calc(var(--u) * 110);
    height: 1px;
    background: linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .52));
  }

  .wing.right {
    background: linear-gradient(90deg, rgba(var(--ls-ink-rgb), .52), rgba(var(--ls-ink-rgb), 0));
  }

  .banner-core {
    position: relative;
    padding: calc(var(--u) * 10) calc(var(--u) * 34);
    text-align: center;
    background: var(--ls-plate-fall);
    border: 1px solid rgba(var(--ls-ink-rgb), .24);
    border-top-color: rgba(var(--stone), .75);
    border-radius: 0;
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 32) calc(var(--u) * -10) rgba(var(--stone), .55);
  }

  .banner-kicker {
    display: flex;
    align-items: center;
    justify-content: center;
  }

  .gem-dot {
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    background: rgb(var(--stone));
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) rgb(var(--stone));
  }

  .diff-label {
    margin: 0 calc(var(--u) * 14);
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 30);
    font-weight: var(--ls-heading-weight);
    letter-spacing: .18em;
    text-transform: uppercase;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 18) rgba(var(--stone), .55);
  }

  .target-name {
    margin-top: calc(var(--u) * 3);
    font-size: calc(var(--u) * 16);
    letter-spacing: .22em;
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .crime-badge {
    display: inline-block;
    margin-top: calc(var(--u) * 6);
    padding: calc(var(--u) * 2) calc(var(--u) * 10);
    border: 1px solid rgba(226, 66, 76, .75);
    background: rgba(120, 18, 24, .55);
    color: #ff9c98;
    font-size: calc(var(--u) * 12);
    font-weight: 600;
    letter-spacing: .2em;
  }

  /* ===================== 3-COLUMN ARENA ===================== */
  .arena {
    position: relative;
    z-index: 3;
    flex: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 0 calc(var(--uf) * 48);
  }

  .side-col {
    width: calc(var(--uf) * 320);
    flex: none;
    animation: ls-rise var(--ls-t2) var(--ls-ease-out) both;
  }

  .side-col.left {
    margin-right: calc(var(--uf) * 56);
  }

  .side-col.right {
    margin-left: calc(var(--uf) * 56);
  }

  .card-inner {
    padding: calc(var(--u) * 6) calc(var(--u) * 2);
  }

  .tool-preview {
    display: flex;
    align-items: center;
    justify-content: center;
    height: calc(var(--u) * 68);
    margin-bottom: calc(var(--u) * 10);
    padding: calc(var(--u) * 6);
    background: radial-gradient(ellipse 65% 75% at 50% 50%, rgba(var(--stone), .14), rgba(0, 0, 0, 0) 75%);
  }

  .tool-img {
    max-width: 92%;
    max-height: calc(var(--u) * 34);
    object-fit: contain;
    transform: rotate(-8deg);
  }

  .tool-img.skel {
    max-height: calc(var(--u) * 64);
  }

  .big-stat {
    display: flex;
    align-items: baseline;
    justify-content: center;
  }

  .big-stat .num {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 44);
    font-weight: 600;
    line-height: 1;
    color: var(--ls-ink);
    margin-right: calc(var(--u) * 10);
  }

  .big-stat.low .num {
    color: var(--ls-loss);
    text-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-loss-rgb), .55);
  }

  .big-stat .unit {
    font-size: calc(var(--u) * 14);
    letter-spacing: .18em;
    color: var(--ls-mute);
  }

  .big-stat.unbreakable {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 22);
    letter-spacing: .18em;
    color: #d6b6ff;
    text-shadow: 0 0 calc(var(--u) * 14) rgba(168, 104, 234, .65);
  }

  .sub-stat {
    margin-top: calc(var(--u) * 6);
    text-align: center;
    font-size: calc(var(--u) * 14);
    color: var(--ls-mute);
  }

  .sub-stat.warn {
    color: var(--ls-warm);
  }

  .divider {
    height: 1px;
    margin: calc(var(--u) * 16) 0;
    background: var(--ls-rule-soft);
  }

  .meter-block {
    margin-top: calc(var(--u) * 4);
  }

  .meter-head {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    margin-bottom: calc(var(--u) * 6);
  }

  .m-label {
    font-size: calc(var(--u) * 13);
    font-weight: 500;
    letter-spacing: .18em;
    color: var(--ls-mute);
  }

  .m-val {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 14);
    color: var(--ls-ink-2);
  }

  .meter-track {
    height: calc(var(--u) * 10);
    background: rgba(0, 0, 0, .65);
    border: 1px solid rgba(var(--ls-ink-rgb), .22);
    border-radius: var(--ls-radius);
    overflow: hidden;
  }

  .meter-fill {
    height: 100%;
    transition: width .08s linear;
  }

  .stress-fill {
    background: linear-gradient(90deg, rgba(var(--stone), .6), var(--stress-color));
    box-shadow: 0 0 calc(var(--u) * 12) var(--stress-color);
  }

  .xp-fill {
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .45), var(--ls-ice));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .5);
  }

  .stress-caption {
    margin-top: calc(var(--u) * 7);
    text-align: center;
    font-size: calc(var(--u) * 14);
    color: var(--ls-ink-2);
  }

  .stress-caption.danger {
    color: #ff8e88;
    font-weight: 600;
  }

  .skill-hero {
    display: flex;
    align-items: center;
    justify-content: center;
    margin: calc(var(--u) * 6) 0 calc(var(--u) * 14);
  }

  .skill-num {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 56);
    font-weight: 600;
    line-height: 1;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 20) rgba(var(--ls-ice-rgb), .4);
  }

  .angle-chip {
    margin-left: calc(var(--u) * 14);
    padding: calc(var(--u) * 3) calc(var(--u) * 9);
    border: 1px solid rgba(var(--stone), .55);
    background: rgba(var(--stone), .12);
    border-radius: var(--ls-radius);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 15);
    color: var(--ls-ink);
  }

  .perks-block {
    text-align: center;
  }

  .perk-list {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    margin-top: calc(var(--u) * 8);
  }

  .perk-pill {
    margin: calc(var(--u) * 3);
    padding: calc(var(--u) * 3) calc(var(--u) * 10);
    border: 1px solid rgba(var(--ls-ink-rgb), .24);
    background: rgba(255, 255, 255, .05);
    border-radius: var(--ls-radius);
    font-size: calc(var(--u) * 13);
    color: var(--ls-ink-2);
  }

  /* ===================== CENTER REALISTIC VAULT LOCK MECHANISM ===================== */
  .lock-stage {
    position: relative;
    width: calc(var(--uf) * 660);
    height: calc(var(--uf) * 660);
    flex: none;
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  /* Deep grounded ambient shadow cast by the heavy octagonal plate onto the vault door */
  .plate-shadow {
    position: absolute;
    left: 50%;
    top: 51.5%;
    width: 98%;
    height: 102%;
    transform: translate(-50%, -50%);
    border-radius: 26%;
    background: radial-gradient(ellipse 52% 52% at 50% 50%, rgba(0, 0, 0, .86) 0%, rgba(0, 0, 0, .62) 68%, rgba(0, 0, 0, 0) 100%);
    z-index: 1;
  }

  /* Solid jet-black cavity behind keyhole cutout */
  .keyhole-back {
    position: absolute;
    left: 50%;
    top: 50%;
    width: 48%;
    height: 48%;
    transform: translate(-50%, -50%);
    border-radius: 50%;
    background: radial-gradient(circle at 50% 45%, #050608, #010203 80%);
    z-index: 1;
  }

  /* Rotating Inner Blued-Steel & Brass Keyhole Cylinder */
  .cylinder-wrap {
    position: absolute;
    left: 50%;
    top: 50%;
    width: 54%;
    height: 54%;
    margin-left: -27%;
    margin-top: -27%;
    z-index: 2;
    transform-origin: 50% 50%;
    will-change: transform;
  }

  .cylinder-img {
    width: 100%;
    height: 100%;
    display: block;
    object-fit: contain;
  }

  /* Stationary Chamfered Octagonal Blued-Steel Lockplate */
  .bezel-img {
    position: absolute;
    left: 0;
    top: 0;
    width: 100%;
    height: 100%;
    z-index: 3;
    display: block;
    object-fit: contain;
  }

  /* Engraved Brass Protractor Scale & Mechanical Needle */
  .dial-svg {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    height: 100%;
    overflow: visible;
    z-index: 4;
  }

  .turn-arc {
    fill: none;
    stroke: #e4ba64;
    stroke-width: 3.5;
    stroke-linecap: round;
    stroke-opacity: .75;
  }

  .stage-root.unlocked .turn-arc {
    stroke: var(--ls-gain);
    stroke-opacity: .95;
  }

  .engraved-arc {
    fill: none;
    stroke: rgba(24, 15, 6, .76);
    stroke-width: 1.4;
  }

  .engraved-arc.inner {
    stroke: rgba(24, 15, 6, .58);
    stroke-width: 1.1;
  }

  .engraved-tick {
    stroke: rgba(24, 15, 6, .68);
    stroke-width: 1.15;
    stroke-linecap: round;
  }

  .engraved-tick.major {
    stroke: rgba(20, 12, 4, .82);
    stroke-width: 1.65;
  }

  .engraved-tick.cardinal {
    stroke: rgba(16, 10, 3, .92);
    stroke-width: 2.3;
  }

  .engraved-label {
    fill: #1b1207;
    font-family: var(--ls-font-display);
    font-size: 16.5px;
    font-weight: 700;
    letter-spacing: .04em;
  }

  .needle-shadow {
    fill: rgba(12, 8, 3, .52);
  }

  /* Hybrid mode floating arc styling */
  .hybrid-arc {
    fill: none;
    stroke: rgba(var(--ls-ink-rgb), .35);
    stroke-width: 1.5;
  }

  .hybrid-tick {
    stroke: rgba(var(--ls-ink-rgb), .32);
    stroke-width: 1;
  }

  .hybrid-tick.major {
    stroke: rgba(var(--ls-ink-rgb), .68);
    stroke-width: 1.5;
  }

  .hybrid-tick.cardinal {
    stroke: rgb(var(--stone));
    stroke-width: 2;
  }

  .hybrid-label {
    fill: var(--ls-mute);
    font-family: var(--ls-font-mono);
    font-size: 13px;
    font-weight: 500;
  }

  .hybrid-label.cardinal {
    fill: var(--ls-ink);
    font-weight: 600;
  }

  .angle-glow {
    fill: var(--stress-color);
    fill-opacity: .32;
  }

  .angle-diamond {
    fill: var(--stress-color);
    stroke: #ffffff;
    stroke-width: 1.5;
  }

  /* Tension Wrench orbiting around cylinder center so tip stays seated in lower keyhole ward */
  .wrench-rotor {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: 5;
    transform-origin: 50% 50%;
    will-change: transform;
  }

  .wrench-pivot {
    position: absolute;
    left: 50%;
    top: 53.9%;
    width: 60%;
    height: 6%;
    margin-top: -4.8%;
    margin-left: -1.1%;
    transform-origin: 2.8% 80%;
    transform: rotate(52deg);
  }

  .wrench-img {
    width: 100%;
    height: 100%;
    object-fit: contain;
    object-position: left center;
    display: block;
  }

  /* Forged Lockpick / Skeleton Key pivoted directly inside upper keyhole bore */
  .pick-pivot {
    position: absolute;
    left: 50%;
    top: 48.2%;
    width: 64%;
    height: 6.4%;
    margin-top: -3.0%;
    margin-left: -1.4%;
    transform-origin: 2.2% 47%;
    z-index: 6;
    will-change: transform;
  }

  .pick-pivot.snapped {
    opacity: .25;
  }

  .pick-img {
    width: 100%;
    height: 100%;
    object-fit: contain;
    object-position: left center;
    display: block;
  }

  .pick-img.skel {
    height: 315%;
    margin-top: -10.5%;
  }

  /* Ephemeral callout badges */
  .status-pop {
    position: absolute;
    left: 50%;
    bottom: calc(var(--u) * 14);
    transform: translateX(-50%);
    z-index: 10;
    padding: calc(var(--u) * 8) calc(var(--u) * 24);
    border-radius: var(--ls-radius);
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 20);
    font-weight: 600;
    letter-spacing: .22em;
    animation: ls-pop var(--ls-t2) var(--ls-ease-out) both;
  }

  .status-pop.broken {
    background: rgba(56, 12, 16, .92);
    border: 1px solid #e65a50;
    color: #ffb0aa;
    box-shadow: 0 0 calc(var(--u) * 24) rgba(230, 90, 80, .55);
  }

  .status-pop.opened {
    background: rgba(12, 36, 30, .92);
    border: 1px solid var(--ls-gain);
    color: #baffea;
    box-shadow: 0 0 calc(var(--u) * 28) rgba(127, 220, 192, .6);
  }

  /* ===================== BOTTOM CONTROL HINT BAR ===================== */
  .bottom-bar {
    position: relative;
    z-index: 4;
    padding: 0 calc(var(--uf) * 48) calc(var(--uf) * 22);
  }

  .bar-rule {
    position: relative;
    height: 1px;
    margin-bottom: calc(var(--u) * 12);
    background: var(--ls-rule);
  }

  .bar-pip {
    position: absolute;
    left: 50%;
    top: calc(var(--u) * -3.5);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-left: calc(var(--u) * -3.5);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .7);
  }

  .hints-row {
    display: flex;
    align-items: center;
    justify-content: center;
  }

  .h-item {
    display: inline-flex;
    align-items: center;
  }

  .h-txt {
    margin-left: calc(var(--u) * 8);
    font-size: calc(var(--u) * 16);
    letter-spacing: .12em;
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  .h-dot {
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 22);
    background: rgba(var(--ls-ink-rgb), .35);
    transform: rotate(45deg);
  }

  /* ===================== THEME FLOURISHES (STANDARD LODESTAR CHROME) ===================== */
  :global(html[data-theme="regal"]) .banner-core {
    border-color: rgba(230, 190, 115, .42);
    border-top-color: #e6be73;
  }

  :global(html[data-theme="regal"]) .gem-dot,
  :global(html[data-theme="regal"]) .bar-pip,
  :global(html[data-theme="regal"]) .h-dot {
    border-radius: 50%;
    transform: none;
  }

  :global(html[data-theme="obsidian"]) .banner-core {
    border-color: rgba(255, 255, 255, .32);
    border-top-color: #ffffff;
    border-radius: 0;
  }

  :global(html[data-theme="obsidian"]) .gem-dot {
    width: calc(var(--u) * 12);
    height: 2px;
    transform: none;
  }

  :global(html[data-theme="obsidian"]) .bar-pip {
    width: calc(var(--u) * 32);
    height: 2px;
    top: -1px;
    margin-left: calc(var(--u) * -16);
    transform: none;
  }

  :global(html[data-theme="frost"]) .banner-core {
    border: 0;
    border-top: 1px solid rgba(255, 255, 255, .7);
    border-left: 1px solid rgba(169, 212, 245, .65);
  }

  :global(html[data-theme="ostim"]) .banner-core {
    border-color: rgba(119, 158, 203, .42);
    border-top-color: #ffb6c1;
  }

  :global(html[data-theme="ostim"]) .gem-dot,
  :global(html[data-theme="ostim"]) .bar-pip {
    box-sizing: border-box;
    border: 1px solid #ffb6c1;
    background: #09080d;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(255, 182, 193, .85);
  }

  :global(html[data-theme="frost"]) .gem-dot {
    width: 2px;
    height: calc(var(--u) * 12);
    transform: none;
  }
</style>
