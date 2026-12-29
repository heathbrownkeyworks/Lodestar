<script>
  // A SkyUI meter widget drawn in Lodestar's look (docs/contracts/widgets.md, kind "meter"): a slim plate in
  // the manner of the HUD's attribute bars, its icon in a socket of dark stone and silver at its left, the
  // mod's label above the bar, and the bar in the mod's colour, filling from the mod's side. It fills the box
  // it is put in (the plugin's w and h).
  //   widget   one of what the plugin sends on 'widgets': { name, fill, color, color2, direction, flash, text,
  //            icon, alpha, shown }
  //   live     the widget's alpha and shown are followed, with a soft fade. Off, it is drawn whole (the
  //            arrange view, which shows every widget as it looks)
  // The bar flashes once each time `flash` goes up; the count it comes with is not a flash.
  import { untrack } from 'svelte';
  import Art from './Art.svelte';
  import { colorsOf, directionOf, iconOf, partOf } from '../widget.js';

  let { widget, live = true } = $props();

  const colors = $derived(colorsOf(widget?.color, widget?.color2));
  const icon = $derived(iconOf(widget?.icon));
  const direction = $derived(directionOf(widget?.direction));
  const fill = $derived(partOf(widget?.fill));
  // The mod's label; with none, the widget's name, quieter.
  const text = $derived(String(widget?.text ?? '').trim());
  const label = $derived(text || String(widget?.name ?? '').trim());
  const opacity = $derived(!live ? 1 : widget?.shown === false ? 0 : typeof widget?.alpha === 'number' ? partOf(widget.alpha) : 1);

  const count = (value) => (typeof value === 'number' && isFinite(value) ? value : 0);
  let seen = untrack(() => count(widget?.flash));
  let flashes = $state(0);
  $effect(() => {
    const now = count(widget?.flash);
    if (now > untrack(() => seen)) flashes += 1;
    seen = now;
  });
</script>

<div
  class="meter {direction}"
  class:own={!colors}
  class:gone={opacity <= 0}
  style:opacity
  style:--top={colors?.top}
  style:--base={colors?.base}
  style:--deep={colors?.deep}
  role="meter"
  aria-label={label}
  aria-valuemin="0"
  aria-valuemax="1"
  aria-valuenow={fill}
>
  <span class="socket">
    {#if icon}<Art name={icon} size={38} glow />{:else}<span class="pip"></span>{/if}
  </span>
  <div class="plate">
    {#key flashes}{#if flashes}<span class="halo"></span>{/if}{/key}
    <div class="label" class:quiet={!text}>{label}</div>
    <div class="bar">
      <div class="groove">
        <div class="fill" style:transform="scaleX({fill})"></div>
        {#key flashes}{#if flashes}<div class="flash"></div>{/if}{/key}
      </div>
    </div>
  </div>
</div>

<style>
  .meter {
    --top: #e3f2fd;
    --base: #8cc1ea;
    --deep: #5b8fbf;
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    height: 100%;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    color: var(--ls-ink);
    -webkit-font-smoothing: antialiased;
    transition: opacity var(--ls-t3) ease, visibility 0s linear 0s;
  }

  /* Faded out (a HUD mode the widget leaves out, or its alpha at nothing): out of sight once the fade is over. */
  .gone {
    visibility: hidden;
    transition: opacity var(--ls-t4) ease, visibility 0s linear var(--ls-t4);
  }

  /* The socket: the icon in a ring of dark stone and silver, as the player's seal beside the bars. It stands
     over the plate's left end. */
  .socket {
    position: relative;
    z-index: 1;
    display: flex;
    flex: none;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 54);
    height: calc(var(--u) * 54);
    margin-right: calc(var(--u) * -27);
    border: calc(var(--u) * 2) solid transparent;
    border-radius: 50%;
    box-sizing: border-box;
    background:
      radial-gradient(circle at 50% 38%, rgba(48, 54, 64, .95), rgba(10, 11, 14, .96) 72%) padding-box,
      linear-gradient(160deg, #f2f6fb, #a4b0bf 40%, #4a5563 75%, #a4b0bf) border-box;
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 10) rgba(var(--ls-shadow-rgb), .7);
  }

  /* No icon: a small stone of the bar's colour. */
  .pip {
    width: calc(var(--u) * 10);
    height: calc(var(--u) * 10);
    border: 1px solid rgba(255, 255, 255, .6);
    box-sizing: border-box;
    background: var(--base);
    transform: rotate(45deg);
  }

  /* The plate: slim and dark, rounded at its ends and edged in faint silver all round, under the label and
     the bar. */
  .plate {
    position: relative;
    display: flex;
    flex: 1;
    flex-direction: column;
    justify-content: center;
    min-width: 0;
    height: calc(var(--u) * 44);
    padding: 0 calc(var(--u) * 16) 0 calc(var(--u) * 39);
    border: 1px solid rgba(164, 176, 191, .3);
    border-radius: calc(var(--u) * 22);
    box-sizing: border-box;
    background: linear-gradient(180deg, rgba(24, 27, 33, .82), rgba(9, 10, 13, .74));
    box-shadow: 0 calc(var(--u) * 2) calc(var(--u) * 12) rgba(var(--ls-shadow-rgb), .55);
  }

  .label {
    overflow: hidden;
    margin-bottom: calc(var(--u) * 6);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    line-height: 1.1;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .label.quiet {
    color: var(--ls-ink-2);
  }

  /* The bar, as the attribute bars: a dark groove with a tan cap standing at each end. */
  .bar {
    position: relative;
    padding: 0 calc(var(--u) * 3);
  }

  .bar::before,
  .bar::after {
    content: '';
    position: absolute;
    top: -1px;
    bottom: -1px;
    left: 0;
    width: calc(var(--u) * 2);
    background: linear-gradient(180deg, #efe2c4, #b39c74);
    box-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .7);
  }

  .bar::after {
    right: 0;
    left: auto;
  }

  .groove {
    position: relative;
    height: calc(var(--u) * 8);
    overflow: hidden;
    background: rgba(8, 8, 10, .62);
    box-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .7), 0 0 0 1px rgba(255, 255, 255, .06);
  }

  /* The fill: the mod's colour lighter along the top and deeper along the foot, brightest at its leading
     edge. It grows the way the mod fills, as SkyUI's meter: right from the left end, left from the right end,
     both from the middle. */
  .fill,
  .flash {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .22), rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .16)),
      linear-gradient(90deg, var(--deep), var(--base) 55%, var(--top));
    transform-origin: left center;
    transition: transform var(--ls-t3) var(--ls-ease-out);
  }

  .left .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .22), rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .16)),
      linear-gradient(270deg, var(--deep), var(--base) 55%, var(--top));
    transform-origin: right center;
  }

  .both .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .22), rgba(255, 255, 255, 0) 45%, rgba(0, 0, 0, .16)),
      linear-gradient(90deg, var(--top), var(--base) 30%, var(--base) 70%, var(--top));
    transform-origin: center center;
  }

  /* A flash: the groove lights white and fades, and the plate glows in the bar's colour, once. */
  .flash {
    background: #fff;
    opacity: 0;
    animation: meter-flash .7s ease-out;
  }

  .halo {
    position: absolute;
    top: -1px;
    right: -1px;
    bottom: -1px;
    left: -1px;
    border-radius: calc(var(--u) * 22);
    box-shadow: 0 0 calc(var(--u) * 18) calc(var(--u) * 2) var(--base);
    opacity: 0;
    pointer-events: none;
    animation: meter-flash .9s ease-out;
  }

  @keyframes meter-flash {
    0% {
      opacity: 0;
    }
    18% {
      opacity: .9;
    }
    100% {
      opacity: 0;
    }
  }
</style>
