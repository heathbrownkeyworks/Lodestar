<script>
  // The line someone is speaking, low on the HUD: their name in gold, and the words under it on a shade that
  // fades out to both sides.
  //   speaker   who speaks
  //   text      what they say
  let { speaker = '', text = '' } = $props();
</script>

<div class="subtitle">
  {#if speaker}<div class="speaker">{speaker}</div>{/if}
  <div class="text">{text}</div>
</div>

<style>
  .subtitle {
    max-width: calc(var(--uf) * 1180);
    padding: calc(var(--u) * 10) calc(var(--u) * 150) calc(var(--u) * 14);
    box-sizing: border-box;
    background: linear-gradient(90deg, rgba(var(--ls-shadow-rgb), 0), rgba(var(--ls-shadow-rgb), .55) 22%, rgba(var(--ls-shadow-rgb), .55) 78%, rgba(var(--ls-shadow-rgb), 0));
    text-align: center;
    text-shadow: var(--ls-text-shadow);
  }

  .speaker {
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .text {
    font-size: calc(var(--u) * 24);
    line-height: 1.35;
    color: var(--ls-ink);
  }
</style>
