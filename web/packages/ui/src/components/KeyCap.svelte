<script>
  // What to press, as it looks on the device: a key of the keyboard, or a control of the pad.
  //   label   'E', 'Tab', 'Enter' for a key. For the pad: 'A' 'B' 'X' 'Y' (or the other family's 'Cross'
  //           'Circle' 'Square' 'Triangle'), 'LB' 'RB' 'LT' 'RT', 'dpad', 'stick'
  //   pad     it is a control of the pad
  // A key is a tile of dark stone in a gold rim, standing on its foot. A face button is a polished stone in a
  // gold ring, in the colour the pad gives it: the same stones the painted icons are set with.
  import Icon from './Icon.svelte';

  let { label = '', pad = false } = $props();
  const faces = { A: 'a', B: 'b', X: 'x', Y: 'y', Cross: 'x', Circle: 'b', Square: 'sq', Triangle: 'tri' };
  const shapes = {
    Cross: 'M7 7L17 17M17 7L7 17',
    Circle: 'M18 12A6 6 0 1 0 6 12A6 6 0 1 0 18 12Z',
    Square: 'M7 7H17V17H7Z',
    Triangle: 'M12 6L18 17H6Z',
  };
</script>

{#if !pad}
  <span class="cap key">{label}</span>
{:else if label === 'dpad' || label === 'stick'}
  <span class="cap glyph"><Icon name={label} size={24} /></span>
{:else if label in faces}
  <span class="cap face {faces[label]}">
    {#if label in shapes}
      <svg viewBox="0 0 24 24" aria-label={label}><path d={shapes[label]} /></svg>
    {:else}{label}{/if}
  </span>
{:else}
  <span class="cap bumper">{label}</span>
{/if}

<style>
  .cap {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    flex: none;
    box-sizing: border-box;
    height: calc(var(--u) * 30);
    min-width: calc(var(--u) * 30);
    font-size: calc(var(--u) * 15);
    font-weight: 600;
    line-height: 1;
    letter-spacing: .02em;
    color: var(--ls-gold-ink);
    transition: transform var(--ls-t1) ease;
  }

  /* A key and a shoulder: the rim is the border, gold from light to deep; the face is dark stone lit from
     above; the foot is a shadow with no blur, so the cap stands a little off the page. */
  .key,
  .bumper {
    margin-bottom: calc(var(--u) * 3);
    border: 1px solid transparent;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .17), rgba(255, 255, 255, 0) 52%) padding-box,
      linear-gradient(180deg, #262b33, #11141a) padding-box,
      var(--ls-gold) border-box;
    box-shadow:
      0 calc(var(--u) * 3) 0 0 var(--ls-gold-foot),
      0 calc(var(--u) * 4) calc(var(--u) * 8) rgba(var(--ls-shadow-rgb), .7);
    text-shadow: 0 1px 1px rgba(var(--ls-shadow-rgb), .8);
  }

  .key {
    padding: 0 calc(var(--u) * 8);
    border-radius: calc(var(--u) * 4);
  }

  .glyph {
    color: var(--ls-gold-lit);
  }

  /* A face button: a polished stone, lit at its upper left, in a gold ring. */
  .face {
    --face: var(--ls-stone-emerald-rgb);
    --deep: 12, 74, 40;
    border: calc(var(--u) * 2) solid transparent;
    border-radius: 50%;
    color: #ffffff;
    background:
      radial-gradient(circle at 32% 24%, rgba(255, 255, 255, .8), rgba(255, 255, 255, 0) 30%) padding-box,
      radial-gradient(circle at 50% 30%, rgb(var(--face)), rgb(var(--deep)) 82%) padding-box,
      var(--ls-gold) border-box;
    box-shadow:
      0 0 calc(var(--u) * 12) calc(var(--u) * -1) rgba(var(--face), .75),
      0 calc(var(--u) * 2) calc(var(--u) * 5) rgba(var(--ls-shadow-rgb), .7);
    text-shadow: 0 1px 2px rgba(var(--ls-shadow-rgb), .85), 0 0 calc(var(--u) * 5) rgba(var(--deep), 1);
  }

  .face.b {
    --face: var(--ls-stone-ruby-rgb);
    --deep: 96, 14, 24;
  }

  .face.x {
    --face: var(--ls-stone-sapphire-rgb);
    --deep: 18, 44, 124;
  }

  .face.y,
  .face.tri {
    --face: var(--ls-stone-amber-rgb);
    --deep: 128, 72, 8;
  }

  .face.sq {
    --face: var(--ls-stone-amethyst-rgb);
    --deep: 70, 32, 122;
  }

  .face svg {
    width: 62%;
    height: 62%;
    fill: none;
    stroke: currentColor;
    stroke-width: 2.4;
  }

  /* A shoulder or a trigger: wider than tall, rounded at the top as the pad's are. */
  .bumper {
    height: calc(var(--u) * 26);
    min-width: calc(var(--u) * 40);
    padding: 0 calc(var(--u) * 8);
    border-radius: calc(var(--u) * 10) calc(var(--u) * 10) calc(var(--u) * 4) calc(var(--u) * 4);
    font-size: calc(var(--u) * 13);
  }
</style>
