<script>
  // UIExtensions' text entry: one line of text on a plate, with Accept and Cancel.
  //   menu       the plugin's { text, serial }: the text the field starts with, which may be empty
  //   sent       the answer is on its way: nothing more is taken
  //   onanswer   (accepted, text): Accept with the text, or Cancel
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // The field has the keys while the plate is up (TextEntry.svelte). Enter (the pad's A) accepts, and only with
  // some text, as UIExtensions' movie did: Accept is greyed out while the field is empty. Escape, Tab and the
  // pad's B cancel. A text the mod starts the field with is selected, so the first key typed replaces it.
  import { untrack } from 'svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import TextEntry from '@lodestar/ui/TextEntry.svelte';

  let { menu, sent = false, onanswer, hints = $bindable([]) } = $props();

  let text = $state(untrack(() => menu.text ?? ''));
  let field = $state();
  let serial = untrack(() => menu.serial);

  // The mod set the text again while the plate was up: the field takes it, as the movie's did.
  $effect.pre(() => {
    const now = menu.serial;
    untrack(() => {
      if (now === serial) return;
      serial = now;
      text = menu.text ?? '';
      field?.focus();
    });
  });

  const ready = $derived(menu.empty === true || text.length > 0);

  function accept() {
    if (ready && !sent) onanswer?.(true, text);
  }

  function cancel() {
    if (!sent) onanswer?.(false, '');
  }

  export function act(action, event) {
    if (event.repeat) return;
    if (action === 'accept') accept();
    else if (action === 'cancel' || action === 'back') cancel();
  }

  // Tab cancels from the field, as in the movie; the field would otherwise hand the keys on.
  function onKey(event) {
    if (event.code !== 'Tab') return;
    event.preventDefault();
    if (!event.repeat) cancel();
  }

  $effect(() => {
    hints = [
      ready && { action: 'accept', keys: ['Enter'], label: 'Accept', onpick: accept },
      { action: 'cancel', keys: ['Esc'], label: 'Cancel', onpick: cancel },
    ].filter(Boolean);
  });
</script>

<Dialog art="question" title={menu.title || 'Enter text'} width={680}>
  <div class="field">
    <TextEntry bind:this={field} bind:value={text} label="Text" select={!!untrack(() => menu.text)} readonly={sent} onkey={onKey} />
  </div>
  <div class="note" class:quiet={ready}>{text.length > 0 ? `${text.length} ${text.length === 1 ? 'character' : 'characters'}` : menu.empty ? 'Nothing typed. Accepting nothing is fine.' : 'Type some text to accept it.'}</div>
  <div class="side">
    <Button label="Accept" kind="action" selected={ready} disabled={!ready} onpick={accept} />
    <Button label="Cancel" kind="ghost" onpick={cancel} />
  </div>
</Dialog>

<style>
  .field {
    padding: 0 var(--ls-s3);
  }

  .note {
    margin-top: var(--ls-s2);
    font-size: var(--ls-text-caption);
    letter-spacing: .04em;
    color: var(--ls-mute);
  }

  .note.quiet {
    color: var(--ls-faint);
  }

  .side {
    display: flex;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .side :global(.button) {
    margin: var(--ls-s2) calc(var(--u) * 9) 0;
  }
</style>
