<script>
  // One setting: its name at the left, its control at the right. The chosen one has the same light as the
  // chosen row of a list.
  //   label, note   the setting's name, and a quieter line under it
  //   tip           what the setting does, as the tooltip when the pointer rests on it (ui/src/tips.js)
  //   art           a painted icon (Art.svelte) before the name
  //   selected      the keys or the pad are on it
  //   disabled      it cannot be changed now
  //   onenter       the pointer came onto it, for a page that has the mouse choose
  import { pointerMoved } from '../index.js';
  import Art from './Art.svelte';

  let { label = '', note = '', tip = '', art = '', selected = false, disabled = false, onenter, leading, children } = $props();
</script>

<div class="field" class:selected class:disabled role="group" aria-label={label} title={tip || undefined} onmousemove={(event) => pointerMoved(event) && onenter?.()}>
  <span class="light"><span class="bar"></span></span>
  {#if leading}<span class="art">{@render leading()}</span>{:else if art}<span class="art"><Art name={art} size={40} glow lit={selected} /></span>{/if}
  <div class="text">
    <div class="label">{label}</div>
    {#if note}<div class="note">{note}</div>{/if}
  </div>
  <div class="control">{@render children?.()}</div>
</div>

<style>
  .field {
    position: relative;
    display: flex;
    align-items: center;
    min-height: calc(var(--u) * 58);
    box-sizing: border-box;
    padding: calc(var(--u) * 8) var(--ls-s4) calc(var(--u) * 8) var(--ls-s5);
    /* A faint line under every setting, which fades at both ends. */
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .09) 12%, rgba(255, 255, 255, .09) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  /* The light on the chosen setting, as on the chosen row of a list. */
  .light {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .bar {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .selected .light {
    opacity: 1;
  }

  .art {
    position: relative;
    flex: none;
    margin-right: calc(var(--u) * 14);
  }

  /* The name and what is under it. The chosen setting's steps a little to the right. */
  .text {
    position: relative;
    flex: 1;
    min-width: 0;
    margin-right: var(--ls-s5);
    transition: transform var(--ls-t2) var(--ls-ease-out);
  }

  .selected .text {
    transform: translateX(calc(var(--u) * 5));
  }

  .label {
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .selected .label {
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--ls-ice-rgb), .5);
  }

  .note {
    font-size: calc(var(--u) * 14.5);
    line-height: 1.3;
    letter-spacing: .04em;
    color: var(--ls-faint);
  }

  .selected .note {
    color: var(--ls-mute);
  }

  .control {
    position: relative;
    display: flex;
    align-items: center;
    flex: none;
  }

  .disabled .text,
  .disabled .art,
  .disabled .control {
    opacity: .45;
  }
</style>
