<script>
  // How many? The question before items go into the player's inventory: one item ("How many?"), or every item
  // of the list as it is filtered ("Add all 1,904 items? How many of each?"). The count starts at 1 and stays
  // between 1 and 9,999 whatever is done to it:
  //   left, right            1 down or up; held, 1 a step and then 10 once half a second has gone
  //   PageDown, PageUp       10 down or up (the keyboard's: up is more)
  //   the pad's triggers     10 down (the left) or up (the right), as the d-pad's left and right go
  //   digits                 typed: the first replaces the count, the next go on the end of it; leading
  //                          zeros are dropped
  //   Backspace              takes the last digit off. A field left empty reads as 1.
  // Accept adds, Escape (the pad's B) or cancel steps out. The number is drawn by the page from the keys it is
  // sent, with no native text field, so nothing hangs on the game's browser giving a field the keys.
  //   ask       null for no question, { item, name, art } for one item, { all: count, art } for Add all, with
  //             each: the count asked for once it has been sent
  //   adding    the Add all asked is running: the dialog says "Adding…" and takes no answer
  //   onanswer  (count): the player answered, with the count, or with null for no
  // The page hands on the menu actions with act() and the other keys with key(); both are true when the
  // question took them. hints is what the keys do now, for the bar at the foot (bind it).
  import { figure } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';

  let { ask = null, adding = false, onanswer, hints = $bindable([]) } = $props();

  const LEAST = 1;
  const MOST = 9999;
  // A held left or right steps by 1 until this long after it was pressed, and by 10 from then on.
  const FASTER_MS = 500;

  let typed = $state('1'); // the count as drawn: digits, or '' for none
  let fresh = true; // the next digit typed replaces the count
  let heldSince = 0; // when the left or right that is held was pressed

  const count = $derived(typed === '' ? LEAST : Number(typed));
  const clamp = (value) => Math.min(MOST, Math.max(LEAST, value));
  const up = $derived(!!ask);

  // A new question starts at 1.
  let asked = null;
  $effect(() => {
    if (ask === asked) return;
    asked = ask;
    typed = '1';
    fresh = true;
  });

  function set(value) {
    typed = String(clamp(value));
  }

  function step(by) {
    set(count + by);
    fresh = true;
  }

  // Zeros before any other digit are none of the count: the field stays empty (read as 1) while it holds only
  // zeros, so 0 then 5 is 5, and never 9,999 from a run of zeros.
  function type(digit) {
    const next = (fresh ? '' : typed) + digit;
    typed = Number(next) === 0 ? '' : String(clamp(Number(next)));
    fresh = false;
  }

  function erase() {
    typed = typed.slice(0, -1);
    fresh = false;
  }

  function answer(yes) {
    if (adding) return;
    onanswer?.(yes ? count : null);
  }

  // A left or right held down: 1 a step at first, then 10.
  function held(by, event) {
    const now = performance.now();
    if (!event.repeat) heldSince = now;
    step(by * (event.repeat && now - heldSince >= FASTER_MS ? 10 : 1));
  }

  export function act(action, event = {}) {
    if (!up) return false;
    if (action === 'back' || action === 'cancel') {
      // While an Add all runs, stepping out leaves it running: the page offers no other until it is done.
      if (!event.repeat) adding ? onanswer?.(null) : answer(false);
    } else if (adding) {
      // Nothing else is asked while it runs.
    } else if (action === 'left' || action === 'right') {
      held(action === 'left' ? -1 : 1, event);
    } else if (action === 'pageUp' || action === 'pageDown') {
      // The pad's triggers, which no key stands for: the left less, the right more.
      step(action === 'pageUp' ? -10 : 10);
    } else if (action === 'accept') {
      if (!event.repeat) answer(true);
    }
    return true;
  }

  export function key(event) {
    if (!up) return false;
    if (adding || event.ctrlKey || event.altKey || event.metaKey) return true;
    const digit = /^(?:Digit|Numpad)(\d)$/.exec(event.code)?.[1];
    if (digit !== undefined) type(digit);
    else if (event.code === 'Backspace') erase();
    else if (event.code === 'PageUp' || event.code === 'PageDown') step(event.code === 'PageUp' ? 10 : -10);
    else return true;
    event.preventDefault();
    return true;
  }

  const items = (count) => `${figure(count)} ${count === 1 ? 'item' : 'items'}`;
  // While an Add all runs, what it is adding.
  const title = $derived(
    !ask ? '' : ask.all === undefined ? 'How many?' : adding ? `${items(ask.all)}, ${figure(ask.each ?? 1)} of each` : `Add all ${items(ask.all)}?`,
  );

  $effect(() => {
    hints = adding
      ? [{ action: 'back', keys: ['Esc'], label: 'Hide', onpick: () => onanswer?.(null) }]
      : [
          { action: 'accept', keys: ['Enter'], label: ask?.all !== undefined ? 'Add all' : 'Add', onpick: () => answer(true) },
          { action: ['left', 'right'], label: 'Change' },
          { keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'By 10' },
          { action: 'back', keys: ['Esc'], label: 'Back', onpick: () => answer(false) },
        ];
  });
</script>

<Dialog
  open={up}
  art={ask?.art ?? ''}
  kicker={ask && ask.all === undefined ? 'Add to your inventory' : 'Add all'}
  {title}
  buttons={up && !adding ? [{ label: ask?.all !== undefined ? 'Add all' : 'Add' }, { label: 'Back', kind: 'ghost' }] : []}
  selected={0}
  onpick={(at) => answer(at === 0)}
  width={680}
>
  {#if ask}
    {#if adding}
      <div class="adding"><Spinner label="Adding…" size={64} /></div>
    {:else}
      <div class="what">
        {#if ask.all !== undefined}
          How many of each?
        {:else}
          <span class="name">{ask.name}</span>
        {/if}
      </div>
      <div class="count">
        <button class="arrow" aria-label="One fewer" tabindex="-1" disabled={count <= LEAST} onclick={() => step(-1)}><Icon name="left" size={26} /></button>
        <div class="number" role="spinbutton" aria-label="How many" aria-valuenow={count} aria-valuemin={LEAST} aria-valuemax={MOST} class:empty={typed === ''}>
          {typed === '' ? figure(LEAST) : figure(count)}<span class="caret"></span>
        </div>
        <button class="arrow" aria-label="One more" tabindex="-1" disabled={count >= MOST} onclick={() => step(1)}><Icon name="right" size={26} /></button>
      </div>
      <div class="range">Type a number, from 1 to 9,999</div>
    {/if}
  {/if}
</Dialog>

<style>
  /* Every length is in the page's --u: what is in a frame, at the UI scale. */
  .what {
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  /* One line: a long name ends in an ellipsis. */
  .name {
    display: block;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
  }

  .count {
    display: flex;
    align-items: center;
    justify-content: center;
    margin-top: var(--ls-s4);
  }

  /* The count, large, in a well of dark stone with a line of ice under it. */
  .number {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    min-width: calc(var(--u) * 200);
    height: calc(var(--u) * 76);
    margin: 0 var(--ls-s4);
    padding: 0 var(--ls-s4);
    box-sizing: border-box;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 46);
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 18) rgba(var(--ls-ice-rgb), .45);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), .85), rgba(var(--ls-ice-rgb), 0)) center bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(0, 0, 0, .45), rgba(0, 0, 0, .2));
  }

  /* Empty: the 1 it reads as, faint. */
  .number.empty {
    color: var(--ls-faint);
    text-shadow: none;
  }

  /* Where the next digit goes: a steady bar, which costs no frames, as in a list's filter. */
  .caret {
    flex: none;
    width: 2px;
    height: calc(var(--u) * 40);
    margin-left: calc(var(--u) * 6);
    background: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gold-rgb), .7);
  }

  .arrow {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 52);
    height: calc(var(--u) * 52);
    padding: 0;
    border: 1px solid rgba(var(--ls-gold-rgb), .45);
    border-radius: 50%;
    color: var(--ls-ink-2);
    background: radial-gradient(circle at 50% 35%, rgba(255, 255, 255, .08), rgba(0, 0, 0, .3));
    cursor: pointer;
    transition: color var(--ls-t2) ease, border-color var(--ls-t2) ease;
  }

  .arrow:hover {
    color: var(--ls-ink);
    border-color: rgba(var(--ls-gold-rgb), .9);
  }

  .arrow:disabled {
    opacity: .35;
    cursor: default;
  }

  .range {
    margin-top: var(--ls-s3);
    font-size: var(--ls-text-small);
    color: var(--ls-faint);
  }

  .adding {
    display: flex;
    justify-content: center;
    padding: var(--ls-s3) 0;
  }
</style>
