<script>
  // A seal: a ring of the theme's metal round a dark face, with a letter or a numeral struck in it. A mod's menu
  // says nothing of what the mod is, so no painted icon fits it: its seal carries the first letter of its name, and
  // each of its pages a numeral.
  //   text   what is struck in it
  //   icon   a line icon struck in it instead (Icon.svelte): the mark of the mod's general page
  //   size   in screen units
  //   lit    its row is the chosen one
  //   glow   a wide light behind it, for the large one beside a list
  import Icon from '@lodestar/ui/Icon.svelte';

  let { text = '', icon = '', size = 40, lit = false, glow = false } = $props();
</script>

<span class="seal" class:lit class:glow style:--size={size}><span class="face"><span class="letter">{#if icon}<Icon name={icon} size={size * 0.42} />{:else}{text}{/if}</span></span></span>

<style>
  .seal {
    display: flex;
    flex: none;
    width: calc(var(--u) * var(--size));
    height: calc(var(--u) * var(--size));
    box-sizing: border-box;
    padding: calc(var(--u) * var(--size) / 26 + 1px);
    border-radius: 50%;
    background: linear-gradient(160deg, var(--ls-metal-0), var(--ls-metal) 45%, var(--ls-metal-soft));
    opacity: 0.78;
    transition:
      opacity var(--ls-t2) ease,
      box-shadow var(--ls-t2) ease;
  }

  .face {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
    border-radius: 50%;
    background: radial-gradient(circle at 50% 35%, #1c2229, #0a0c0f 75%);
  }

  .letter {
    font-size: calc(var(--u) * var(--size) * 0.5);
    font-weight: 400;
    line-height: 1;
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .seal.lit {
    opacity: 1;
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--ls-ice-rgb), 0.35);
  }

  .seal.lit .letter {
    color: var(--ls-ice);
    text-shadow: 0 0 calc(var(--u) * 12) rgba(var(--ls-ice-rgb), 0.6);
  }

  .seal.glow {
    box-shadow:
      0 0 calc(var(--u) * 40) rgba(var(--ls-ice-rgb), 0.25),
      0 0 calc(var(--u) * 90) rgba(var(--ls-ice-rgb), 0.12);
  }
</style>
