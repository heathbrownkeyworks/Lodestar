<script>
  // A line that rises over the foot of the screen to say something was done (an order carried out, a home
  // set) and goes again by itself. A plate with a lit edge along its top and a diamond at its left, both in
  // its tone; the words say what happened, so the colour is never the only sign.
  //   text       the line, as plain text
  //   tone       'plain', 'gain' or 'loss'
  //   open       it is up (bind it): it closes itself once duration has passed. A new text while it is up
  //              holds it up for the whole of duration again.
  //   duration   how long it stays up, in milliseconds
  //   onclose    (): its time ran out and it closed
  let { text = '', tone = 'plain', open = $bindable(true), duration = 3000, onclose } = $props();

  // It stays drawn while it sinks.
  let up = $state(false);
  let leaving = $state(false);
  let timer;
  $effect(() => {
    clearTimeout(timer);
    if (open) {
      up = true;
      leaving = false;
    } else if (up) {
      leaving = true;
      timer = setTimeout(() => {
        up = false;
        leaving = false;
      }, 180);
    }
    return () => clearTimeout(timer);
  });

  $effect(() => {
    if (!open) return;
    text;
    const wait = setTimeout(() => {
      open = false;
      onclose?.();
    }, duration);
    return () => clearTimeout(wait);
  });
</script>

{#if up}
  <div class="place">
    <div class="toast {tone}" data-part="frame" class:leaving role="status">
      <span class="mark" data-part="mark"></span>
      <span class="text" data-part="text">{text}</span>
    </div>
  </div>
{/if}

<style>
  /* Across the screen and over everything, so the toast stands at the middle of the foot whatever the page
     around it. It takes no pointer: what is under it stays the page's. */
  .place {
    position: fixed;
    left: 0;
    right: 0;
    bottom: calc(var(--uf) * 140);
    z-index: 100;
    display: flex;
    justify-content: center;
    pointer-events: none;
  }

  .toast {
    --tone: var(--ls-gold-rgb);
    display: flex;
    align-items: center;
    max-width: calc(var(--u) * 760);
    min-height: calc(var(--u) * 52);
    padding: var(--ls-s2) var(--ls-s5) var(--ls-s2) var(--ls-s4);
    box-sizing: border-box;
    /* A lit edge along the top that fades out at both ends, over a plate lit from above. */
    background:
      linear-gradient(90deg, rgba(var(--tone), 0), rgba(var(--tone), .85) 50%, rgba(var(--tone), 0)) left top / 100% 1px no-repeat,
      var(--ls-sides),
      var(--ls-plate-fall);
    box-shadow: var(--ls-elevation), 0 0 calc(var(--u) * 28) calc(var(--u) * -10) rgba(var(--tone), .55);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .leaving {
    animation: ls-sink .18s ease both;
  }

  .gain {
    --tone: 127, 220, 192;
  }

  .loss {
    --tone: var(--ls-loss-rgb);
  }

  /* The lodestar's mark, lit in the tone. */
  .mark {
    flex: none;
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin-right: var(--ls-s3);
    background: rgb(var(--tone));
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--tone), .8);
    transform: rotate(45deg);
  }
</style>
