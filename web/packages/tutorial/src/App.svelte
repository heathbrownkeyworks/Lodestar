<script>
  // Lodestar Tutorial Menu: replaces Skyrim's modal Tutorial Menu (depth 10).
  // Renders the tutorial title, topic-matched painted medal and stone glow, readable editorial prose with live
  // inline KeyCap tiles for every [Control] token, a compact quick-reference controls strip when controls are
  // mentioned, and Lodestar's native Button + HintBar.
  import { onMount, tick } from 'svelte';
  import { connectMenu } from '@lodestar/ui';
  import Screen from '@lodestar/ui/Screen.svelte';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import { topicOf, isPadKey, cleanKeyLabel } from './topics.js';

  const SHORT_TEXT = 120;
  const LONG_TEXT = 380;

  let tutorial = $state(null); // { title, lines, text, button, serial }
  let keys = $state({});
  let dismissed = $state(false);
  let scrollable = $state(false);
  let area = $state();
  let holder = $state();
  let body = $state();
  let dismissTimer = 0;
  let menu;

  function take(message) {
    clearTimeout(dismissTimer);
    dismissed = false;
    if (!message || (!message.title && !message.text && !message.lines?.length)) {
      tutorial = null;
      return;
    }
    tutorial = message;
  }

  function onShow(state, bound) {
    keys = bound;
    take(state);
    if (tutorial) menu.holdEscape(true);
  }

  function onHide() {
    clearTimeout(dismissTimer);
    tutorial = null;
    dismissed = false;
  }

  function dismiss() {
    if (!tutorial || dismissed) return;
    dismissed = true;
    menu.send(`dismiss|${tutorial.serial ?? 0}`);
    clearTimeout(dismissTimer);
    dismissTimer = setTimeout(() => {
      dismissed = false;
    }, 1500);
  }

  function onAction(action, event) {
    if (!tutorial) return;
    if (action === 'down') {
      area?.scroll(1);
    } else if (action === 'up') {
      area?.scroll(-1);
    } else if (action === 'pageDown') {
      area?.scroll(4);
    } else if (action === 'pageUp') {
      area?.scroll(-4);
    } else if (event.repeat) {
      return;
    } else if (action === 'accept' || action === 'cancel' || action === 'back') {
      dismiss();
    }
  }

  function onKey(event) {
    if (!tutorial) return;
    if (event.code === 'PageUp' || event.code === 'PageDown') {
      event.preventDefault();
      area?.scroll(event.code === 'PageUp' ? -4 : 4);
    } else if ((event.code === 'Enter' || event.code === 'NumpadEnter' || event.code === 'Space') && !event.repeat) {
      event.preventDefault();
      dismiss();
    }
  }

  // Normalize lines: prefer structured `lines` (array of piece arrays from C++), else fall back to plain `text`.
  const lines = $derived.by(() => {
    if (!tutorial) return [];
    if (Array.isArray(tutorial.lines) && tutorial.lines.length) {
      return tutorial.lines.filter((line) => Array.isArray(line) && line.length > 0);
    }
    const raw = String(tutorial.text ?? '').replace(/\r\n?/g, '\n').trim();
    if (!raw) return [];
    return raw
      .split(/\n+/)
      .map((line) => line.trim())
      .filter(Boolean)
      .map((line) => [line]);
  });

  const plainText = $derived(
    lines
      .map((pieces) => pieces.map((p) => (typeof p === 'string' ? p : (p.action || cleanKeyLabel(p.key)))).join(''))
      .join('\n'),
  );

  const title = $derived(String(tutorial?.title ?? '').trim() || 'Tutorial');
  const buttonLabel = $derived(String(tutorial?.button ?? '').trim() || 'OK');
  const meta = $derived(topicOf(title, plainText));
  const brief = $derived(lines.length === 1 && plainText.length <= SHORT_TEXT);
  const wide = $derived(plainText.length > LONG_TEXT || lines.length >= 4);

  // Deduplicated quick-reference controls extracted from inline { key, action } pieces.
  const controls = $derived.by(() => {
    const seen = new Set();
    const out = [];
    for (const pieces of lines) {
      for (const piece of pieces) {
        if (typeof piece === 'object' && piece && piece.key) {
          const label = cleanKeyLabel(piece.key);
          const action = String(piece.action ?? '').trim();
          if (!label || !action) continue;
          const id = `${label}|${action.toLowerCase()}`;
          if (seen.has(id)) continue;
          seen.add(id);
          out.push({ label, pad: isPadKey(piece.key), action });
        }
      }
    }
    return out.slice(0, 6);
  });

  $effect(() => {
    lines;
    tick().then(() => {
      if (!holder || !body) {
        scrollable = false;
        return;
      }
      area?.toTop?.();
      scrollable = body.offsetHeight > holder.clientHeight + 2;
    });
  });

  const hints = $derived(
    tutorial
      ? [
          { action: 'accept', label: buttonLabel, onpick: dismiss },
          ...(scrollable ? [{ keys: ['PgUp', 'PgDn'], pad: ['LT', 'RT'], label: 'Scroll' }] : []),
          { action: 'cancel', label: 'Dismiss', onpick: dismiss },
        ]
      : [],
  );

  onMount(() => {
    menu = connectMenu({ onShow, onHide, onAction, onUpdate: take });
    window.addEventListener('keydown', onKey);
    return () => {
      clearTimeout(dismissTimer);
      window.removeEventListener('keydown', onKey);
    };
  });
</script>

<Screen scrim={false}>
  {#if tutorial}
    <div class="menu" class:sent={dismissed}>
      {#key tutorial.serial}
        <Dialog art={meta.art} kicker={meta.kicker} {title} width={wide ? 840 : 760}>
          <div class="content" class:brief>
            {#if lines.length}
              <div class="reading" bind:this={holder}>
                <ScrollArea bind:this={area} step={102}>
                  <div class="prose" bind:this={body}>
                    {#each lines as pieces, i (i)}
                      <p class:lead={i === 0 && lines.length > 1}>
                        {#each pieces as piece, j (j)}
                          {#if typeof piece === 'string'}
                            {piece}
                          {:else}
                            <KeyCap label={cleanKeyLabel(piece.key)} pad={isPadKey(piece.key)} />
                          {/if}
                        {/each}
                      </p>
                    {/each}
                  </div>
                </ScrollArea>
              </div>
            {/if}

            {#if controls.length}
              <div class="controls" aria-label="Controls">
                {#each controls as ctrl (ctrl.label + ctrl.action)}
                  <span class="ctrl-chip">
                    <KeyCap label={ctrl.label} pad={ctrl.pad} />
                    <span class="ctrl-action">{ctrl.action}</span>
                  </span>
                {/each}
              </div>
            {/if}

            <div class="action">
              <Button label={buttonLabel} kind="action" selected onpick={dismiss} />
            </div>
          </div>
        </Dialog>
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

  .foot {
    position: absolute;
    right: calc(var(--uf) * 96);
    bottom: calc(var(--uf) * 18);
    left: calc(var(--uf) * 96);
    z-index: 60;
  }

  .sent :global(.dialog) {
    opacity: .7;
    transition: opacity var(--ls-t2) ease;
  }

  .content {
    display: flex;
    flex-direction: column;
    text-align: left;
  }

  .content.brief {
    text-align: center;
  }

  .reading {
    display: flex;
    max-height: calc(var(--uf) * 340);
  }

  .prose {
    width: 100%;
    padding: calc(var(--u) * 2) var(--ls-s4) calc(var(--u) * 2) var(--ls-s3);
    font-size: var(--ls-text-body);
    line-height: calc(var(--u) * 34);
    color: var(--ls-ink-2);
  }

  .prose p {
    margin: 0;
    white-space: pre-wrap;
    overflow-wrap: break-word;
  }

  .prose p.lead {
    color: var(--ls-ink);
  }

  .prose p + p {
    margin-top: calc(var(--u) * 15);
  }

  /* Inline KeyCap tiles align cleanly with body text. */
  .prose :global(.cap) {
    margin: 0 calc(var(--u) * 4) calc(var(--u) * 3);
    vertical-align: middle;
  }

  /* Subtle quick-reference strip for controls mentioned in the tutorial. */
  .controls {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: center;
    gap: calc(var(--u) * 10) calc(var(--u) * 22);
    margin-top: var(--ls-s4);
    padding: calc(var(--u) * 14) var(--ls-s3) calc(var(--u) * 4);
    background: var(--ls-rule-soft) left top / 100% 1px no-repeat;
  }

  .ctrl-chip {
    display: inline-flex;
    align-items: center;
    gap: calc(var(--u) * 8);
  }

  .ctrl-chip :global(.cap) {
    margin-bottom: 0;
  }

  .ctrl-action {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .action {
    display: flex;
    justify-content: center;
    margin-top: var(--ls-s5);
  }
</style>
