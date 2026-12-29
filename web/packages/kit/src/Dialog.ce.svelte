<svelte:options
  customElement={{
    tag: 'ls-dialog',
    shadow: 'none',
    props: {
      // On unless "false" (flag.js).
      open: { type: 'String' },
      heading: { type: 'String' },
      kicker: { type: 'String' },
      icon: { type: 'String' },
      art: { type: 'String' },
      buttons: { type: 'Array' },
      selected: { type: 'Number', reflect: true },
      width: { type: 'Number' },
      inline: { type: 'Boolean' },
    },
    extend: holder,
  }}
/>

<script>
  // Lodestar's Dialog as <ls-dialog>. What the page writes inside it is its body; el.body takes more later, even
  // while it is closed. Its title is the heading attribute, as title on any element is the browser's own tooltip.
  // buttons is a list of labels or of Button's fields ({ label, kind, icon, art }), JSON in the attribute. Events:
  // 'pick' { index, button } (the page's own entry) when one is chosen, and 'select' { index } when the lit one
  // changes, by the pointer or by the page; el.selected is the lit one, and the selected attribute follows it.
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import { holder, placeContent, takeContent } from './content.js';
  import { flag } from './flag.js';

  // No defaults here, so the inner Dialog's own apply, but for selected: the lit button is bound both ways, and
  // Svelte refuses to bind a value that is not there to a prop with a default. 0 is Dialog's own.
  let { open, heading, kicker, icon, art, buttons, selected = $bindable(0), width, inline } = $props();
  const host = $host();
  takeContent(host);
  let body = $state();

  $effect(() => placeContent(host, body));

  // A plain label is a button with that label.
  const shown = $derived(buttons?.map((button) => (typeof button === 'string' ? { label: button } : button)));

  // The lit button as last told, so 'select' is raised only when it changes.
  let lit = selected;
  $effect(() => {
    if (selected === lit) return;
    lit = selected;
    host.dispatchEvent(new CustomEvent('select', { detail: { index: selected }, bubbles: true }));
  });

  // A page that moves real focus (Tab, Magelight's pad) lands on a button, which answers its own keys: Enter or
  // Space picks it and is kept from the page. Some browsers also click a button on the key-up of Space, so that is
  // stopped too, or one press would pick twice. Buttons in this dialog's own body are the page's; a dialog inside
  // another element's body is still this one.
  $effect(() => {
    const button = (event) => {
      const found = event.target.closest?.('[role=dialog] button');
      const box = found?.closest('[data-part=content]');
      return found && !(box && host.contains(box)) ? found : null;
    };
    const down = (event) => {
      if ((event.key !== 'Enter' && event.key !== ' ') || !button(event)) return;
      event.preventDefault();
      event.stopPropagation();
      if (!event.repeat) button(event).click();
    };
    const up = (event) => {
      if (event.key === ' ' && button(event)) event.preventDefault();
    };
    host.addEventListener('keydown', down);
    host.addEventListener('keyup', up);
    return () => {
      host.removeEventListener('keydown', down);
      host.removeEventListener('keyup', up);
    };
  });

  function picked(index) {
    host.dispatchEvent(new CustomEvent('pick', { detail: { index, button: buttons[index] }, bubbles: true }));
  }
</script>

<Dialog open={flag(open)} title={heading} {kicker} {icon} {art} buttons={shown} bind:selected {width} {inline} onpick={picked}>
  <div class="ls-content" data-part="content" bind:this={body}></div>
</Dialog>
