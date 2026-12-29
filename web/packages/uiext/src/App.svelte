<script>
  // The menus mods open in SKSE's CustomMenu: UIExtensions' list to choose from, line of text to type and wheel
  // of eight places (UILib 1's list and text prompt are drawn by the same two), and the Papyrus mods' own: Swiftly
  // Order Squad's follower commands, Streamlined Fishing's quick list, Biggie Traits' trait pick, homeowner
  // screen and mortgage papers. The plugin keeps the mod's movie open and unseen under this page, and answers the
  // mod's script for it with what the player chose here. docs/contracts/uiext.md has every message;
  // docs/design/07-uiextensions.md and 13-custom-menus.md why it is done so.
  //
  // What the page is shown with is the menu: { kind, serial, ... }, or { serial } alone when no menu waits (the
  // page then draws nothing). An update is more of the same menu, which the mod sent while it was up. The page
  // answers once for a serial, and dims until the menu goes:
  //   list|<serial>|<place>                 an entry with no children, by its place in entries; -1 backed out
  //   text|<serial>|<accepted>|<text>       1 and the text for Accept (only with some text), 0 for Cancel
  //   wheel|<serial>|<place>                an enabled place; -1 backed out
  // and as the wheel's highlight moves: wheelfocus|<serial>|<place>.
  //
  // It opens over other menus (a mod's page of the MCM, the character menu), as the message box does. Escape and
  // the pad's B are always the page's: they back out (ListMenu, TextMenu and WheelMenu say how each does).
  import { onMount } from 'svelte';
  import { connectMenu } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import ListMenu from './ListMenu.svelte';
  import TextMenu from './TextMenu.svelte';
  import WheelMenu from './WheelMenu.svelte';
  import SquadMenu from './SquadMenu.svelte';
  import ItemsMenu from './ItemsMenu.svelte';
  import TraitsMenu from './TraitsMenu.svelte';
  import HomeMenu from './HomeMenu.svelte';
  import MortgageMenu from './MortgageMenu.svelte';
  import AltStartMenu from './AltStartMenu.svelte';

  const kinds = ['list', 'text', 'wheel', 'squad', 'items', 'traits', 'homeowner', 'mortgage', 'altstart'];

  let shown = $state.raw(null); // the menu up: the plugin's state
  let opens = $state(0); // a new menu is drawn anew; an update to it is not
  let keys = $state({});
  let sent = $state(false); // the answer is on its way
  let hints = $state([]);
  let current = $state(); // the menu's own part, which takes the keys
  let menu;

  function take(state, fresh) {
    const next = kinds.includes(state?.kind) ? state : null;
    if (fresh || next?.kind !== shown?.kind) opens += 1;
    shown = next;
    sent = false;
  }

  function onShow(state, bound) {
    keys = bound;
    take(state, true);
    menu.holdEscape(true);
  }

  // One answer for a menu. The serial is the menu's as the page has it now. An answer that is not the last (a
  // follower switched, a mortgage paid: final false) leaves the menu as it is.
  function answer(text, final = true) {
    if (!shown || sent) return;
    if (final) sent = true;
    menu.send(`${shown.kind}|${shown.serial}|${text}`);
  }

  const onList = (place) => answer(String(place));
  const onText = (accepted, text) => answer(`${accepted ? 1 : 0}|${accepted ? text : ''}`);
  const onWheel = (place) => answer(String(place));
  const onFocus = (place) => shown && !sent && menu.send(`wheelfocus|${shown.serial}|${place}`);
  const ask = (image) => menu.send(`picture|${image}`);

  // The plugin's answer to a picture: not a menu, so the page keeps the one it has.
  function onUpdate(state) {
    if (state?.picture) current?.picture?.(state.picture);
    else take(state, false);
  }

  function onAction(action, event) {
    if (!shown || sent) return;
    current?.act(action, event);
  }

  function onHide() {
    shown = null;
    sent = false;
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate });
  });
</script>

<Screen scrim={false}>
  {#if shown}
    <div class="menu" class:sent>
      {#key opens}
        {#if shown.kind === 'list'}
          <ListMenu bind:this={current} bind:hints menu={shown} {sent} onanswer={onList} />
        {:else if shown.kind === 'text'}
          <TextMenu bind:this={current} bind:hints menu={shown} {sent} onanswer={onText} />
        {:else if shown.kind === 'wheel'}
          <WheelMenu bind:this={current} bind:hints menu={shown} {sent} onanswer={onWheel} onfocus={onFocus} />
        {:else if shown.kind === 'squad'}
          <SquadMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} />
        {:else if shown.kind === 'items'}
          <ItemsMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} />
        {:else if shown.kind === 'traits'}
          <TraitsMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} {ask} />
        {:else if shown.kind === 'homeowner'}
          <HomeMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} />
        {:else if shown.kind === 'altstart'}
          <AltStartMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} />
        {:else}
          <MortgageMenu bind:this={current} bind:hints menu={shown} {sent} say={answer} />
        {/if}
      {/key}

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  {/if}
</Screen>

<style>
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  /* The bar of hints at the foot, over the plate's own veil. Where it stands is the frame's (--uf). */
  .foot {
    position: absolute;
    right: calc(var(--uf) * 96);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 96);
    z-index: 60;
  }

  /* An answer is on its way: the menu waits for the game. */
  .sent :global(.dialog),
  .sent :global(.wheel) {
    opacity: .7;
    transition: opacity var(--ls-t2) ease;
  }
</style>
