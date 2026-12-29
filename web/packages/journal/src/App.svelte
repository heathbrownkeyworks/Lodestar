<script>
  // The Journal's frame: the three tabs, which one is up, and the way out. Each tab is a part of its own
  // (Quests.svelte, Stats.svelte, System.svelte), always mounted and drawn only while its tab is up.
  //
  // What the frame gives a part, as props:
  //   active       its tab is up
  //   send(text)   a message for the tab's code in the plugin, which gets it without the '<tab>|' the frame
  //                puts in front
  //   keys, pad    the key and pad labels for hints: keys is { up: ['KeyW'], ... }, pad { accept, cancel }
  // What a part may export, all optional:
  //   open()                  its tab has come up, on a show or a switch: ask the plugin for what it draws
  //   update(message)         the tab's code sent something (Tell): message.tab is the part's name
  //   action(action, event)   a menu action, before the frame uses it: return true when the part used it.
  //                           'cancel' and 'back' close the Journal unless the part returns true (it left a
  //                           state of its own); 'previousTab' and 'nextTab' switch tabs unless it does
  //   key(event)              any keydown, before the frame uses it: return true when the part used it
  //   hints()                 what the keys do in the part now, for the bar at the foot (HintBar.svelte's
  //                           hints). The frame adds its own after them: the tabs, and the way back unless
  //                           the part has said what cancel does.
  //   deep()                  true while the part is in a view of its own, where it keeps the tabs' keys
  // The frame sends 'tab|<0 to 2>' whenever the tab changes, so the game opens the Journal there next time.
  // Everything else is the menu shell's.
  import { onMount, tick } from 'svelte';
  import { connectMenu, padLabel } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Title from '@lodestar/ui/Title.svelte';
  import TabBar from '@lodestar/ui/TabBar.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Quests from './Quests.svelte';
  import Stats from './Stats.svelte';
  import System from './System.svelte';

  // In the order the game numbers them.
  const tabs = [
    { id: 'quests', label: 'Quests', art: 'quests', Part: Quests },
    { id: 'stats', label: 'General Stats', art: 'stats', Part: Stats },
    { id: 'system', label: 'System', art: 'system', Part: System },
  ];

  let up = $state(false);
  let tab = $state(0);
  let tabsDisabled = $state(false); // the game has shut every tab but System
  let keys = $state({});
  let pad = $state({ accept: 'A', cancel: 'B' });
  let closeKeys = []; // the game's Journal key closes the menu as it opened it
  let parts = $state([]);
  let menu;

  const open = () => tick().then(() => parts[tab]?.open?.());

  function toTab(to) {
    to = (to + tabs.length) % tabs.length;
    if (tabsDisabled || to === tab) return;
    tab = to;
    menu.send(`tab|${tab}`);
    open();
  }

  function onShow(state, bound) {
    keys = bound;
    pad = { accept: padLabel('accept'), cancel: padLabel('cancel') };
    closeKeys = state.closeKeys ?? [];
    tabsDisabled = !!state.tabsDisabled;
    tab = state.tab ?? 0;
    up = true;
    // Escape and the pad's B are the page's: a part may be in a state of its own that they leave first.
    menu.holdEscape(true);
    open();
  }

  function onUpdate(message) {
    parts[tabs.findIndex((t) => t.id === message.tab)]?.update?.(message);
  }

  function onAction(action, event) {
    if (!up || parts[tab]?.action?.(action, event)) return;
    if (action === 'previousTab') toTab(tab - 1);
    else if (action === 'nextTab') toTab(tab + 1);
    else if ((action === 'cancel' || action === 'back') && !event.repeat) menu.close();
  }

  // The keys that are this menu's alone. The menu shell's own keys come through onAction.
  function onKey(event) {
    if (!up || parts[tab]?.key?.(event) || event.repeat) return;
    if (closeKeys.includes(event.code)) menu.close();
    else if (event.code === 'Digit1') toTab(0);
    else if (event.code === 'Digit2') toTab(1);
    else if (event.code === 'Digit3') toTab(2);
  }

  // The bar at the foot: what the part's keys do now, then the frame's own.
  const hints = $derived.by(() => {
    const part = (up && parts[tab]?.hints?.()) || [];
    return [
      ...part,
      ...(tabsDisabled || parts[tab]?.deep?.() ? [] : [{ keys: ['1-3'], pad: ['LB', 'RB'], label: 'Tabs' }]),
      ...(part.some((hint) => hint.action === 'cancel') ? [] : [{ action: 'cancel', label: 'Back', onpick: () => onAction('cancel', {}) }]),
    ];
  });

  function onHide() {
    up = false;
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

<div class="journal" class:up>
  <Screen ambient>
    <div class="menu">
      <div class="top">
        <div class="where"><Title name="Journal" art="journal" /></div>
        <TabBar
          tabs={tabs.map((t, i) => ({ id: t.id, label: t.label, art: t.art, disabled: tabsDisabled && tab !== i }))}
          selected={tabs[tab].id}
          onselect={(id) => toTab(tabs.findIndex((t) => t.id === id))}
          keys={[]}
          pad={[]}
        />
        <div class="where"></div>
      </div>

      <div class="sheet">
        {#each tabs as t, i (t.id)}
          <t.Part bind:this={parts[i]} active={up && tab === i} send={(text) => menu.send(`${t.id}|${text}`)} {keys} {pad} />
        {/each}
      </div>

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  </Screen>
</div>

<style>
  /* The page is always there; it is drawn while the Journal is up. */
  .journal {
    display: none;
  }

  .journal.up {
    display: block;
  }

  /* The menu's name and its tabs, the tab's own part, and the bar of hints at the foot. Where these stand is
     the frame's (--uf): they keep their places at any UI scale, and what is in them follows it (--u). */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    padding: calc(var(--uf) * 40) calc(var(--uf) * 96) calc(var(--uf) * 18);
    animation: ls-rise var(--ls-t4) var(--ls-ease-out) both;
  }

  /* As tall as the name and the tabs are at full size, so the sheet under it starts where it always has: at a
     smaller UI scale they stand at the band's foot. */
  .top {
    display: flex;
    align-items: flex-end;
    flex: none;
    min-height: calc(var(--uf) * 92);
  }

  /* The name at the left, and as much room at the right, so the tabs stand in the middle. */
  .where {
    flex: 1 1 0;
  }

  /* The tab's own part fills this: it is the positioned box a part lays itself out in. */
  .sheet {
    position: relative;
    flex: 1;
    min-height: 0;
    margin: calc(var(--uf) * 30) 0 calc(var(--uf) * 22);
  }

  /* Over a part's dialog: the hints say what the keys do in it. */
  .foot {
    position: relative;
    z-index: 60;
    flex: none;
  }
</style>
