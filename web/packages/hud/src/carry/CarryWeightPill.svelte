<script>
  // Compact HUD carry-weight readout in Lodestar's translucent dark-stone style.
  //   carried, max  whole weight values
  //   ratio         0..1 fill ratio
  //   warn          at or above warning threshold
  //   over          over-encumbered (carried > max)
  //   still         player is standing still (fades out softly unless over-encumbered)
  import Art from '@lodestar/ui/Art.svelte';

  let { carried = 0, max = 300, ratio = 0, warn = false, over = false, still = false } = $props();

  const fill = $derived(Math.min(1, Math.max(0, Number.isFinite(ratio) ? ratio : max > 0 ? carried / max : 0)));
</script>

<div
  class="carry"
  class:warn
  class:over
  class:resting={still && !over}
  role="meter"
  aria-label={`Carry weight ${Math.round(carried)} of ${Math.round(max)}`}
  aria-valuemin="0"
  aria-valuemax={Math.max(1, Math.round(max))}
  aria-valuenow={Math.round(carried)}
>
  <span class="ico"><Art name="carry" size={24} glow={warn || over} /></span>
  <div class="body">
    <div class="nums">
      <span class="now">{Math.round(carried)}</span>
      <span class="sep">/</span>
      <span class="max">{Math.round(max)}</span>
    </div>
    <div class="track">
      <span class="fill" style:transform="scaleX({fill})"></span>
    </div>
  </div>
</div>

<style>
  .carry {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    min-width: calc(var(--u) * 124);
    padding: calc(var(--u) * 6) calc(var(--u) * 12) calc(var(--u) * 7) calc(var(--u) * 9);
    border: 1px solid rgba(var(--ls-gold-rgb), .32);
    border-radius: calc(var(--u) * 4);
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .06), rgba(255, 255, 255, 0) 45%),
      linear-gradient(180deg, rgba(24, 22, 18, .78), rgba(10, 9, 8, .82));
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 14) rgba(0, 0, 0, .55);
    text-shadow: 0 1px 2px rgba(0, 0, 0, .92);
    transition:
      opacity var(--ls-t3) var(--ls-ease-out),
      transform var(--ls-t4) var(--ls-ease-out),
      border-color var(--ls-t2) ease;
  }

  .carry.warn {
    border-color: rgba(var(--ls-stone-amber-rgb), .6);
  }

  .carry.over {
    border-color: rgba(var(--ls-stone-ruby-rgb), .82);
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 14) rgba(0, 0, 0, .55), 0 0 calc(var(--u) * 18) rgba(var(--ls-stone-ruby-rgb), .35);
  }

  .carry.resting {
    opacity: 0;
    transform: translateX(calc(var(--uf) * 10));
    transition:
      opacity 1.6s var(--ls-ease),
      transform 1.6s var(--ls-ease);
  }

  .ico {
    display: flex;
    align-items: center;
    flex: none;
  }

  .body {
    display: flex;
    flex-direction: column;
    flex: 1;
    gap: calc(var(--u) * 4);
    min-width: 0;
  }

  .nums {
    display: flex;
    align-items: baseline;
    justify-content: flex-end;
    gap: calc(var(--u) * 3);
    font-family: var(--ls-font-mono);
    font-variant-numeric: tabular-nums;
    line-height: 1;
  }

  .now {
    font-size: calc(var(--u) * 14);
    font-weight: 600;
    color: var(--ls-ink);
  }

  .warn .now {
    color: #f2c77e;
  }

  .over .now {
    color: var(--ls-loss);
  }

  .sep,
  .max {
    font-size: calc(var(--u) * 12);
    color: var(--ls-mute);
  }

  .track {
    position: relative;
    height: calc(var(--u) * 3);
    min-height: 2px;
    background: rgba(255, 255, 255, .12);
    overflow: hidden;
  }

  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: 0 50%;
    background: rgba(var(--ls-ice-rgb), .85);
    transition: transform .18s ease-out, background-color .18s ease;
  }

  .warn .fill {
    background: rgb(var(--ls-stone-amber-rgb));
  }

  .over .fill {
    background: rgb(var(--ls-stone-ruby-rgb));
  }
</style>
