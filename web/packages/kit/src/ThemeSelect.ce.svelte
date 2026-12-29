<svelte:options
  customElement={{
    tag: 'ls-theme-select',
    shadow: 'none',
    props: {
      value: { type: 'String', reflect: true },
    },
    extend: early,
  }}
/>

<script>
  // A mod's theme dropdown as <ls-theme-select>: one of Lodestar's themes, stepped as a Choice is. With Lodestar
  // installed the page has been given Lodestar's theme, and the dropdown reads "Follows Lodestar" and cannot be
  // changed; without it the choice is the mod's own, raised as 'change' with { theme } for the mod to save, and
  // applied. With one theme there is nothing to choose, so the element is hidden. Built from the kit's Choice,
  // not a native select, which Ultralight draws poorly.
  import Choice from '@lodestar/ui/Choice.svelte';
  import { early } from './early.js';
  import { themes } from './themes.js';
  import { theme, lodestarTheme } from './theme.svelte.js';

  let { value } = $props();
  const host = $host();
  let inner;

  // Read once, when the control is made: a theme added before then is listed.
  const list = themes.map((one) => ({ value: one.id, label: one.label }));
  const follows = [{ value: 'lodestar', label: 'Follows Lodestar' }];

  const options = $derived(theme.fromLodestar ? follows : list);
  // What it shows is always the shared state, so two selects and Lodestar's own call stay in step; the element's
  // value is only a mirror of it for the page to read.
  const shown = $derived(theme.fromLodestar ? 'lodestar' : theme.id);

  $effect(() => {
    value = theme.id;
  });

  $effect(() => {
    host.style.display = list.length === 1 ? 'none' : '';
  });

  // One stop for Tab, as Choice is: the group takes focus, its steps do not. A locked one takes none.
  $effect(() => {
    options;
    host.querySelector('[role=group]')?.setAttribute('tabindex', theme.fromLodestar ? '-1' : '0');
    for (const step of host.querySelectorAll('[role=group] > button')) step.tabIndex = -1;
  });

  $effect(() => {
    const down = (event) => {
      if (theme.fromLodestar || (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight')) return;
      event.preventDefault();
      event.stopPropagation();
      inner?.nudge(event.key === 'ArrowLeft' ? -1 : 1);
    };
    host.addEventListener('keydown', down);
    return () => host.removeEventListener('keydown', down);
  });

  function changed(next) {
    if (!lodestarTheme(next)) return;
    host.dispatchEvent(new CustomEvent('change', { detail: { theme: next }, bubbles: true }));
  }
</script>

<Choice bind:this={inner} {options} value={shown} disabled={theme.fromLodestar} label="Theme" onchange={changed} />
