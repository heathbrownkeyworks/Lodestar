<script>
  // Underwater oxygen / breath meter (Tidal Hairline — Sample 1):
  // Borderless symmetrical centered-drain hairline bar matching Frost Aperture & Chalkline.
  //   part       0..1 share of breath remaining
  //   left       whole seconds remaining
  //   low        <= 25% remaining (crimson warning shift + pulse)
  //   wb         Waterbreathing active (serene aurora-mint state when enabled in settings)
  //   refilling  surfacing recovery back to full
  let { part = 1, left = 20, low = false, wb = false, refilling = false } = $props();

  const fillScale = $derived(wb ? 1 : Math.min(1, Math.max(0, part)));
  const label = $derived(wb ? 'WATERBREATHING' : low ? 'LOW BREATH' : 'BREATH');
  const readout = $derived(wb ? 'ENDLESS' : `${Math.max(0, Math.round(left))}s`);
</script>

<div
  class="oxygen"
  class:is-low={low && !wb}
  class:is-wb={wb}
  class:is-refill={refilling && !wb}
  role="meter"
  aria-label={wb ? 'Waterbreathing active' : `Breath: ${Math.max(0, Math.round(left))} seconds remaining`}
  aria-valuemin="0"
  aria-valuemax="100"
  aria-valuenow={Math.round(fillScale * 100)}
>
  <div class="head">
    <div class="left">
      <svg class="drop" viewBox="0 0 24 24" fill="none" aria-hidden="true">
        <path
          d="M12 2.8C12 2.8 5.8 10.2 5.8 14.8C5.8 18.22 8.58 21 12 21C15.42 21 18.2 18.22 18.2 14.8C18.2 10.2 12 2.8 12 2.8Z"
          stroke="currentColor"
          stroke-width="1.5"
          fill="currentColor"
          fill-opacity="0.22"
        />
        <path
          d="M9.4 15.2C9.4 16.9 10.5 18.1 12 18.2"
          stroke="currentColor"
          stroke-width="1.4"
          stroke-linecap="round"
          opacity="0.85"
        />
        <circle cx="17.8" cy="7.2" r="1.4" fill="currentColor" opacity="0.78" />
        <circle cx="19.8" cy="4.4" r="0.85" fill="currentColor" opacity="0.52" />
      </svg>
      <span class="label">{label}</span>
    </div>
    <span class="sec">{readout}</span>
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

<style>
  .oxygen {
    width: calc(var(--u) * 300);
    display: flex;
    flex-direction: column;
    text-shadow: 0 1px 3px rgba(0, 0, 0, .95), 0 0 calc(var(--u) * 10) rgba(0, 0, 0, .74);
    animation: oxygen-in var(--ls-t3) var(--ls-ease-out) backwards;
  }

  .head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 6);
    padding: 0 calc(var(--u) * 2);
  }

  .left {
    display: flex;
    align-items: center;
    min-width: 0;
  }

  .drop {
    flex: none;
    width: calc(var(--u) * 16);
    height: calc(var(--u) * 16);
    margin-right: calc(var(--u) * 6);
    color: #9be0ff;
  }

  .label {
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    letter-spacing: .18em;
    color: rgba(224, 242, 255, .92);
    white-space: nowrap;
  }

  .sec {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13.5);
    font-weight: 600;
    letter-spacing: .04em;
    color: var(--ls-ink);
    white-space: nowrap;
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
    background: rgba(205, 232, 250, .68);
  }

  .track {
    position: relative;
    flex: 1;
    height: calc(var(--u) * 6);
    min-height: 4px;
    margin: 0 calc(var(--u) * 3);
    background: rgba(4, 9, 14, .82);
    border-top: 1px solid rgba(255, 255, 255, .14);
    border-bottom: 1px solid rgba(255, 255, 255, .22);
    box-shadow: 0 2px calc(var(--u) * 10) rgba(0, 0, 0, .75);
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
      linear-gradient(180deg, rgba(255, 255, 255, .52), rgba(255, 255, 255, .08) 45%, rgba(0, 0, 0, .22)),
      linear-gradient(90deg, #b8eeff, #6cc9f2 25%, #5ab8eb 50%, #6cc9f2 75%, #b8eeff);
    box-shadow: 0 0 calc(var(--u) * 12) rgba(118, 212, 252, .65);
    transition: transform .12s linear;
  }

  .edge {
    position: absolute;
    top: -1px;
    bottom: -1px;
    width: 2px;
    background: #ffffff;
    box-shadow: 0 0 calc(var(--u) * 8) rgba(215, 246, 255, .95);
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
    background: #e8f8ff;
    border: 1px solid rgba(6, 12, 18, .85);
    z-index: 4;
  }

  /* Low breath warning (< 25%) */
  .is-low .drop,
  .is-low .label {
    color: #ff8e84;
  }

  .is-low .sec {
    color: #ffb3ac;
    animation: oxygen-pulse .85s ease-in-out infinite;
  }

  .is-low .cap {
    background: rgba(255, 130, 120, .85);
  }

  .is-low .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .42), rgba(255, 255, 255, .05) 45%, rgba(0, 0, 0, .25)),
      linear-gradient(90deg, #ffb3aa, #e85d52 30%, #c83e35 50%, #e85d52 70%, #ffb3aa);
    box-shadow: 0 0 calc(var(--u) * 14) rgba(232, 93, 82, .82);
  }

  .is-low .center-pip {
    background: #ffd4cf;
  }

  /* Waterbreathing state (optional) */
  .is-wb .drop,
  .is-wb .label {
    color: #8ce8cb;
  }

  .is-wb .sec {
    color: #b9f5e1;
    font-size: calc(var(--u) * 11);
    letter-spacing: .12em;
  }

  .is-wb .fill {
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .45), rgba(255, 255, 255, .06) 45%, rgba(0, 0, 0, .2)),
      linear-gradient(90deg, #aef5df, #57cba8 50%, #aef5df);
    box-shadow: 0 0 calc(var(--u) * 12) rgba(102, 224, 186, .55);
  }

  .is-wb .center-pip {
    background: #d6fff2;
  }

  /* Surfacing recovery: subtle brighten on the fill */
  .is-refill .fill {
    transition: transform .18s var(--ls-ease-out);
  }

  @keyframes oxygen-in {
    from {
      opacity: 0;
      transform: translateY(calc(var(--u) * 6));
    }
    to {
      opacity: 1;
      transform: none;
    }
  }

  @keyframes oxygen-pulse {
    0%, 100% { opacity: 1; }
    50% { opacity: .48; }
  }
</style>
