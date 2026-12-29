<script>
  // Casting progress bar (Arcane Hairline — exact visual sibling of OxygenBar / Tidal Hairline):
  //   kind   'spell' | 'bow' | 'shout'
  //   bars   for spell/bow: [{ label, icon, tone, part, left, pct, badge, ready, channel }]
  //   label, icon, words, segs, lit, ready  for shout (1..3 unlocked word segments)
  import Art from '@lodestar/ui/Art.svelte';

  let { data } = $props();

  const isShout = $derived(data?.kind === 'shout');
  const bars = $derived(Array.isArray(data?.bars) ? data.bars : []);
  const slim = $derived(bars.length > 1);

  function rightReadout(bar) {
    if (bar.channel) return 'CHANNEL';
    if (bar.ready) return data?.kind === 'bow' ? 'FULL DRAW' : 'READY';
    if (data?.kind === 'bow') return `${Math.max(0, Math.min(100, Math.round(bar.pct ?? (bar.part ?? 0) * 100)))}%`;
    const secs = typeof bar.left === 'number' && Number.isFinite(bar.left) ? Math.max(0, bar.left) : 0;
    return `${secs.toFixed(1)}s`;
  }
</script>

<div class="casting" class:stacked={slim}>
  {#if isShout}
    {@const segs = Array.isArray(data.segs) ? data.segs : [1]}
    {@const words = Array.isArray(data.words) ? data.words : ['I']}
    {@const lit = data.lit ?? 1}
    <div class="meter tone-shout" class:is-ready={!!data.ready} role="progressbar" aria-label={data.label ?? 'Shout'}>
      <div class="head">
        <div class="left">
          <span class="ico"><Art name={data.icon || 'cat-shouts'} size={18} glow /></span>
          <span class="label">{data.label ?? 'Shout'}</span>
        </div>
        <span class="words">
          {#each words as word, i (i)}
            {#if i > 0}<span class="dot" aria-hidden="true">·</span>{/if}
            <span class="word" class:lit={i < lit}>{word}</span>
          {/each}
        </span>
      </div>
      <div class="bar-wrap">
        <span class="cap"></span>
        <div class="seg-row">
          {#each segs as fill, idx (idx)}
            <div class="seg" class:seg-lit={idx < lit}>
              <div class="seg-fill" style:transform="scaleX({Math.min(1, Math.max(0, fill))})">
                {#if fill > 0.04 && fill < 0.99}
                  <span class="edge right-edge"></span>
                {/if}
              </div>
            </div>
            {#if idx < segs.length - 1}
              <span class="seg-pip" class:lit={idx + 1 < lit} aria-hidden="true"></span>
            {/if}
          {/each}
        </div>
        <span class="cap"></span>
      </div>
    </div>
  {:else}
    {#each bars as bar, i (i)}
      {@const fillScale = Math.min(1, Math.max(0, bar.part ?? 0))}
      <div
        class="meter tone-{bar.tone || 'arcane'}"
        class:is-ready={!!bar.ready || !!bar.channel}
        class:is-slim={slim}
        role="progressbar"
        aria-label={bar.label ?? 'Casting'}
        aria-valuemin="0"
        aria-valuemax="100"
        aria-valuenow={Math.round(fillScale * 100)}
      >
        <div class="head">
          <div class="left">
            <span class="ico"><Art name={bar.icon || 'hub-magic'} size={slim ? 15 : 18} glow /></span>
            <span class="label">{bar.label ?? ''}</span>
            {#if bar.badge}<span class="badge">{bar.badge}</span>{/if}
          </div>
          <span class="sec">{rightReadout(bar)}</span>
        </div>
        <div class="bar-wrap">
          <span class="cap"></span>
          <div class="track">
            <div class="ticks" aria-hidden="true"><i></i><i></i><i></i></div>
            <div class="fill" style:transform="scaleX({fillScale})">
              <span class="edge left-edge"></span>
              <span class="edge right-edge"></span>
            </div>
          </div>
          <span class="cap"></span>
          <span class="center-pip" aria-hidden="true"></span>
        </div>
      </div>
    {/each}
  {/if}
</div>

<style>
  .casting {
    display: flex;
    flex-direction: column;
    align-items: center;
    animation: cast-in var(--ls-t2) var(--ls-ease-out) backwards;
  }

  .meter {
    width: calc(var(--u) * 300);
    display: flex;
    flex-direction: column;
    text-shadow: 0 1px 3px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 10) rgba(0, 0, 0, .78);
    --c-mid: #8cc4f0;
    --c-edge: #e3f4ff;
    --c-deep: #4e8ec4;
    --c-glow: rgba(140, 196, 240, .7);
    --c-ink: #dcf0ff;
  }

  .stacked .meter + .meter {
    margin-top: calc(var(--u) * 8);
  }

  .meter.is-slim {
    width: calc(var(--u) * 280);
  }

  /* School & action palettes */
  .tone-fire {
    --c-mid: #f08a3c;
    --c-edge: #ffe2ab;
    --c-deep: #c94e1f;
    --c-glow: rgba(245, 138, 60, .72);
    --c-ink: #ffdcb8;
  }

  .tone-frost {
    --c-mid: #6cc9f2;
    --c-edge: #d8f6ff;
    --c-deep: #489fd4;
    --c-glow: rgba(118, 212, 252, .72);
    --c-ink: #d4f2ff;
  }

  .tone-shock {
    --c-mid: #8d8aff;
    --c-edge: #e2e2ff;
    --c-deep: #5d56cf;
    --c-glow: rgba(141, 138, 255, .74);
    --c-ink: #dcdbff;
  }

  .tone-conjure {
    --c-mid: #a868ea;
    --c-edge: #e9d2ff;
    --c-deep: #7842b8;
    --c-glow: rgba(168, 104, 234, .72);
    --c-ink: #e4ccff;
  }

  .tone-restore {
    --c-mid: #e6c27a;
    --c-edge: #fff4d4;
    --c-deep: #b89146;
    --c-glow: rgba(230, 194, 122, .72);
    --c-ink: #f7e6bf;
  }

  .tone-alter {
    --c-mid: #63cca9;
    --c-edge: #d0fff0;
    --c-deep: #389477;
    --c-glow: rgba(99, 204, 169, .7);
    --c-ink: #c9f7e8;
  }

  .tone-illusion {
    --c-mid: #40c9be;
    --c-edge: #cafffa;
    --c-deep: #258a82;
    --c-glow: rgba(64, 201, 190, .7);
    --c-ink: #c4f8f3;
  }

  .tone-shout {
    --c-mid: #d9ad5b;
    --c-edge: #fff0c2;
    --c-deep: #9c742c;
    --c-glow: rgba(232, 188, 96, .76);
    --c-ink: #f6e3b5;
  }

  .tone-bow {
    --c-mid: #c5d4e2;
    --c-edge: #ffffff;
    --c-deep: #7f93a8;
    --c-glow: rgba(214, 228, 242, .65);
    --c-ink: #e8f0f8;
  }

  .head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 6);
    padding: 0 calc(var(--u) * 2);
  }

  .is-slim .head {
    margin-bottom: calc(var(--u) * 4);
  }

  .left {
    display: flex;
    align-items: center;
    min-width: 0;
    margin-right: calc(var(--u) * 12);
  }

  .ico {
    flex: none;
    display: flex;
    align-items: center;
    margin-right: calc(var(--u) * 6);
  }

  .label {
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    letter-spacing: .16em;
    text-transform: uppercase;
    color: var(--c-ink);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .is-slim .label {
    font-size: calc(var(--u) * 10);
  }

  .badge {
    flex: none;
    margin-left: calc(var(--u) * 6);
    padding: calc(var(--u) * 1) calc(var(--u) * 5);
    font-size: calc(var(--u) * 8.5);
    font-weight: 600;
    letter-spacing: .14em;
    text-transform: uppercase;
    color: var(--ls-ink);
    border: 1px solid var(--c-mid);
    background: rgba(8, 12, 18, .72);
  }

  .sec {
    flex: none;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    font-weight: 600;
    letter-spacing: .05em;
    color: var(--ls-ink);
    white-space: nowrap;
  }

  .is-slim .sec {
    font-size: calc(var(--u) * 11.5);
  }

  .is-ready .sec {
    font-size: calc(var(--u) * 11);
    letter-spacing: .14em;
    color: var(--c-edge);
  }

  .bar-wrap {
    position: relative;
    display: flex;
    align-items: center;
    height: calc(var(--u) * 12);
  }

  .cap {
    flex: none;
    width: 2px;
    height: calc(var(--u) * 10);
    background: rgba(218, 228, 240, .68);
  }

  .is-ready .cap {
    background: var(--c-edge);
    box-shadow: 0 0 calc(var(--u) * 8) var(--c-glow);
  }

  .track {
    position: relative;
    flex: 1;
    height: calc(var(--u) * 6);
    min-height: 4px;
    margin: 0 calc(var(--u) * 3);
    background: rgba(5, 7, 10, .84);
    border-top: 1px solid rgba(255, 255, 255, .14);
    border-bottom: 1px solid rgba(255, 255, 255, .22);
    box-shadow: 0 2px calc(var(--u) * 10) rgba(0, 0, 0, .78);
  }

  .is-slim .track {
    height: calc(var(--u) * 5);
  }

  .ticks {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    justify-content: space-evenly;
    z-index: 3;
    pointer-events: none;
  }

  .ticks i {
    display: block;
    width: 1px;
    height: 100%;
    background: rgba(0, 0, 0, .55);
  }

  .fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: center center;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .5), rgba(255, 255, 255, .08) 45%, rgba(0, 0, 0, .24)),
      linear-gradient(90deg, var(--c-edge), var(--c-mid) 24%, var(--c-deep) 50%, var(--c-mid) 76%, var(--c-edge));
    box-shadow: 0 0 calc(var(--u) * 12) var(--c-glow);
    transition: transform .06s linear;
  }

  .edge {
    position: absolute;
    top: -1px;
    bottom: -1px;
    width: 2px;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 8) var(--c-edge);
  }

  .left-edge {
    left: 0;
  }

  .right-edge {
    right: 0;
  }

  .center-pip {
    position: absolute;
    left: 50%;
    top: 50%;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-left: calc(var(--u) * -3);
    margin-top: calc(var(--u) * -3);
    transform: rotate(45deg);
    background: var(--c-edge);
    border: 1px solid rgba(6, 10, 14, .88);
    z-index: 4;
  }

  /* 3-word segmented shout charge */
  .words {
    flex: none;
    display: flex;
    align-items: center;
    font-family: 'Lodestar Cinzel', Georgia, serif;
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .1em;
    white-space: nowrap;
  }

  .word {
    color: rgba(210, 215, 224, .34);
  }

  .word.lit {
    color: #fff0c4;
    text-shadow: 0 0 calc(var(--u) * 8) rgba(232, 188, 96, .8), 0 1px 3px rgba(0, 0, 0, .95);
  }

  .dot {
    margin: 0 calc(var(--u) * 4);
    color: rgba(210, 215, 224, .3);
  }

  .seg-row {
    flex: 1;
    display: flex;
    align-items: center;
    margin: 0 calc(var(--u) * 3);
  }

  .seg {
    position: relative;
    flex: 1;
    height: calc(var(--u) * 6);
    min-height: 4px;
    background: rgba(5, 7, 10, .84);
    border-top: 1px solid rgba(255, 255, 255, .14);
    border-bottom: 1px solid rgba(255, 255, 255, .22);
    box-shadow: 0 2px calc(var(--u) * 10) rgba(0, 0, 0, .78);
  }

  .seg-fill {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    transform-origin: left center;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .46), rgba(255, 255, 255, .08) 45%, rgba(0, 0, 0, .24)),
      linear-gradient(90deg, #9c742c, #d9ad5b 55%, #fff0c2);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(232, 188, 96, .65);
    transition: transform .05s linear;
  }

  .seg-lit .seg-fill {
    box-shadow: 0 0 calc(var(--u) * 12) rgba(242, 204, 114, .82);
  }

  .seg-pip {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: 0 calc(var(--u) * 3);
    transform: rotate(45deg);
    background: rgba(160, 168, 178, .3);
    border: 1px solid rgba(6, 10, 14, .88);
  }

  .seg-pip.lit {
    background: #fff0c2;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(232, 188, 96, .85);
  }

  @keyframes cast-in {
    from {
      opacity: 0;
      transform: translateY(calc(var(--u) * 4));
    }
    to {
      opacity: 1;
      transform: none;
    }
  }
</style>
