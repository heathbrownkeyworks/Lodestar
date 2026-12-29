<script>
  // What stands over a mod's page and must be answered: the dialog an option opens (a slider, a list of choices,
  // a colour, a text to type), the key a key map option waits for, and a question the mod asks (ShowMessage).
  // One at a time, in one Dialog that rises and sinks.
  //   dialog    the plugin's { kind, index, ... } (docs/contracts/mcm.md), or null
  //   option    the option the dialog is for, as the page has it
  //   keying    { index, text, unmap } while a key is awaited, or null
  //   message   the plugin's { text, accept, cancel }, or null
  // The page's own questions come the same way, with what the plugin's leave to the option: a dialog's `title`
  // and `kicker`; a list's `marks` (an icon for a row, by its place) and `deletable` (the rows that may be
  // deleted: a Delete button, and T, for the row chosen); an input's `most` (the longest text it takes).
  //   onaccept  (kind, value): the dialog was accepted: 'slider' a number, 'menu' an index, 'color' a colour,
  //             'input' a text, 'keymap' a key's name ('' to clear it), 'message' true or false, 'menuDelete'
  //             the index of a row to delete
  //   oncancel  (kind): it was left
  //   choice    the row of a list or the swatch the keys are on (bind it to read it)
  // The page hands its keys on: action(name, event) and key(event) are true when the dialog used them.
  import { tick } from 'svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import { plain, formatValue, hex } from './text.js';

  let { dialog = null, option = null, keying = null, message = null, onaccept, oncancel, choice = $bindable(0) } = $props();

  // A question goes over a dialog: the mod asks it from the dialog's Accept, or about the key just pressed.
  const kind = $derived(message ? 'message' : keying ? 'keymap' : dialog?.kind && dialog.kind !== 'none' ? dialog.kind : '');
  const open = $derived(!!kind);

  // What the dialog shows stays while it sinks.
  let shown = $state({ kind: '' });
  $effect(() => {
    if (kind) shown = { kind, dialog, option, keying, message };
  });

  let value = $state(0); // the slider's
  let text = $state(''); // the field's
  let button = $state(0); // the chosen button
  let slider = $state();
  let field = $state();
  let list = $state();

  // SkyUI's colour dialog: a palette of the colours a mod is likely to want, by hue, and the mod's own colour.
  const palette = [
    0xffffff, 0xd9d9d9, 0xa6a6a6, 0x737373, 0x404040, 0x000000, 0xf4e4c1, 0xcfae74,
    0xff4040, 0xd26d62, 0x8b1e1e, 0xff8c40, 0xe0a040, 0xffd84a, 0xfff2a0, 0xb8a040,
    0x7cdc6a, 0x3fd6b0, 0x2a8a4a, 0x2f5f3a, 0xa9d4f5, 0x6ac8ff, 0x3a7bd5, 0x1c3a8a,
    0x6a7dff, 0x9d6aff, 0xc77dff, 0xff7dc7, 0xff4fa0, 0x8a3a6a, 0x5c4033, 0x9c7a54,
  ];
  const columns = 8;

  // A dialog that comes up starts where the mod set it.
  $effect(() => {
    if (kind !== 'input') field?.blur();
    if (kind === 'slider') value = dialog?.start ?? 0;
    else if (kind === 'menu') choice = Math.max(0, dialog?.start ?? 0);
    else if (kind === 'color') choice = palette.indexOf(((Number(dialog?.start) || 0) & 0xffffff) >>> 0);
    else if (kind === 'input') {
      text = dialog?.text ?? '';
      tick().then(() => {
        if (kind === 'input') field?.focus();
      });
    }
    button = 0;
  });

  const range = $derived(kind === 'slider' ? { min: dialog.min, max: dialog.max, step: dialog.interval > 0 ? dialog.interval : 1 } : null);
  const title = $derived(plain(shown.option?.text ?? shown.keying?.text ?? shown.dialog?.title ?? ''));
  const deletable = $derived(shown.kind === 'menu' && !!shown.dialog?.deletable?.includes(choice));

  // The buttons of each, left to right: the first is what accept does.
  const buttons = $derived.by(() => {
    switch (shown.kind) {
      case 'message':
        return [{ label: plain(shown.message.accept) || 'Accept' }, ...(shown.message.cancel ? [{ label: plain(shown.message.cancel) }] : [])];
      case 'keymap':
        return [...(shown.keying.unmap ? [{ label: 'Clear key', kind: 'ghost' }] : []), { label: 'Cancel', kind: 'ghost' }];
      case 'menu':
        if (shown.dialog.deletable) return [{ label: 'Accept' }, ...(deletable ? [{ label: 'Delete', kind: 'danger' }] : []), { label: 'Cancel' }];
        return [{ label: 'Accept' }, ...(hasDefault() ? [{ label: 'Default' }] : []), { label: 'Cancel' }];
      case 'slider':
      case 'color':
        return [{ label: 'Accept' }, ...(hasDefault() ? [{ label: 'Default' }] : []), { label: 'Cancel' }];
      case 'input':
        return [{ label: 'Accept' }, { label: 'Cancel' }];
      default:
        return [];
    }
  });

  function hasDefault() {
    const d = shown.dialog;
    if (!d) return false;
    if (d.kind === 'slider') return d.default !== undefined;
    return d.default !== undefined && d.default >= 0;
  }

  function accept() {
    if (kind === 'slider') onaccept?.('slider', value);
    else if (kind === 'menu') onaccept?.('menu', choice);
    else if (kind === 'color') onaccept?.('color', choice >= 0 ? palette[choice] : ((Number(dialog.start) || 0) & 0xffffff) >>> 0);
    else if (kind === 'input') {
      const typedIn = field;
      onaccept?.('input', text);
      typedIn?.blur();
    } else if (kind === 'message') onaccept?.('message', true);
  }

  function cancel() {
    if (kind === 'message') onaccept?.('message', false);
    else {
      const typedIn = kind === 'input' ? field : null;
      oncancel?.(kind);
      typedIn?.blur();
    }
  }

  // The mod's default, chosen: the player still accepts it. In a list whose rows may be deleted, the row chosen
  // is deleted instead.
  function toDefault() {
    if (kind === 'menu' && dialog.deletable) {
      if (dialog.deletable.includes(choice)) onaccept?.('menuDelete', choice);
      return;
    }
    if (!hasDefault()) return;
    if (kind === 'slider') value = dialog.default;
    else if (kind === 'menu') choice = dialog.default;
    else if (kind === 'color') {
      const def = ((Number(dialog.default) || 0) & 0xffffff) >>> 0;
      const at = palette.indexOf(def);
      choice = at;
      if (at < 0) onaccept?.('color', def);
    }
  }

  function press(at) {
    const label = buttons[at]?.label;
    if (label === 'Accept' || (kind === 'message' && at === 0)) accept();
    else if (label === 'Default') toDefault();
    else if (label === 'Delete') onaccept?.('menuDelete', choice);
    else if (label === 'Clear key') onaccept?.('keymap', '');
    else cancel();
  }

  export function action(name, event) {
    if (!kind) return false;
    if (name === 'cancel' || name === 'back') {
      if (!event.repeat) cancel();
      return true;
    }
    if (kind === 'keymap') return true; // the key is read in key()
    if (name === 'accept') {
      if (!event.repeat) {
        if (kind === 'message' || kind === 'input') press(button);
        else accept();
      }
      return true;
    }
    if (name === 'tertiary') {
      toDefault();
      return true;
    }
    if (kind === 'slider' && (name === 'left' || name === 'right')) slider?.nudge(name === 'left' ? -1 : 1);
    else if (kind === 'menu' && (name === 'up' || name === 'down' || name === 'pageUp' || name === 'pageDown')) list?.act(name, event);
    else if (kind === 'color') {
      const at = Math.max(0, choice);
      if (name === 'left') choice = Math.max(0, at - 1);
      else if (name === 'right') choice = Math.min(palette.length - 1, at + 1);
      else if (name === 'up') choice = at >= columns ? at - columns : at;
      else if (name === 'down') choice = at + columns < palette.length ? at + columns : at;
    } else if ((kind === 'message' || kind === 'input') && (name === 'left' || name === 'right')) {
      button = Math.max(0, Math.min(buttons.length - 1, button + (name === 'left' ? -1 : 1)));
    }
    return true;
  }

  // The keys that are no menu action: T for the default, and, while a key is awaited, the key itself.
  export function key(event) {
    if (!kind) return false;
    if (kind === 'keymap') {
      // Escape leaves without a key, as in SkyUI's panel: it is never a key a mod can take.
      if (event.code === 'Escape') return false;
      event.preventDefault();
      event.stopPropagation();
      if (!event.repeat) onaccept?.('keymap', event.code);
      return true;
    }
    if (event.code === 'KeyT' && kind !== 'input' && !event.repeat) {
      toDefault();
      return true;
    }
    return false;
  }

  // While a key is awaited, the mouse's buttons and wheel are keys too (SKSE's codes 256 to 265), but a click on
  // the dialog's own buttons is theirs.
  const mouseNames = { 0: 'Mouse1', 2: 'Mouse2', 1: 'Mouse3', 3: 'Mouse4', 4: 'Mouse5' };
  export function mouse(event) {
    if (kind !== 'keymap' || event.target?.closest?.('button')) return false;
    const name = event.type === 'wheel' ? (event.deltaY < 0 ? 'WheelUp' : 'WheelDown') : mouseNames[event.button];
    if (!name) return false;
    event.preventDefault();
    event.stopPropagation();
    onaccept?.('keymap', name);
    return true;
  }

  // And the pad's buttons, by the plugin's names for them (Page.cpp). B is left to cancel, as Escape is.
  const padNames = {
    south: 'A', west: 'X', north: 'Y', leftShoulder: 'LB', rightShoulder: 'RB', leftTrigger: 'LT', rightTrigger: 'RT',
    back: 'Back', start: 'Start', leftThumb: 'LeftStick', rightThumb: 'RightStick',
    dpadUp: 'DpadUp', dpadDown: 'DpadDown', dpadLeft: 'DpadLeft', dpadRight: 'DpadRight',
  };
  export function pad(input) {
    if (kind !== 'keymap' || input.phase !== 'press') return false;
    const name = padNames[input.control];
    if (!name) return false;
    onaccept?.('keymap', name);
    return true;
  }

  const sliderText = $derived(shown.kind === 'slider' ? formatValue(shown.option?.value, value) : '');
</script>

<Dialog {open} kicker={shown.kind === 'message' ? '' : (shown.dialog?.kicker ?? 'Mod Configuration')} {title} {buttons} bind:selected={button} onpick={press} width={shown.kind === 'color' ? 700 : 640}>
  {#if shown.kind === 'slider' && range}
    <div class="slider">
      <div class="big">{sliderText}</div>
      <Slider bind:this={slider} bind:value min={range.min} max={range.max} step={range.step} selected label={title} />
      <div class="ends"><span>{formatValue(shown.option?.value, range.min)}</span><span>{formatValue(shown.option?.value, range.max)}</span></div>
    </div>
  {:else if shown.kind === 'menu'}
    {@const menuOptions = shown.dialog?.options ?? []}
    <div class="choices" style:height="calc(var(--u) * {Math.min(8, Math.max(1, menuOptions.length)) * 52})">
      <List bind:this={list} items={menuOptions} bind:selected={choice} rowHeight={52} label={title} onpick={(o, at) => onaccept?.('menu', at)}>
        {#snippet row(text, here)}
          <Row label={plain(text)} selected={here.selected} mark={here.index === shown.dialog.start ? 'check' : (shown.dialog.marks?.[here.index] ?? '')} value={here.index === shown.dialog.default ? 'Default' : ''} />
        {/snippet}
      </List>
    </div>
  {:else if shown.kind === 'color'}
    <div class="colors">
      <div class="palette">
        {#each palette as color, at}
          <button class="swatch" class:chosen={at === choice} style:background={hex(color)} aria-label={hex(color)} onmouseenter={() => (choice = at)} onclick={() => onaccept?.('color', color)}></button>
        {/each}
      </div>
      <div class="now">
        <span class="was" style:background={hex(shown.dialog.start)}></span>
        <span class="arrow">→</span>
        <span class="will" style:background={hex(choice >= 0 ? palette[choice] : shown.dialog.start)}></span>
        <span class="code">{hex(choice >= 0 ? palette[choice] : shown.dialog.start).toUpperCase()}</span>
      </div>
    </div>
  {:else if shown.kind === 'input'}
    <input class="entry" aria-label={title} bind:this={field} bind:value={text} maxlength={shown.dialog?.most} spellcheck="false" onblur={() => kind === 'input' && field?.focus()} />
  {:else if shown.kind === 'keymap'}
    <div class="await">
      <div class="press">Press a key</div>
      <div class="note">A key, a mouse button or a button of the pad. Escape leaves the key as it is.</div>
      <div class="caps"><KeyCap label="?" /></div>
    </div>
  {:else if shown.kind === 'message'}
    <p class="question">{plain(shown.message.text)}</p>
  {/if}
</Dialog>

<style>
  .slider {
    display: flex;
    flex-direction: column;
    padding: var(--ls-s3) var(--ls-s3) 0;
  }

  /* The slider across the dialog, not at the shared one's own width. */
  .slider :global(.slider) {
    width: 100%;
  }

  .big {
    margin-bottom: var(--ls-s4);
    font-size: var(--ls-text-display);
    font-weight: 300;
    text-align: center;
    color: var(--ls-ink);
    font-variant-numeric: tabular-nums;
  }

  .ends {
    display: flex;
    justify-content: space-between;
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-caption);
    color: var(--ls-mute);
  }

  .choices {
    display: flex;
    margin: 0 calc(var(--u) * -12);
  }

  .colors {
    display: flex;
    flex-direction: column;
    align-items: center;
  }

  .palette {
    display: flex;
    flex-wrap: wrap;
    width: calc(var(--u) * 8 * 64);
  }

  .swatch {
    width: calc(var(--u) * 52);
    height: calc(var(--u) * 40);
    margin: calc(var(--u) * 6);
    padding: 0;
    border: 1px solid rgba(var(--ls-ink-rgb), 0.35);
    border-radius: calc(var(--u) * 4);
    cursor: pointer;
    transition:
      transform var(--ls-t2) var(--ls-ease-out),
      box-shadow var(--ls-t2) ease;
  }

  .swatch.chosen {
    border-color: var(--ls-ink);
    transform: scale(1.12);
    box-shadow:
      0 0 0 2px rgba(var(--ls-ice-rgb), 0.8),
      0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), 0.5);
  }

  .now {
    display: flex;
    align-items: center;
    margin-top: var(--ls-s4);
    color: var(--ls-mute);
  }

  .was,
  .will {
    width: calc(var(--u) * 64);
    height: calc(var(--u) * 28);
    border: 1px solid rgba(var(--ls-ink-rgb), 0.55);
    border-radius: calc(var(--u) * 3);
  }

  .arrow {
    margin: 0 var(--ls-s3);
  }

  .code {
    margin-left: var(--ls-s3);
    letter-spacing: 0.06em;
    color: var(--ls-ink-2);
  }

  /* As the name asked for in Crafting's dialog. */
  .entry {
    display: block;
    width: 100%;
    margin: 0;
    padding: calc(var(--u) * 10) 0;
    border: 0;
    outline: 0;
    box-sizing: border-box;
    font: inherit;
    font-size: var(--ls-text-heading);
    letter-spacing: inherit;
    text-align: center;
    color: var(--ls-ink);
    background:
      linear-gradient(90deg, rgba(var(--ls-ice-rgb), 0), rgba(var(--ls-ice-rgb), 0.9) 20%, rgba(var(--ls-ice-rgb), 0.9) 80%, rgba(var(--ls-ice-rgb), 0)) left bottom / 100% 1px no-repeat,
      linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, 0.05));
  }

  .entry::selection {
    color: var(--ls-ink);
    background: rgba(var(--ls-ice-rgb), 0.32);
  }

  .await {
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: var(--ls-s3) 0;
  }

  .press {
    font-size: var(--ls-text-heading);
    color: var(--ls-ink);
  }

  .note {
    margin-top: var(--ls-s2);
    color: var(--ls-mute);
  }

  .caps {
    margin-top: var(--ls-s4);
    animation: ls-pulse 1.6s ease-in-out infinite;
  }

  @keyframes ls-pulse {
    0%,
    100% {
      opacity: 0.45;
    }
    50% {
      opacity: 1;
    }
  }

  .question {
    margin: 0;
    white-space: pre-wrap;
    text-align: center;
    color: var(--ls-ink-2);
  }
</style>
