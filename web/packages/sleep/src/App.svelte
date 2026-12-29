<script>
  // Waiting and sleeping: for how many hours, on a band of sky across the screen (Horizon.svelte draws it).
  // docs/contracts/sleep.md has every message.
  //
  // The state, which also comes as an update each time the game tells its own menu something: 'sleeping'
  // (else waiting), 'time' as the game writes it, 'hours' the game's menu is at, 'max' the most it takes, and
  // 'waiting': the hours are passing, and 'hours' is those left. A state with no 'max' is no menu: nothing is
  // drawn. 'hour', the hour of the day, is wanted and not sent today: without it the page reads the hour out
  // of 'time' where it can, and draws no sky, no parts of the day and no end where it cannot.
  // The page answers 'ok|<hours>', once, with a whole number from 1 to 'max'. Cancel sends 'close', which
  // while the hours pass stops them. Escape and the pad's B end the menu in the host.
  // Everything else is the menu shell's.
  import { onMount } from 'svelte';
  import { connectMenu } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Horizon from './Horizon.svelte';
  import { clockOf, endAt, beat } from './sky.js';

  let shown = $state(null); // what the game said last: { sleeping, time, max, hour }
  let hours = $state(1); // the player's count, and once they pass those left
  let waiting = $state(false);
  let total = $state(1); // the hours that are passing, all of them
  let held = $state(null); // when they end, as worked out when they began
  let keys = $state({});
  let menu;

  const counted = (value) => typeof value === 'number' && isFinite(value);
  const open = (state) => counted(state?.max) && state.max > 0;
  const left = (value) => (counted(value) ? Math.max(0, value) : 0);

  // The most the player may say: whole, and never less than one.
  const top = $derived(shown ? Math.max(1, Math.floor(shown.max)) : 1);
  const within = (value) => Math.min(top, Math.max(1, Math.round(counted(value) ? value : 1)));

  const now = $derived(shown ? clockOf(shown) : null);
  const end = $derived(waiting ? held : endAt(now, hours));

  // The hours begin to pass: how many there are, and when they end, are kept as they are now.
  function begin(count) {
    waiting = true;
    total = Math.max(count, 1);
    held = endAt(now, count);
  }

  function onShow(state, bound) {
    keys = bound;
    shown = open(state) ? state : null;
    waiting = false;
    held = null;
    if (!shown) return;
    if (state.waiting) {
      hours = left(state.hours);
      begin(hours);
    } else hours = within(state.hours);
  }

  // Until the hours pass, how many is the player's to say.
  function onUpdate(message) {
    if (!open(message)) return;
    shown = message;
    if (message.waiting) {
      const next = left(message.hours);
      if (!waiting) begin(next);
      hours = next;
      total = Math.max(total, next);
    } else {
      waiting = false;
      held = null;
      hours = within(hours);
    }
  }

  function onHide() {
    shown = null;
    waiting = false;
    held = null;
  }

  function set(count) {
    if (shown && !waiting) hours = within(count);
  }

  const step = (by) => set(hours + by);

  function go() {
    if (!shown || waiting) return;
    begin(hours);
    menu.send(`ok|${hours}`);
  }

  const leave = () => menu.close();

  function onAction(action, event) {
    if (!shown) return;
    if (action === 'left' || action === 'right') {
      const by = event.repeat ? Math.max(1, Math.round(top / 20)) : 1;
      step(action === 'left' ? -by : by);
    } else if (action === 'up' || action === 'down') {
      // To the start of the next part of the day, or back to the last.
      set(beat(now, hours, action === 'up' ? 1 : -1, top));
    } else if (event.repeat) return;
    else if (action === 'accept') go();
    else if (action === 'cancel') leave();
  }

  const hints = $derived(
    waiting
      ? [{ action: 'cancel', label: 'Stop', onpick: leave }]
      : [
          { action: ['left', 'right'], label: 'Hours' },
          ...(now ? [{ action: ['up', 'down'], label: 'Part of the day' }] : []),
          { action: 'accept', label: shown?.sleeping ? 'Sleep' : 'Wait', onpick: go },
          { action: 'cancel', label: 'Back', onpick: leave },
        ],
  );

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
  });
</script>

{#if shown}
  <Screen ambient>
    <Horizon sleeping={!!shown.sleeping} time={shown.time} {hours} {top} {waiting} {total} {now} {end} {keys} {hints} {set} {step} {go} {leave} />
  </Screen>
{/if}
