<script>
  // The system tab's help page (what a page gets and may export is in System.svelte): the game's help topics
  // in one plate, the selected topic's title and text in the plate beside it.
  // 'open' is answered { topics: [{ index, text }] }, in the order the game's menu has them. 'text|<index>'
  // is answered { text: { index, title, lines } }: each line a list of pieces, a piece plain text or
  // { key: <the game's name for a button> } where the text names a control. Game text is only ever drawn as
  // text. When the game does not answer as expected the plugin shows the game's own Journal.
  // Up and down move over the topics. Accept or right goes into a text longer than its window, where up and
  // down move the text, and left, cancel or back return to the topics. PageUp and PageDown (the pad's
  // triggers) and the wheel move the text from either.
  // Typing narrows the topics to those whose name holds what was typed (filter.svelte.js), and the topic the
  // page was left on is found again when it comes back (memory.js).
  import { onMount } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import KeyCap from '@lodestar/ui/KeyCap.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';
  import { unit } from '@lodestar/ui/unit';

  let { send, hint } = $props();

  // A line of the text in screen units, which is what one step of the text is. The style sheet has the same.
  const line = 34;

  let topics = $state(null); // null until the plugin has answered
  let at = $state(0); // the selected topic
  let texts = $state({}); // the texts the game has given, by the topic's index
  let reading = $state(false); // up and down move the text, not the selection
  let long = $state(false); // the text is longer than its window: there is something to go into
  let area = $state(); // the text's window: ScrollArea.svelte, which takes the wheel and draws the bar
  let holder = $state(); // the room the window has
  let body = $state(); // the text itself
  const asked = new Set(); // the indexes of the topics whose text was asked for

  const filter = new Filter({ armed: () => !!topics?.length, onchange: refilter });
  const shown = $derived(topics && (filter.text.trim() ? topics.filter((t) => filter.test(t.text)) : topics));
  const topic = $derived(shown?.[at]);

  // What was typed changed: the selected topic stays selected while it still matches, and the first that does
  // is selected when it no longer does.
  let pointed = null;
  $effect(() => {
    pointed = topic?.index ?? pointed;
  });
  function refilter() {
    reading = false;
    at = Math.max(0, shown.findIndex((t) => t.index === pointed));
  }
  const text = $derived(topic ? texts[topic.index] : undefined);

  onMount(() => send('open'));

  export function update(message) {
    if (message.topics) {
      topics = message.topics;
      at = Math.min(at, Math.max(0, shown.length - 1));
    }
    if (message.text) texts[message.text.index] = message.text;
  }

  // The text of the selected topic is asked for once.
  $effect(() => {
    if (!topic || asked.has(topic.index)) return;
    asked.add(topic.index);
    send(`text|${topic.index}`);
  });

  // Another text starts at its top, and is one to go into only when it is longer than its window.
  $effect(() => {
    text;
    if (!area || !holder || !body) return;
    area.toTop();
    const more = body.offsetHeight > holder.clientHeight + 1;
    long = more;
    if (!more) reading = false;
  });

  $effect(() => {
    if (filter.typing) hint([{ caption: 'Enter', text: 'Done' }, { caption: 'Esc', text: 'Clear' }]);
    else hint([...(reading ? [{ caption: 'PgUp PgDn', text: 'Page' }] : long ? [{ action: 'accept', text: 'Read' }] : []), ...(filter.active ? [{ caption: 'Esc', text: 'Clear filter' }] : [])]);
  });

  function select(to) {
    at = to;
    reading = false;
  }

  // Moves the text by so many of its lines, or by a window of it less one line for 'page'.
  function move(lines, page = 0) {
    if (!area || !holder) return;
    const tall = holder.clientHeight / unit();
    area.scroll((lines * line + page * (tall - line)) / (line * 3));
  }

  // Cancel and back leave the text for the topics; from the topics they are left to the tab, which leaves
  // the page.
  export function action(what, event) {
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (what === 'pageUp' || what === 'pageDown') {
      move(0, what === 'pageUp' ? -1 : 1);
    } else if (reading) {
      if (by) move(by * 2);
      else if ((what === 'left' || what === 'cancel' || what === 'back') && !event.repeat) reading = false;
    } else if (by) {
      if (shown?.length) at = (at + by + shown.length) % shown.length;
    } else if ((what === 'accept' || what === 'right') && !event.repeat) {
      reading = long;
    } else {
      return false;
    }
    return true;
  }

  // The keyboard's PageUp and PageDown.
  export function key(event) {
    const page = event.code === 'PageDown' ? 1 : event.code === 'PageUp' ? -1 : 0;
    if (page) move(0, page);
    return !!page;
  }

  // The game's names for the pad's buttons start with the pad's ('360_A').
  const ofPad = (name) => /^360_/.test(name);
  const button = (name) => name.replace(/^360_/, '');
</script>

<div class="help">
  <div class="topics">
    <Panel art="help" kicker={topics?.length ? `${topics.length} topics` : ''} title="Help" flush>
      {#if topics?.length}
        <!-- The list has the mouse and the wheel: either on a topic leaves the text for the topics. -->
        <div class="window" onwheel={() => (reading = false)}>
          <FilterField {filter} count={shown.length} total={topics.length} inset={38} />
          <List
            items={shown}
            bind:selected={at}
            label="Help topics"
            quiet={reading}
            same={(t) => t.index}
            place="journal/help"
            onselect={() => (reading = false)}
            onpick={(t, to) => select(to)}
          >
            {#snippet row(t, here)}
              <Row label={t.text} find={filter.text} selected={here.selected && !reading} tone={here.selected && reading ? 'ice' : ''} />
            {/snippet}
            {#snippet empty()}
              <Empty icon="search" title="No topic is called that." note="Esc clears the filter." />
            {/snippet}
          </List>
        </div>
      {:else}
        <div class="middle">
          {#if topics}
            <Empty art="help" title="No help topics." />
          {:else}
            <Spinner label="Asking the game..." />
          {/if}
        </div>
      {/if}
    </Panel>
  </div>

  {#if topic}
    <div class="topic">
      <Panel art="read" kicker="{at + 1} of {topics.length}" title={text?.title ?? topic.text ?? ''}>
        <!-- The text's window. While the keys are in the text it is lit as the chosen row of a list is. -->
        <div class="text" class:reading bind:this={holder}>
          <span class="light"></span>
          <ScrollArea bind:this={area} step={line * 3}>
            <div class="body" bind:this={body}>
              {#each text?.lines ?? [] as pieces, i (i)}
                <p>{#each pieces as piece, j (j)}{#if typeof piece === 'string'}{piece}{:else}<KeyCap label={button(piece.key)} pad={ofPad(piece.key)} />{/if}{/each}</p>
              {/each}
            </div>
          </ScrollArea>
          {#if !text}<div class="wait"><Spinner /></div>{/if}
        </div>
      </Panel>
    </div>
  {/if}
</div>

<style>
  /* Fills the box the tab gives a page: the topics in a plate at the left, the chosen one's text in a plate
     beside it. The plates' widths and the gap between them are the frame's (--uf); what is in them follows the
     UI scale (--u). */
  .help {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .topics {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 400);
  }

  .topic {
    display: flex;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--uf) * 28);
  }

  .help :global(.panel) {
    flex: 1;
  }

  .window {
    display: flex;
    flex: 1;
    flex-direction: column;
    min-height: 0;
  }

  /* What a plate says when it has nothing to list, or waits for the game: in its middle. */
  .middle {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    min-height: 0;
  }

  /* The room the text has. */
  .text {
    position: relative;
    display: flex;
    flex: 1;
    min-height: 0;
    padding-left: var(--ls-s5);
  }

  /* The lit bar at the text's left while the keys are in it. */
  .light {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .reading .light {
    opacity: 1;
  }

  /* Its line height is what one step of the text is (`line`, in the script). */
  .body {
    max-width: calc(var(--u) * 860);
    padding-right: var(--ls-s4);
    font-size: var(--ls-text-body);
    line-height: calc(var(--u) * 34);
    color: var(--ls-ink-2);
    transition: color var(--ls-t2) ease;
  }

  .reading .body {
    color: var(--ls-ink);
  }

  p {
    margin: 0;
    white-space: pre-wrap;
    overflow-wrap: break-word;
  }

  p + p {
    margin-top: calc(var(--u) * 14);
  }

  /* A key or a button of the pad the text names, by its name, in the line of the text. */
  .body :global(.cap) {
    margin: 0 calc(var(--u) * 3) calc(var(--u) * 3);
    vertical-align: middle;
  }

  .wait {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
  }
</style>
