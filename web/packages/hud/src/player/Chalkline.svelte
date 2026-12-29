<script>
  // Chalkline + XP: portrait-free minimalist typographic wireframe at the lower left.
  // Plane 1: LV <level> · <NAME> (no XP% text) + Health figures.
  // 2px gold XP editorial rule -> 4px Health hairline with quarter-ticks -> co-planar 3px Magicka | Stamina hairlines.
  // Bottom micro-row: Magicka figure + enchanted weapon charges (weapon icon + %) on left; equipped arrows/bolts + Stamina figure on right.
  import Art from '@lodestar/ui/Art.svelte';
  import Hairline from './Hairline.svelte';

  let { me, bars, ammo, percent } = $props();

  const hands = $derived(['left', 'right'].filter((hand) => bars[hand]));
  const xp = $derived(Math.min(100, Math.max(0, typeof me.xp === 'number' ? me.xp : 0)));
  const levelReady = $derived(xp >= 100);
</script>

<div class="me chalkline">
  <div class="head">
    <div class="identity">
      {#if me.level}
        <span class="lvl-tag" class:ready={levelReady}>LV <span class="level">{Math.min(me.level, 9999)}</span></span>
        <span class="dot" aria-hidden="true">·</span>
      {/if}
      <span class="name">{me.name}</span>
    </div>
    <span class="hp-figures" class:off={!bars.health?.up}>
      {#if bars.health}{bars.health.value} <i>/</i> {bars.health.max}{/if}
    </span>
  </div>

  <div
    class="xp-rule"
    class:ready={levelReady}
    role="meter"
    aria-label="Experience"
    aria-valuemin="0"
    aria-valuemax="100"
    aria-valuenow={xp}
  >
    <div class="xp-fill" style:transform="scaleX({xp / 100})"></div>
  </div>

  <div class="vital health" class:off={!bars.health?.up}>
    {#if bars.health}
      <Hairline
        value={bars.health.value}
        max={bars.health.max}
        tone="health"
        thick={5}
        minPx={4}
        ticks
        lowPip
        label="Health"
        color={bars.health.color ?? ''}
        trailColor={bars.health.trail ?? ''}
        bgColor={bars.health.bg ?? ''}
        flashColor={bars.health.flashColor ?? ''}
        flash={bars.health.flash ?? 0}
        flashLong={!!bars.health.flashLong}
      />
    {/if}
  </div>

  <div class="pair">
    <div class="vital magicka" class:off={!bars.magicka?.up}>
      {#if bars.magicka}
        <Hairline
          value={bars.magicka.value}
          max={bars.magicka.max}
          tone="magicka"
          thick={3.8}
          minPx={3}
          label="Magicka"
          color={bars.magicka.color ?? ''}
          trailColor={bars.magicka.trail ?? ''}
          bgColor={bars.magicka.bg ?? ''}
          flashColor={bars.magicka.flashColor ?? ''}
          flash={bars.magicka.flash ?? 0}
          flashLong={!!bars.magicka.flashLong}
        />
      {/if}
    </div>
    <div class="vital stamina" class:off={!bars.stamina?.up}>
      {#if bars.stamina}
        <Hairline
          value={bars.stamina.value}
          max={bars.stamina.max}
          tone="stamina"
          thick={3.8}
          minPx={3}
          label="Stamina"
          color={bars.stamina.color ?? ''}
          trailColor={bars.stamina.trail ?? ''}
          bgColor={bars.stamina.bg ?? ''}
          flashColor={bars.stamina.flashColor ?? ''}
          flash={bars.stamina.flash ?? 0}
          flashLong={!!bars.stamina.flashLong}
        />
      {/if}
    </div>
  </div>

  {#if bars.special}
    <div class="vital special" class:off={!bars.special.up}>
      <Hairline
        value={bars.special.value}
        max={bars.special.max}
        tone="special"
        thick={3}
        minPx={2}
        label="Special"
        color={bars.special.color ?? ''}
        trailColor={bars.special.trail ?? ''}
        bgColor={bars.special.bg ?? ''}
        flashColor={bars.special.flashColor ?? ''}
        flash={bars.special.flash ?? 0}
        flashLong={!!bars.special.flashLong}
      />
    </div>
  {/if}

  <div class="foot">
    <div class="foot-left">
      <span class="mp-num" class:off={!bars.magicka?.up}>
        {#if bars.magicka}{bars.magicka.value}{/if}
      </span>
      {#each hands as hand (hand)}
        <span class="charge {hand}" class:off={!bars[hand].up} class:low={percent(bars[hand]) < 20}>
          <Art name={bars[hand].art} size={18} glow />
          <span class="share">{percent(bars[hand])}%</span>
        </span>
      {/each}
    </div>

    <div class="foot-right">
      {#if ammo}
        <span class="ammo" class:off={!ammo.up}>
          <Art name="arrow" size={18} />
          <span class="ammo-name">{ammo.name}</span>
          <span class="share">{ammo.count}</span>
        </span>
      {/if}
      <span class="sp-num" class:off={!bars.stamina?.up}>
        {#if bars.stamina}{bars.stamina.value}{/if}
      </span>
    </div>
  </div>
</div>

<style>
  .me {
    position: relative;
    display: flex;
    flex-direction: column;
    min-width: calc(var(--uf) * 280);
    text-shadow: 0 1px 2px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 7) rgba(0, 0, 0, .76);
  }

  .head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 5);
  }

  .identity {
    display: flex;
    align-items: baseline;
    margin-right: calc(var(--u) * 16);
  }

  .lvl-tag {
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    letter-spacing: .12em;
    line-height: 1;
    white-space: nowrap;
    color: #e6c27a;
  }

  .lvl-tag.ready {
    color: #fff0c4;
    text-shadow: 0 0 calc(var(--u) * 8) rgba(240, 211, 140, .85), 0 1px 2px rgba(0, 0, 0, .95);
  }

  .dot {
    margin: 0 calc(var(--u) * 6);
    font-size: calc(var(--u) * 11.5);
    color: rgba(237, 240, 244, .45);
  }

  .name {
    font-size: calc(var(--u) * 13);
    line-height: calc(var(--u) * 16);
    font-weight: 600;
    letter-spacing: .12em;
    text-transform: uppercase;
    white-space: nowrap;
    color: #edf0f4;
  }

  .hp-figures {
    flex: none;
    font-size: calc(var(--u) * 12);
    font-weight: 500;
    letter-spacing: .04em;
    line-height: 1;
    white-space: nowrap;
    color: #edf0f4;
  }

  .hp-figures i {
    font-style: normal;
    color: rgba(237, 240, 244, .56);
  }

  /* 2px razor-thin gold XP editorial rule. */
  .xp-rule {
    position: relative;
    width: 100%;
    height: calc(var(--u) * 2.5);
    min-height: 2px;
    margin-bottom: calc(var(--u) * 6);
    background: rgba(8, 10, 14, .74);
    box-shadow: 0 0 0 1px rgba(4, 6, 9, .9);
  }

  .xp-rule.ready {
    box-shadow: 0 0 0 1px rgba(4, 6, 9, .9), 0 0 calc(var(--u) * 6) rgba(230, 194, 122, .65);
  }

  .xp-fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: left center;
    background: #e6c27a;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .xp-rule.ready .xp-fill {
    background: #f5dc99;
  }

  .vital.health {
    width: 100%;
    height: calc(var(--u) * 5);
    min-height: 4px;
  }

  .pair {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 14);
    margin-top: calc(var(--u) * 7);
  }

  .pair .vital {
    flex: 1;
    height: calc(var(--u) * 3.8);
    min-height: 3px;
  }

  .vital.special {
    width: 100%;
    height: calc(var(--u) * 3);
    min-height: 2px;
    margin-top: calc(var(--u) * 6);
  }

  /* Bottom micro-readout row: always present so drawing/sheathing weapons causes zero shift. */
  .foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    width: 0;
    min-width: 100%;
    min-height: calc(var(--u) * 22);
    margin-top: calc(var(--u) * 6);
    white-space: nowrap;
  }

  .foot-left,
  .foot-right {
    display: flex;
    align-items: center;
    min-width: 0;
  }

  .foot-right {
    margin-left: calc(var(--u) * 10);
    justify-content: flex-end;
  }

  .mp-num,
  .sp-num {
    flex: none;
    font-size: calc(var(--u) * 11.5);
    font-weight: 500;
    letter-spacing: .04em;
    line-height: 1;
  }

  .mp-num {
    color: #9fc5f2;
    margin-right: calc(var(--u) * 10);
  }

  .sp-num {
    color: #8cd697;
    margin-left: calc(var(--u) * 10);
  }

  .charge,
  .ammo {
    display: flex;
    flex: none;
    align-items: center;
  }

  .charge {
    margin-right: calc(var(--u) * 10);
  }

  .charge:last-child {
    margin-right: 0;
  }

  .ammo {
    flex: 0 1 auto;
    min-width: 0;
  }

  .share {
    flex: none;
    margin-left: calc(var(--u) * 4);
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    letter-spacing: .04em;
    color: var(--ls-ice);
  }

  .low .share {
    color: var(--ls-loss);
  }

  .ammo .share {
    color: #edf0f4;
  }

  .ammo-name {
    min-width: 0;
    max-width: calc(var(--u) * 120);
    overflow: hidden;
    margin-left: calc(var(--u) * 4);
    font-size: calc(var(--u) * 11);
    letter-spacing: .04em;
    text-overflow: ellipsis;
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .vital,
  .hp-figures,
  .mp-num,
  .sp-num,
  .charge,
  .ammo {
    transition: opacity var(--ls-t3) ease, visibility 0s linear 0s;
  }

  .off {
    opacity: 0;
    visibility: hidden;
    transition: opacity var(--ls-t4) ease, visibility 0s linear var(--ls-t4);
  }

  .charge.off,
  .ammo.off {
    max-width: 0;
    margin-right: 0;
    overflow: hidden;
  }
</style>
