<script>
  // Biggie Traits' Homeowner screen, shown once at the start of the game: a house for each trait of the mod's
  // list, its price, what it costs each week, and what the mod says of it. The player visits one to see it, or
  // buys it. The movie could not be closed, and neither can this: back does nothing.
  //   menu       the plugin's { houses, serial } (docs/contracts/uiext.md, kind "homeowner")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): "visit|<house>" or "purchase|<house>", the house from 1
  //   hints      what the keys do here, for the bar at the foot (bind it)
  //
  // Up and down choose a house. Accept, or right, moves to the two buttons, and left or up comes back; accept on a
  // button answers. A button shows the key the game has for it (the movie's did, and pressing that key in the game
  // did the same), when the mod gave one.
  import { untrack } from 'svelte';
  import { figure } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Button from '@lodestar/ui/Button.svelte';

  let { menu, sent = false, say, hints = $bindable([]) } = $props();

  const ROW = 64;

  const houses = $derived(menu.houses ?? []);
  let at = $state(0);
  let zone = $state('list'); // 'list', or 'buttons'
  let button = $state(1); // 0 Visit, 1 Purchase
  let list = $state();
  let serial = untrack(() => menu.serial);

  $effect.pre(() => {
    const now = menu.serial;
    untrack(() => {
      if (now === serial) return;
      serial = now;
      at = Math.min(at, Math.max(0, houses.length - 1));
    });
  });

  const house = $derived(houses[at]);

  function choose(which) {
    if (sent || !house) return;
    say?.(`${which}|${at + 1}`, true);
  }

  export function act(action, event) {
    if (action === 'cancel' || action === 'back') return;
    if (zone === 'list') {
      if (list?.act(action, event)) return;
      if (event.repeat) return;
      if ((action === 'accept' || action === 'right') && house) zone = 'buttons';
      return;
    }
    if (event.repeat) return;
    if (action === 'left') {
      if (button === 1) button = 0;
      else zone = 'list';
    } else if (action === 'right') button = 1;
    else if (action === 'up') zone = 'list';
    else if (action === 'accept') choose(button === 0 ? 'visit' : 'purchase');
  }

  $effect(() => {
    hints = [
      zone === 'list' ? house && { action: 'accept', label: 'Choose', onpick: () => (zone = 'buttons') } : { action: 'accept', label: button === 0 ? 'Visit' : 'Purchase', onpick: () => choose(button === 0 ? 'visit' : 'purchase') },
      zone === 'buttons' && { action: 'left', label: 'Back to houses', onpick: () => (zone = 'list') },
    ].filter(Boolean);
  });
</script>

<Dialog art="gold" kicker="Homeowner" title="Choose a house" width={1040}>
  <div class="homes">
    <section class="list">
      <div class="rows" style:height="calc(var(--u) * {Math.min(6, Math.max(houses.length, 3)) * ROW})">
        <List
          bind:this={list}
          items={houses}
          bind:selected={at}
          rowHeight={ROW}
          key={(item) => item}
          quiet={zone !== 'list'}
          label="Houses"
          onselect={() => (zone = 'list')}
          onpick={(item, index) => {
            at = index;
            zone = 'buttons';
          }}
        >
          {#snippet row(item, spot)}
            <Row label={item.title} sub="{figure(item.price)} gold" selected={spot.selected && zone === 'list'} />
          {/snippet}
          {#snippet empty()}
            <Empty icon="info" title="No houses." note="The mod sent none." />
          {/snippet}
        </List>
      </div>
    </section>

    <section class="detail">
      {#if house}
        <h3>{house.title}</h3>
        <div class="figures">
          <div class="figure"><span class="value">{figure(house.price)}</span><span class="name">Price in gold</span></div>
          <div class="figure"><span class="value">{figure(house.weekly)}</span><span class="name">Each week</span></div>
        </div>
        <p class="text">{house.text}</p>
        <div class="buttons">
          <span class="button">
            <Button label="Visit" kind="ghost" selected={zone === 'buttons' && button === 0} onpick={() => choose('visit')} />
          </span>
          <span class="button">
            <Button label="Purchase" kind="action" selected={zone === 'buttons' && button === 1} onpick={() => choose('purchase')} />
          </span>
        </div>
      {/if}
    </section>
  </div>
</Dialog>

<style>
  .homes {
    display: flex;
    gap: var(--ls-s5);
    margin: 0 calc(var(--u) * -12);
    text-align: left;
  }

  .list {
    flex: 0 0 42%;
    min-width: 0;
  }

  .rows {
    display: flex;
    min-height: 0;
  }

  .detail {
    flex: 1;
    min-width: 0;
    padding-right: calc(var(--u) * 12);
  }

  h3 {
    margin: 0 0 var(--ls-s3);
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track);
    line-height: var(--ls-leading-heading);
    overflow-wrap: break-word;
  }

  .figures {
    display: flex;
    gap: var(--ls-s6);
    margin-bottom: var(--ls-s4);
  }

  .figure {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .value {
    font-size: var(--ls-text-title);
    line-height: var(--ls-leading-tight);
    color: var(--ls-warm);
    overflow-wrap: anywhere;
  }

  .name {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .text {
    margin: 0 0 var(--ls-s5);
    min-height: calc(var(--u) * 110);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
    overflow-wrap: break-word;
  }

  .buttons {
    display: flex;
    gap: var(--ls-s4);
  }

  .button {
    display: flex;
    align-items: center;
  }

  .button :global(.cap) {
    margin-left: var(--ls-s2);
  }
</style>
