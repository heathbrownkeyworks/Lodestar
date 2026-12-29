<script>
  // On or off: a stone in a groove, dull at the left when off and lit turquoise at the right when on. The word
  // says which, so the colour is never the only sign.
  //   checked    bind it
  //   labels     the two words: ['Off', 'On']
  //   selected   the keys or the pad are on it
  //   busy       the game is still working on a change: the stone pulses until it has answered
  //   onchange   (checked): it changed
  let { checked = $bindable(false), labels = ['Off', 'On'], selected = false, busy = false, disabled = false, onchange, label = '' } = $props();

  export function flip() {
    if (disabled) return;
    checked = !checked;
    onchange?.(checked);
  }
</script>

<button class="toggle" class:on={checked} class:selected class:busy role="switch" aria-busy={busy} aria-checked={checked} aria-label={label} {disabled} onclick={flip}>
  <span class="word" data-part="word">{checked ? labels[1] : labels[0]}</span>
  <span class="track" data-part="track">
    <span class="lit" data-part="lit"></span>
    <span class="knob" data-part="knob"><span class="gem" data-part="gem"></span></span>
  </span>
</button>

<style>
  .toggle {
    display: inline-flex;
    align-items: center;
    margin: 0;
    padding: 0;
    border: 0;
    font: inherit;
    letter-spacing: inherit;
    color: var(--ls-mute);
    background: none;
    cursor: pointer;
  }

  .word {
    min-width: calc(var(--u) * 36);
    margin-right: calc(var(--u) * 12);
    font-size: var(--ls-text-small);
    text-align: right;
    transition: color var(--ls-t2) ease;
  }

  .on .word {
    color: var(--ls-ink);
  }

  /* The groove: dark, in a gold rim that is lit from below, as a hollow is. */
  .track {
    position: relative;
    width: calc(var(--u) * 54);
    height: calc(var(--u) * 26);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 13);
    box-sizing: border-box;
    background:
      linear-gradient(180deg, rgba(var(--ls-shadow-rgb), .8), rgba(24, 21, 17, .92)) padding-box,
      linear-gradient(180deg, #4a5563, #a4b0bf 60%, #f2f6fb) border-box;
    transition: box-shadow var(--ls-t2) ease;
  }

  /* The light in the groove of a switch that is on, faded in over the dark one. */
  .lit {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border-radius: calc(var(--u) * 12);
    background: linear-gradient(90deg, rgba(var(--ls-stone-turquoise-rgb), .08), rgba(var(--ls-stone-turquoise-rgb), .55));
    box-shadow: 0 0 calc(var(--u) * 16) calc(var(--u) * -2) rgba(var(--ls-stone-turquoise-rgb), .8);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .on .lit {
    opacity: 1;
  }

  /* The stone: dull when off. */
  .knob {
    position: absolute;
    top: calc(var(--u) * 2);
    left: calc(var(--u) * 2);
    width: calc(var(--u) * 20);
    height: calc(var(--u) * 20);
    border: 1px solid transparent;
    border-radius: 50%;
    box-sizing: border-box;
    background:
      radial-gradient(circle at 32% 26%, rgba(255, 255, 255, .5), rgba(255, 255, 255, 0) 34%) padding-box,
      radial-gradient(circle at 50% 30%, #8d8f95, #33353a 82%) padding-box,
      var(--ls-gold) border-box;
    box-shadow: 0 1px 3px rgba(var(--ls-shadow-rgb), .8);
    transition: transform var(--ls-t3) var(--ls-ease-spring);
  }

  /* And polished turquoise when on, faded in over the dull one. */
  .gem {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border-radius: 50%;
    background:
      radial-gradient(circle at 32% 26%, rgba(255, 255, 255, .9), rgba(255, 255, 255, 0) 34%),
      radial-gradient(circle at 50% 30%, rgb(var(--ls-stone-turquoise-rgb)), rgb(8, 92, 94) 84%);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .on .knob {
    transform: translateX(calc(var(--u) * 28));
  }

  .on .gem {
    opacity: 1;
  }

  .busy .knob {
    animation: busy 0.9s ease-in-out infinite alternate;
  }

  @keyframes busy {
    from {
      opacity: 1;
    }
    to {
      opacity: 0.35;
    }
  }

  .selected .track {
    box-shadow: var(--ls-ring);
  }

  .toggle:disabled {
    opacity: .45;
    cursor: default;
  }
</style>
