<script>
  // Chalkline follower row: portrait-free editorial wireframe matching Chalkline's player frame.
  // A 2px left spine signals state at a glance (warm gold + glow when talking, crimson at low HP),
  // with uppercase follower name, compact HP% or AWAY status, and razor-thin Health & Magicka hairlines.
  import Hairline from '../player/Hairline.svelte';

  let { name = '', near = true, hp = 0, mp = 0, beast = false, talking = false, compact = false } = $props();

  const share = (value) => Math.min(1, Math.max(0, Number(value) || 0));
  const hpPart = $derived(share(hp));
  const mpPart = $derived(share(mp));
  const hpPct = $derived(Math.round(hpPart * 100));
  const mpPct = $derived(Math.round(mpPart * 100));
  const lowHp = $derived(near && hpPart > 0 && hpPart <= 0.25);
</script>

<div class="unitframe chalkline" class:compact class:away={!near} class:talking class:lowhp={lowHp} role="group" aria-label={name}>
  <div class="spine" aria-hidden="true"></div>
  <div class="head">
    <span class="name">{name}</span>
    <span class="stat">{near ? `${hpPct}%` : 'AWAY'}</span>
  </div>
  <div class="bars">
    <div class="bar health">
      {#if near}
        <Hairline value={hpPct} max={100} tone="health" thick={beast ? 5 : 3.8} minPx={3} midTick lowPip label={`${name} health`} />
      {:else}
        <div class="empty" style:height="calc(var(--u) * {beast ? 5 : 3.8})"></div>
      {/if}
    </div>
    {#if !beast}
      <div class="bar magicka">
        {#if near}
          <Hairline value={mpPct} max={100} tone="magicka" thick={2.5} minPx={2} label={`${name} magicka`} />
        {:else}
          <div class="empty" style:height="calc(var(--u) * 2.5)"></div>
        {/if}
      </div>
    {/if}
  </div>
</div>

<style>
  .unitframe {
    --u: var(--fu);
    position: relative;
    display: flex;
    flex-direction: column;
    width: calc(var(--u) * 220);
    padding-left: calc(var(--u) * 9);
    box-sizing: border-box;
    transition: opacity var(--ls-t3) ease;
  }

  .unitframe.compact {
    width: calc(var(--u) * 172);
    padding-left: calc(var(--u) * 8);
  }

  .unitframe.away {
    opacity: .52;
  }

  .spine {
    position: absolute;
    top: 1px;
    bottom: 1px;
    left: 0;
    width: 2px;
    background: rgba(235, 242, 250, .24);
    box-shadow: 0 0 0 1px rgba(4, 5, 8, .72);
  }

  .talking .spine {
    background: #e6c27a;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(240, 211, 140, .85), 0 0 0 1px rgba(4, 5, 8, .85);
  }

  .lowhp .spine {
    background: #e2584f;
    box-shadow: 0 0 calc(var(--u) * 6) rgba(226, 88, 79, .75), 0 0 0 1px rgba(4, 5, 8, .85);
  }

  .head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 4);
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 6) rgba(0, 0, 0, .82);
  }

  .name {
    min-width: 0;
    overflow: hidden;
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .12em;
    line-height: calc(var(--u) * 13);
    text-transform: uppercase;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: #edf0f4;
  }

  .compact .name {
    font-size: calc(var(--u) * 10.5);
    letter-spacing: .1em;
  }

  .talking .name {
    color: #f5dc99;
    text-shadow: 0 0 calc(var(--u) * 7) rgba(240, 211, 140, .55), 0 1px 2px rgba(0, 0, 0, .95);
  }

  .stat {
    flex: none;
    margin-left: calc(var(--u) * 8);
    font-size: calc(var(--u) * 10);
    font-weight: 500;
    letter-spacing: .06em;
    color: rgba(226, 232, 240, .8);
  }

  .lowhp .stat {
    color: #ff9c95;
    font-weight: 600;
  }

  .away .stat {
    font-size: calc(var(--u) * 9);
    letter-spacing: .1em;
    color: rgba(200, 210, 224, .65);
  }

  .bars {
    display: flex;
    flex-direction: column;
    gap: calc(var(--u) * 3.5);
  }

  .bar.health {
    width: 100%;
  }

  .bar.magicka {
    width: 74%;
  }

  .empty {
    width: 100%;
    min-height: 2px;
    background: rgba(8, 10, 14, .74);
    box-shadow: 0 0 0 1px rgba(4, 5, 8, .92);
  }
</style>
