<script>
  // True Directional Movement (TDM) target-lock reticle: a Lodestar diamond framed by four angled brackets
  // and a hairline ring, anchored on the locked actor's torso in world space.
  //   tone    'foe' (ruby core + gold frame), 'friend' (emerald), or 'calm' (ice)
  //   scale   distance scale from the plugin (0.72..1.15)
  let { tone = 'foe', scale = 1 } = $props();

  const clamped = $derived(Math.min(1.25, Math.max(0.6, Number.isFinite(scale) ? scale : 1)));
</script>

<div class="target-lock {tone}" style:transform="scale({clamped})">
  <div class="ring">
    <svg viewBox="0 0 64 64" aria-hidden="true">
      <!-- Dark backing strokes keep the reticle razor-sharp over snow, fire, and dungeons alike. -->
      <circle class="halo" cx="32" cy="32" r="15" />
      <path class="halo" d="M22 10 L10 10 L10 22 M42 10 L54 10 L54 22 M54 42 L54 54 L42 54 M22 54 L10 54 L10 42" />
      <circle class="arc" cx="32" cy="32" r="15" />
      <path class="bracket" d="M22 10 L10 10 L10 22 M42 10 L54 10 L54 22 M54 42 L54 54 L42 54 M22 54 L10 54 L10 42" />
    </svg>
    <span class="core"></span>
  </div>
</div>

<style>
  .target-lock {
    --tone: var(--ls-stone-ruby-rgb);
    position: absolute;
    top: 0;
    left: 0;
    width: calc(var(--u) * 64);
    height: calc(var(--u) * 64);
    margin: calc(var(--u) * -32) 0 0 calc(var(--u) * -32);
    transform-origin: 50% 50%;
    pointer-events: none;
  }

  .friend {
    --tone: var(--ls-stone-emerald-rgb);
  }

  .calm {
    --tone: var(--ls-ice-rgb);
  }

  .ring {
    position: relative;
    width: 100%;
    height: 100%;
    animation: lock-in .18s cubic-bezier(.16, 1, .3, 1);
  }

  svg {
    display: block;
    width: 100%;
    height: 100%;
    overflow: visible;
    transform: rotate(45deg);
  }

  .halo {
    fill: none;
    stroke: rgba(var(--ls-shadow-rgb), .78);
    stroke-width: 4;
    stroke-linecap: square;
    stroke-linejoin: miter;
  }

  .arc {
    fill: none;
    stroke: rgba(var(--ls-gold-rgb), .55);
    stroke-width: 1.4;
  }

  .bracket {
    fill: none;
    stroke: var(--ls-gold-ink);
    stroke-width: 2;
    stroke-linecap: square;
    stroke-linejoin: miter;
  }

  .core {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin: calc(var(--u) * -4) 0 0 calc(var(--u) * -4);
    background: linear-gradient(135deg, #ffffff, rgb(var(--tone)) 55%, rgba(var(--ls-shadow-rgb), .5));
    box-shadow:
      0 0 calc(var(--u) * 10) rgba(var(--tone), .95),
      0 0 3px 1px rgba(var(--ls-shadow-rgb), .9);
    transform: rotate(45deg);
  }

  @keyframes lock-in {
    from {
      opacity: 0;
      transform: scale(1.45) rotate(14deg);
    }
    to {
      opacity: 1;
      transform: scale(1) rotate(0deg);
    }
  }
</style>
