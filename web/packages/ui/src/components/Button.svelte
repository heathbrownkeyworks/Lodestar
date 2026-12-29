<script>
  // Something to do. The chosen button (the one the keys or the pad are on) has the ring; the pointer
  // only brightens the one it is over.
  //   label, icon   what it says. art is a painted icon (Art.svelte) in the line icon's place.
  //   kind          'action' is a plate of dark stone in a gold rim; 'ghost' an outline; 'danger' an action
  //                 that cannot be undone, rimmed in ruby
  //   selected      the keys or the pad are on it
  //   show          'hover' or 'press': draw it in that state, for a sheet of the design
  //   onpick        it was clicked
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';

  let { label = '', icon = '', art = '', kind = 'action', selected = false, disabled = false, show = '', onpick, onenter } = $props();
</script>

<button class="button {kind} {show}" data-part="frame" class:selected {disabled} onclick={onpick} onmouseenter={onenter}>
  <span class="lit"></span>
  <span class="edge"></span>
  <span class="sheen"><span></span></span>
  <span class="pin"></span>
  <span class="pin far"></span>
  {#if art}<span class="art"><Art name={art} size={30} /></span>{:else if icon}<span class="icon"><Icon name={icon} size={20} /></span>{/if}
  <span class="label" data-part="label">{label}</span>
</button>

<style>
  .button {
    --rim: var(--ls-gold);
    --warm: var(--ls-gold-rgb);
    position: relative;
    display: inline-flex;
    align-items: center;
    justify-content: center;
    height: var(--ls-control-height);
    min-width: calc(var(--u) * 132);
    margin: 0;
    padding: 0 calc(var(--u) * 24);
    border: 1px solid transparent;
    border-radius: calc(var(--u) * 3);
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-body);
    font-weight: 600;
    letter-spacing: .01em;
    color: var(--ls-gold-ink);
    /* The rim is the border; the face is dark stone lit from above. */
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .13), rgba(255, 255, 255, 0) 50%) padding-box,
      linear-gradient(180deg, #312b23, #181511) padding-box,
      var(--rim) border-box;
    box-shadow: 0 calc(var(--u) * 4) calc(var(--u) * 9) calc(var(--u) * -3) rgba(var(--ls-shadow-rgb), .8);
    text-shadow: 0 1px 1px rgba(var(--ls-shadow-rgb), .75);
    cursor: pointer;
    white-space: nowrap;
    transition: color var(--ls-t2) ease, box-shadow var(--ls-t2) ease, transform var(--ls-t1) ease;
  }

  .ghost {
    border-color: rgba(var(--ls-gold-rgb), .42);
    font-weight: 500;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .3);
    box-shadow: none;
  }

  .danger {
    --rim: linear-gradient(180deg, #f6aaa2, #c4473e 45%, #6c1d19);
    --warm: var(--ls-stone-ruby-rgb);
    color: #f8cdc7;
    background:
      linear-gradient(180deg, rgba(255, 255, 255, .13), rgba(255, 255, 255, 0) 50%) padding-box,
      linear-gradient(180deg, #3a2220, #1b1110) padding-box,
      var(--rim) border-box;
  }

  /* Warm light on the face of a button that is reached, faded in over the stone. */
  .lit {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    border-radius: calc(var(--u) * 2);
    background:
      radial-gradient(ellipse 72% 130% at 50% 0%, rgba(var(--warm), .4), rgba(var(--warm), 0)),
      linear-gradient(180deg, rgba(255, 255, 255, .09), rgba(255, 255, 255, .02));
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  /* The lit top edge, which draws itself out from the middle when the button is reached. */
  .edge {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    height: 1px;
    background: var(--ls-rule);
    opacity: 0;
  }

  .button:hover:enabled,
  .button.hover,
  .button.selected {
    color: var(--ls-ink);
  }

  .button:hover:enabled .lit,
  .button.hover .lit,
  .button.selected .lit {
    opacity: 1;
  }

  .button:hover:enabled .edge,
  .button.hover .edge,
  .button.selected .edge {
    opacity: 1;
    animation: ls-edge-in var(--ls-t3) var(--ls-ease-out);
  }

  .button.selected {
    box-shadow: var(--ls-ring);
  }

  .button:active:enabled,
  .button.press {
    transform: translateY(calc(var(--u) * 2));
    box-shadow: none;
  }

  .button:active:enabled .lit,
  .button.press .lit {
    opacity: .45;
  }

  /* The lodestar's mark on the rim at each side of the chosen button. */
  .pin {
    position: absolute;
    top: 50%;
    left: calc(var(--u) * -4);
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-top: calc(var(--u) * -3.5);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-far), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
    opacity: 0;
    transform: rotate(45deg) scale(.2);
    transition: transform var(--ls-t3) var(--ls-ease-spring), opacity var(--ls-t2) ease;
  }

  .pin.far {
    left: auto;
    right: calc(var(--u) * -4);
  }

  .selected .pin {
    opacity: 1;
    transform: rotate(45deg);
  }

  /* A band of light crosses the button once as it is reached. */
  .sheen {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    overflow: hidden;
    pointer-events: none;
  }

  .sheen span {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    background: linear-gradient(104deg, rgba(255, 255, 255, 0) 38%, rgba(255, 255, 255, .2) 50%, rgba(255, 255, 255, 0) 62%);
    transform: translateX(-130%);
  }

  .button:hover:enabled .sheen span,
  .button.selected .sheen span {
    animation: ls-sheen var(--ls-t4) var(--ls-ease) both;
  }

  .icon,
  .art,
  .label {
    position: relative;
  }

  .icon {
    margin-right: calc(var(--u) * 10);
  }

  .art {
    margin: 0 calc(var(--u) * 10) 0 calc(var(--u) * -6);
  }

  .button:disabled {
    opacity: .4;
    cursor: default;
  }
</style>
