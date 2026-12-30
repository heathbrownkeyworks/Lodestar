<script module>
  import { keyLabel, padLabel } from '../index.js';

  const fixed = { previousTab: 'LB', nextTab: 'RB', pageUp: 'LT', pageDown: 'RT', up: 'dpad', down: 'dpad', left: 'dpad', right: 'dpad' };
  const onPad = (action) => fixed[action] ?? padLabel(action === 'back' ? 'cancel' : action);
  const several = (hint) => (Array.isArray(hint.action) ? hint.action : [hint.action]);
  const unique = (list) => [...new Set(list.filter(Boolean))];

  // What a hint shows to press: the keys and pad it gives, or else those of its action. The kit's lone hint
  // (<ls-hint>) asks the same.
  export function capsOf(hint, bound) {
    return {
      keys: hint.keys ?? unique(several(hint).map((action) => keyLabel(bound[action]?.[0]))),
      pad: hint.pad ?? unique(several(hint).map(onPad)),
    };
  }
</script>

<script>
  // The bar at the foot of a menu: what each key does here. Every hint that can be clicked is also the mouse's
  // way to do it.
  //   hints    [{ action, label, onpick }]: action is the menu action the hint is for ('accept', 'cancel',
  //            'secondary', 'tertiary', 'previousTab', 'nextTab', 'pageUp', 'pageDown', 'up', 'down', 'left',
  //            'right'), or several of them for one hint: ['up', 'down']. A hint may give its own
  //            keys: ['F5'] or pad: ['LT'], and one with keys: [] or pad: [] is not shown to the device that
  //            has nothing to press for it.
  //   bound    the keyboard keys bound to each action, as connectMenu's onShow gives them
  //   device   'auto', 'keys' or 'pad' (Hint.svelte)
  //   stats    what the player has, at the left end, each a painted icon and a few words:
  //            [{ art: 'gold', text: '3,482' }]
  //   left     anything else that stands at the left end
  import Hint from './Hint.svelte';
  import Art from './Art.svelte';

  let { hints = [], bound = {}, device = 'auto', stats = [], left } = $props();

  // How far the bar stands from each side of the screen, so its rule can run from edge to edge. Measured again
  // whenever the bar's size changes: when the page is shown, or the UI scale moves the menu's margins.
  let bar;
  let reach = $state({ left: 0, right: 0 });
  $effect(() => {
    const measure = () => {
      const box = bar.getBoundingClientRect();
      if (box.width) reach = { left: box.left, right: window.innerWidth - box.right };
    };
    measure();
    const watch = typeof ResizeObserver === 'function' ? new ResizeObserver(measure) : null;
    watch?.observe(bar);
    window.addEventListener('resize', measure);
    return () => {
      watch?.disconnect();
      window.removeEventListener('resize', measure);
    };
  });

  const lines = $derived(hints.map((hint) => ({ ...hint, ...capsOf(hint, bound) })));
</script>

<footer class="bar" bind:this={bar} style="--reach-left: {reach.left}px; --reach-right: {reach.right}px">
  <div class="line"><span class="pip"></span></div>
  <div class="row">
    <div class="left">
      {#each stats as stat}
        <span class="stat"><Art name={stat.art} size={32} glow /><span class="text">{stat.text}</span></span>
      {/each}
      {@render left?.()}
    </div>
    <div class="hints">
      {#each lines as line, at}
        <span class="item {device}" class:nokeys={!line.keys.length} class:nopad={!line.pad.length}>
          {#if at}<span class="dot"></span>{/if}
          <Hint label={line.label} keys={line.keys} pad={line.pad} {device} tone={line.tone ?? ''} onpick={line.onpick} />
        </span>
      {/each}
    </div>
  </div>
</footer>

<style>
  .bar {
    position: relative;
    flex: none;
    width: 100%;
  }

  /* The rule over the bar and the faint light under it run from one edge of the screen to the other, past
     the menu's margins on either side, however unequal. What is in the bar stays within the margins. */
  .bar::before {
    content: '';
    position: absolute;
    top: 0;
    right: calc(var(--reach-right) * -1);
    bottom: 0;
    left: calc(var(--reach-left) * -1);
    background:
      var(--ls-rule) left top / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, .04), rgba(255, 255, 255, 0) 70%);
    pointer-events: none;
  }

  /* Where the rule runs, with the lodestar's mark at its middle. */
  .line {
    position: relative;
    height: 1px;
  }

  .pip {
    position: absolute;
    top: calc(var(--u) * -3);
    left: 50%;
    width: calc(var(--u) * 7);
    height: calc(var(--u) * 7);
    margin-left: calc(var(--u) * -3.5);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-far), 0 0 calc(var(--u) * 3) rgba(255, 255, 255, .8);
  }

  /* Light falls from the rule onto the bar, strongest under the mark. The bar is the menu's frame: it keeps
     its height at any UI scale (--uf), and what is in it follows the scale. */
  .row {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: space-between;
    min-height: calc(var(--uf) * 62);
    padding: 0 var(--ls-s5);
    background: radial-gradient(ellipse 34% 90% at 50% 0%, rgba(var(--ls-ice-rgb), .13), rgba(var(--ls-ice-rgb), 0));
  }

  .left {
    display: flex;
    align-items: center;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .stat {
    display: flex;
    align-items: center;
    margin-right: var(--ls-s5);
    font-size: calc(var(--u) * 18);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .text {
    position: relative;
    margin-left: calc(var(--u) * 9);
  }

  .hints {
    display: flex;
    align-items: center;
    flex-wrap: wrap;
    justify-content: flex-end;
  }

  /* A small diamond between one hint and the next. */
  .item {
    display: flex;
    align-items: center;
  }

  /* A hint the device in hand has no key for is not shown: it must not be the first of the bar. */
  .keys.nokeys,
  .pad.nopad,
  :global(html[data-ml-input='gamepad']) .auto.nopad,
  :global(html:not([data-ml-input='gamepad'])) .auto.nokeys {
    display: none;
  }

  .dot {
    flex: none;
    width: calc(var(--u) * 4);
    height: calc(var(--u) * 4);
    margin: 0 calc(var(--u) * 6);
    background: var(--ls-metal-soft);
    transform: rotate(45deg);
  }
</style>
