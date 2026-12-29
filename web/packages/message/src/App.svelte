<script>
  // The game's message box: its text and its buttons, on a plate that rises over whatever is under it.
  // What the page shows comes with 'show' (its state) or, when the game shows another message while the box is
  // up, as an update: 'text', 'buttons', 'cancel' (the button that backing out presses, below 0 for none),
  // 'vertical' (the buttons under one another) and 'serial', which the page sends back with a press:
  // 'press|<serial>|<button>'. One press for a message: the next comes with the next message.
  // docs/contracts/message.md has every message.
  //
  // A short first line set apart by an empty line is the message's heading ("The Warrior Stone"). A text
  // longer than its window scrolls: down reads on before it moves to the next button, up goes back through
  // the buttons before it goes back up the text, PageUp and PageDown and the wheel move the text alone, and
  // left and right always move between the buttons. More than three buttons stand under one another, in a
  // list that keeps the chosen one in view.
  // Escape and the pad's B are always the page's: a message is answered, not left.
  // Everything else is the menu shell's.
  import { onMount, tick } from 'svelte';
  import { connectMenu, listWindow, pointerMoved, showRow, wheelList } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';

  // A heading is one line of no more than this many characters.
  const HEADING = 44;
  // A text of more than this many characters is set to the left on a wider plate, to be read.
  const LONG = 320;
  // A label of more than this many characters is not repeated in the hint for backing out.
  const HINT = 22;

  let box = $state(null); // { text, buttons, cancel, vertical, serial }
  let at = $state(0);
  let keys = $state({});
  let pressed = $state(false); // a press is on its way
  let rows = $state(null); // the list of buttons under one another
  let seen = $state(null); // how much of that list shows, for its bar
  let area = $state(); // the text, when it scrolls
  let pressTimer = 0;
  let menu;

  function take(message) {
    clearTimeout(pressTimer);
    box = message?.buttons?.length ? message : null;
    at = 0;
    pressed = false;
  }

  function onShow(state, bound) {
    keys = bound;
    take(state);
    menu.holdEscape(true);
  }

  function onHide() {
    clearTimeout(pressTimer);
    box = null;
    pressed = false;
  }

  function press(button) {
    if (!box || pressed || button < 0 || button >= box.buttons.length) return;
    pressed = true;
    menu.send(`press|${box.serial}|${button}`);
    clearTimeout(pressTimer);
    pressTimer = setTimeout(() => {
      pressed = false;
    }, 1500);
  }

  function move(by) {
    const count = box.buttons.length;
    at = (at + by + count) % count;
  }

  function onAction(action, event) {
    if (!box) return;
    if (action === 'left') move(-1);
    else if (action === 'right') move(1);
    else if (action === 'down') area?.scroll(1) || move(1);
    else if (action === 'up') (at === 0 && area?.scroll(-1)) || move(-1);
    else if (event.repeat) return;
    else if (action === 'accept') press(at);
    else if (action === 'cancel' || action === 'back') press(box.cancel);
  }

  // PageUp and PageDown move the text. A letter key presses the button whose label starts with that letter,
  // when one button alone does. Never a key bound to a menu action: with the game's own keys those are W, A,
  // S, D and E.
  function onKey(event) {
    if (!box) return;
    if (event.code === 'PageUp' || event.code === 'PageDown') return void area?.scroll(event.code === 'PageUp' ? -4 : 4);
    const letter = /^Key([A-Z])$/.exec(event.code)?.[1];
    const typing = event.target instanceof HTMLInputElement || event.target instanceof HTMLTextAreaElement;
    if (!letter || event.repeat || typing) return;
    if (Object.values(keys).some((codes) => codes.includes(event.code))) return;
    const starts = box.buttons.flatMap((label, i) => (label.trim()[0]?.toUpperCase() === letter ? [i] : []));
    if (starts.length === 1) press(starts[0]);
  }

  // The message as a heading and what is said under it.
  const said = $derived.by(() => {
    const all = String(box?.text ?? '').replace(/\r\n?/g, '\n').trim();
    const cut = all.indexOf('\n\n');
    const head = cut > 0 ? all.slice(0, cut).trim() : '';
    if (head && head.length <= HEADING && !head.includes('\n') && !/[.?!,;:]$/.test(head)) return { title: head, text: all.slice(cut).trim() };
    return { title: '', text: all };
  });

  const long = $derived(said.text.length > LONG);
  const stacked = $derived(!!box && (box.vertical || box.buttons.length > 3));
  // A question has more than one answer.
  const art = $derived(box && box.buttons.length > 1 ? 'question' : 'info');

  const hints = $derived(
    box
      ? [
          { action: 'accept', label: 'Choose', onpick: () => press(at) },
          ...(box.cancel >= 0 && box.cancel < box.buttons.length
            ? [{ action: 'cancel', label: box.buttons[box.cancel].length <= HINT ? box.buttons[box.cancel] || 'Back' : 'Back', onpick: () => press(box.cancel) }]
            : []),
        ]
      : [],
  );

  const look = () => (seen = listWindow(rows));

  // The chosen button stays in view in a list longer than its window.
  $effect(() => {
    const chosen = at;
    if (!rows) return;
    tick().then(() => {
      showRow(rows, chosen);
      look();
    });
  });

  // Rows that change their height under the chosen one (a font that came late, a window of another size)
  // would move it out of view: it is shown again.
  const watch = window.ResizeObserver
    ? new ResizeObserver(() => {
        showRow(rows, at);
        look();
      })
    : null;
  function sized(row) {
    watch?.observe(row);
    return { destroy: () => watch?.unobserve(row) };
  }

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate: take });
    window.addEventListener('keydown', onKey);
    window.addEventListener('resize', look);
    return () => {
      clearTimeout(pressTimer);
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('resize', look);
      watch?.disconnect();
    };
  });
</script>

<Screen scrim={false}>
  {#if box}
    <div class="menu" class:sent={pressed}>
      {#key box.serial}
        <Dialog {art} title={said.title} width={long ? 860 : 680}>
          <div class="said" class:long class:bare={!said.text}>
            {#if said.text}
              <div class="text" class:less={stacked}>
                <ScrollArea bind:this={area}><div class="words">{said.text}</div></ScrollArea>
              </div>
            {/if}

            {#if stacked}
              <div class="pick">
                <div
                  class="rows"
                  bind:this={rows}
                  onwheel={(event) => {
                    wheelList(rows, event);
                    look();
                  }}
                >
                  {#each box.buttons as label, i (i)}
                    <div class="row" use:sized><Button {label} kind="ghost" selected={at === i} onenter={(event) => pointerMoved(event) && (at = i)} onpick={() => press(i)} /></div>
                  {/each}
                </div>
                {#if seen}
                  <Scrollbar
                    top={seen.top}
                    size={seen.size}
                    onseek={(top) => {
                      rows.scrollTop = top * rows.scrollHeight;
                      look();
                    }}
                  />
                {/if}
              </div>
            {:else}
              <div class="side">
                {#each box.buttons as label, i (i)}
                  <Button {label} kind={i === box.cancel ? 'ghost' : 'action'} selected={at === i} onenter={(event) => pointerMoved(event) && (at = i)} onpick={() => press(i)} />
                {/each}
              </div>
            {/if}
          </div>
        </Dialog>
      {/key}

      <div class="foot"><HintBar bound={keys} {hints} /></div>
    </div>
  {/if}
</Screen>

<style>
  /* The bar of hints at the foot, over the dialog's own veil. Where it stands is the frame's (--uf). */
  .menu {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  .foot {
    position: absolute;
    right: calc(var(--uf) * 96);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 96);
    z-index: 60;
  }

  /* A press is on its way: the plate waits for the game. */
  .sent :global(.dialog) {
    opacity: .7;
    transition: opacity var(--ls-t2) ease;
  }

  .said {
    display: flex;
    flex-direction: column;
  }

  /* The game's line breaks are kept. The text has a window no taller than this: a longer one scrolls. The
     window is the plate's, as its width is (--uf): at a smaller UI scale more of the text fits in it. */
  .text {
    display: flex;
    max-height: calc(var(--uf) * 500);
  }

  .text.less {
    max-height: calc(var(--uf) * 280);
  }

  .words {
    padding: 0 var(--ls-s3);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    white-space: pre-wrap;
    overflow-wrap: break-word;
    color: var(--ls-ink-2);
  }

  .long .words {
    text-align: left;
  }

  /* Up to three buttons beside one another. A label too long for that takes a line of its own. */
  .side {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .bare .side,
  .bare .pick {
    margin-top: 0;
  }

  .bare .pick {
    padding-top: 0;
    border-top: 0;
  }

  .side :global(.button) {
    max-width: 100%;
    margin: var(--ls-s2) calc(var(--u) * 9) 0;
  }

  /* More than three, under one another: a list with a window of its own. */
  .pick {
    display: flex;
    margin-top: var(--ls-s4);
    padding-top: var(--ls-s3);
    border-top: 1px solid rgba(var(--ls-gold-rgb), .2);
  }

  /* The list's window is the plate's, as the text's is (--uf). */
  .rows {
    flex: 1;
    min-width: 0;
    max-height: calc(var(--uf) * 436);
    overflow: hidden;
  }

  /* Room round each button for its ring and its marks. */
  .row {
    padding: calc(var(--u) * 5) calc(var(--u) * 14);
  }

  /* A button of the list is as tall as its label needs: an answer is read whole, up to three lines of it. */
  .row :global(.button) {
    width: 100%;
    height: auto;
    min-height: var(--ls-control-height);
    padding-top: calc(var(--u) * 9);
    padding-bottom: calc(var(--u) * 9);
  }

  .row :global(.button .label) {
    display: -webkit-box;
    min-width: 0;
    overflow: hidden;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 3;
    line-height: 1.3;
    white-space: normal;
    overflow-wrap: break-word;
  }

  /* Beside one another, a label longer than its button is cut short, not let out of it. */
  .side :global(.button .label) {
    min-width: 0;
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }
</style>
