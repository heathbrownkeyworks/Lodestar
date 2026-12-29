<script>
  // The brush in hand seen from the side: how far it reaches (radius), how hard it pushes (strength) and how
  // softly its edge fades (falloff), as one curve over the surface. A mask brush has no strength or falloff:
  // it is drawn as a flat disc as wide as its radius. A picture of the grooves, not skee's exact formula.
  //   brush   { type, radius, strength, falloff } as the editor has them
  let { brush } = $props();

  const W = 240;
  const H = 64;
  const BASE = 58;

  // Strength runs over three orders of size (0.001 to 1): it is drawn on a scale of its orders.
  const orders = (range) => (range && range.max > range.min && range.min > 0 ? Math.min(1, Math.max(0, Math.log(range.value / range.min) / Math.log(range.max / range.min))) : share(range));
  const share = (range) => (range && range.max > range.min ? Math.min(1, Math.max(0, (range.value - range.min) / (range.max - range.min))) : 0);

  const shape = $derived.by(() => {
    if (!brush) return null;
    const reach = 12 + share(brush.radius) * (W / 2 - 22);
    const mask = !(brush.strength?.max > 0);
    const tall = mask ? 26 : 10 + 42 * orders(brush.strength);
    const power = mask ? 0.08 : 0.45 + 3 * share(brush.falloff);
    const points = [];
    for (let i = 0; i <= 48; i += 1) {
      const t = i / 24 - 1; // -1 to 1 across the reach
      const weight = Math.pow(Math.max(0, 1 - t * t), power);
      points.push(`${(W / 2 + t * reach).toFixed(1)} ${(BASE - weight * tall).toFixed(1)}`);
    }
    const line = `M${points.join('L')}`;
    return { reach, line, area: `M${(W / 2 - reach).toFixed(1)} ${BASE}L${points.join('L')}L${(W / 2 + reach).toFixed(1)} ${BASE}Z` };
  });
</script>

{#if shape}
  <svg class="profile" viewBox="0 0 {W} {H}" preserveAspectRatio="none" aria-hidden="true">
    <defs>
      <linearGradient id="sculpt-profile-fill" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0" stop-color="rgb(169, 212, 245)" stop-opacity=".34" />
        <stop offset="1" stop-color="rgb(169, 212, 245)" stop-opacity="0" />
      </linearGradient>
    </defs>
    <path class="surface" d="M0 {BASE}H{W}" />
    <path class="edge" d="M{W / 2 - shape.reach} {BASE + 4}V8M{W / 2 + shape.reach} {BASE + 4}V8" />
    <path class="area" d={shape.area} />
    <path class="line" d={shape.line} />
    <path class="middle" d="M{W / 2} {BASE + 4}V4" />
  </svg>
{/if}

<style>
  .profile {
    display: block;
    width: 100%;
    height: calc(var(--u) * 64);
    overflow: visible;
  }

  path {
    fill: none;
    vector-effect: non-scaling-stroke;
  }

  .surface {
    stroke: rgba(255, 255, 255, .3);
    stroke-width: 1;
  }

  .edge {
    stroke: rgba(var(--ls-ice-rgb), .28);
    stroke-width: 1;
    stroke-dasharray: 3 4;
  }

  .middle {
    stroke: rgba(255, 255, 255, .12);
    stroke-width: 1;
  }

  .area {
    fill: url(#sculpt-profile-fill);
  }

  .line {
    stroke: var(--ls-ice);
    stroke-width: 1.6;
    stroke-linejoin: round;
  }
</style>
