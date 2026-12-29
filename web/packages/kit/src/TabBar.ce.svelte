<svelte:options
  customElement={{
    tag: 'ls-tab-bar',
    shadow: 'none',
    props: {
      tabs: { type: 'Array' },
      selected: { type: 'String', reflect: true },
      size: { type: 'String' },
      stacked: { type: 'Boolean' },
      tight: { type: 'Boolean' },
      align: { type: 'String' },
      keys: { type: 'Array' },
      pad: { type: 'Array' },
      device: { type: 'String' },
    },
    extend: early,
  }}
/>

<script>
  // Lodestar's TabBar as <ls-tab-bar>. tabs are { id, label, icon, art, count, disabled }, JSON in the attribute;
  // selected is the chosen tab's id. keys and pad are what is printed at the two ends: ['Q', 'E'], ['LB', 'RB'].
  // A 'select' event with { id } whenever the chosen tab changes, by the mouse, the keys or the page.
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import { early } from './early.js';
  import { pressKeys } from './press.js';

  // No defaults here: the inner TabBar's own apply when a prop is not given, so they cannot drift apart.
  let { tabs, selected = $bindable(), size, stacked, tight, align, keys, pad, device } = $props();
  const host = $host();

  // The chosen tab as last told, so 'select' is raised only when it changes.
  let chosen = selected;
  $effect(() => {
    if (selected === chosen) return;
    chosen = selected;
    host.dispatchEvent(new CustomEvent('select', { detail: { id: selected }, bubbles: true }));
  });

  // A focused tab answers its own keys: Enter or Space chooses it; Left and Right choose the tab beside it, over
  // those that are disabled, and take the focus there. All of them stay out of the page; Up and Down are the
  // page's.
  const tabOf = (event) => event.target.closest?.('[role=tab]');
  $effect(() => pressKeys(host, tabOf));
  $effect(() => {
    const down = (event) => {
      if ((event.key !== 'ArrowLeft' && event.key !== 'ArrowRight') || !tabOf(event)) return;
      event.preventDefault();
      event.stopPropagation();
      const buttons = [...host.querySelectorAll('[role=tab]')];
      const by = event.key === 'ArrowLeft' ? -1 : 1;
      let at = buttons.indexOf(tabOf(event)) + by;
      while (tabs[at]?.disabled) at += by;
      if (!tabs[at]) return;
      selected = tabs[at].id;
      buttons[at].focus();
    };
    host.addEventListener('keydown', down);
    return () => host.removeEventListener('keydown', down);
  });
</script>

<TabBar {tabs} bind:selected {size} {stacked} {tight} {align} {keys} {pad} {device} />
