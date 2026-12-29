<script>
  // Alternate Perspective's starting-origin picker: the categories from Data/SKSE/AlternatePerspective/*.json
  // on the left, and the highlighted origin's description and sub-locations on the right.
  //   menu       the plugin's { title, noSubOptions, categories, serial } (docs/contracts/uiext.md, kind "altstart")
  //   sent       the answer is on its way: nothing more is taken
  //   say        (text, final): "<catIndex>", "<catIndex>|<subIndex>", or "-1" when cancelled
  //   hints      what the keys do here, for the bar at the foot (bind it)
  import { onMount, untrack } from 'svelte';
  import { Filter } from '@lodestar/ui';
  import Dialog from '@lodestar/ui/Dialog.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  let { menu, sent = false, say, hints = $bindable([]) } = $props();

  const ROW = 52;
  const SHOWN = 9;
  const SUB_ROW = 48;
  const SUB_SHOWN = 6;

  const categories = $derived(menu.categories ?? []);
  const title = $derived(String(menu.title ?? '').trim() || 'Choose your fate');
  const noSubOptions = $derived(String(menu.noSubOptions ?? '').trim() || 'No additional options available.');

  let at = $state(0);
  let subAt = $state(0);
  let zone = $state('main'); // 'main', 'sub', or 'buttons'
  let button = $state(1); // 0 Random, 1 Choose
  let mainList = $state();
  let subList = $state();
  let descArea = $state();
  let kept = -1;

  const filter = new Filter({ armed: () => !sent, onchange: () => (at = Math.max(0, rows.indexOf(kept))) });
  const rows = $derived(
    filter.text.trim()
      ? categories
          .map((_, place) => place)
          .filter(
            (place) =>
              filter.test(categories[place].text) ||
              (categories[place].suboptions ?? []).some((sub) => filter.test(sub.text)),
          )
      : categories.map((_, place) => place),
  );
  const catIndex = $derived(rows[at]);
  const category = $derived(catIndex !== undefined ? categories[catIndex] : null);
  const suboptions = $derived(category?.suboptions ?? []);
  const subRows = $derived(suboptions.map((_, idx) => idx));
  const hasSubs = $derived(suboptions.length > 0);
  const activeSub = $derived(hasSubs ? suboptions[Math.min(subAt, suboptions.length - 1)] : null);
  const activeDesc = $derived((zone === 'sub' && activeSub?.description) || category?.description || '');
  const randomIndex = $derived(categories.findIndex((c) => c.isRandom));

  $effect(() => {
    if (catIndex !== undefined) kept = catIndex;
  });

  // Reset sub-option highlight whenever the selected origin changes.
  let prevCat = untrack(() => catIndex);
  $effect(() => {
    const now = catIndex;
    if (now !== prevCat) {
      prevCat = now;
      subAt = 0;
      if (zone === 'sub' && !(categories[now]?.suboptions?.length)) {
        zone = 'main';
      }
    }
  });

  function artOf(cat) {
    if (!cat) return 'hub-map';
    if (cat.isNone) return 'map-door';
    if (cat.isRandom) return 'lodestar';
    const low = String(cat.text ?? '').toLowerCase();
    if (low.includes('inn') || low.includes('regular') || low.includes('tavern')) return 'map-inn';
    if (low.includes('shipwreck')) return 'map-shipwreck';
    if (low.includes('overseas') || low.includes('ship') || low.includes('dock')) return 'map-ship';
    if (low.includes('criminal') || low.includes('outlaw') || low.includes('bandit')) return 'bounty';
    if (low.includes('home') || low.includes('house') || low.includes('property')) return 'map-home';
    if (low.includes('vampire')) return 'vampire';
    if (low.includes('werewolf') || low.includes('hircine')) return 'werewolf';
    if (low.includes('forsworn') || low.includes('camp')) return 'map-camp';
    if (low.includes('guild')) return 'quest-side';
    if (low.includes('dragonborn') || low.includes('vanilla')) return 'quest-main';
    return 'map-landmark';
  }

  function confirmSelection() {
    if (sent || catIndex === undefined) return;
    if (hasSubs) {
      const idx = Math.max(0, Math.min(subAt, suboptions.length - 1));
      say?.(`${catIndex}|${idx}`, true);
    } else {
      say?.(String(catIndex), true);
    }
  }

  function pickMain(place) {
    if (sent || place === undefined) return;
    const cat = categories[place];
    if (!cat) return;
    if (cat.suboptions?.length) {
      zone = 'sub';
      subAt = 0;
    } else {
      say?.(String(place), true);
    }
  }

  function pickSub(idx) {
    if (sent || catIndex === undefined || !hasSubs) return;
    say?.(`${catIndex}|${idx}`, true);
  }

  function pickGlobalRandom() {
    if (sent) return;
    if (randomIndex >= 0) say?.(String(randomIndex), true);
  }

  function cancel() {
    if (sent) return;
    if (zone === 'sub' || zone === 'buttons') {
      zone = 'main';
    } else {
      say?.('-1', true);
    }
  }

  export function act(action, event) {
    if (action === 'cancel' || action === 'back') {
      if (!event.repeat) cancel();
      return;
    }
    if (zone === 'main') {
      if (mainList?.act(action, event)) return;
      if (event.repeat) return;
      if (action === 'accept') pickMain(catIndex);
      else if (action === 'right') {
        if (hasSubs) zone = 'sub';
        else zone = 'buttons';
      }
      return;
    }
    if (zone === 'sub') {
      if (subList?.act(action, event)) return;
      if (event.repeat) return;
      if (action === 'accept') pickSub(subAt);
      else if (action === 'left') zone = 'main';
      else if (action === 'right') zone = 'buttons';
      return;
    }
    if (event.repeat) return;
    if (action === 'left') {
      if (button === 0) zone = hasSubs ? 'sub' : 'main';
      else button = 0;
    } else if (action === 'right') button = 1;
    else if (action === 'up') zone = hasSubs ? 'sub' : 'main';
    else if (action === 'accept') (button === 0 ? pickGlobalRandom : confirmSelection)();
  }

  function onKey(event) {
    if (sent) return;
    const move = { PageUp: 'pageUp', PageDown: 'pageDown', Home: 'first', End: 'last' }[event.code];
    if (!move) return;
    const target = zone === 'sub' ? subList : zone === 'main' ? mainList : null;
    if (target?.act(move, event)) event.preventDefault();
  }

  const summary = $derived.by(() => {
    if (!category) return '';
    if (hasSubs && activeSub) return `${category.text}  ›  ${activeSub.text}`;
    return category.text;
  });

  $effect(() => {
    hints = filter.typing
      ? filter.hints()
      : [
          zone === 'main' &&
            catIndex !== undefined && {
              action: 'accept',
              label: hasSubs ? 'Sub-options' : 'Choose',
              onpick: () => pickMain(catIndex),
            },
          zone === 'sub' &&
            activeSub && {
              action: 'accept',
              label: 'Choose',
              onpick: () => pickSub(subAt),
            },
          zone === 'buttons' && {
            action: 'accept',
            label: button === 0 ? 'Random' : 'Choose',
            onpick: button === 0 ? pickGlobalRandom : confirmSelection,
          },
          zone === 'main' && hasSubs && { action: 'right', label: 'Sub-options', onpick: () => (zone = 'sub') },
          zone === 'sub' && { action: 'left', label: 'Origins', onpick: () => (zone = 'main') },
          filter.active && filter.clearHint(),
          { action: 'cancel', label: zone === 'main' ? 'Close' : 'Back', onpick: cancel },
        ].filter(Boolean);
  });

  onMount(() => {
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  });
</script>

<Dialog art="hub-map" kicker="Alternate Perspective · {categories.length} origins" {title} width={1180}>
  <div class="pick">
    <section class="list">
      <FilterField {filter} count={rows.length} total={categories.length} inset={38} />
      <div class="rows" style:height="calc(var(--u) * {SHOWN * ROW})">
        <List
          bind:this={mainList}
          items={rows}
          bind:selected={at}
          rowHeight={ROW}
          key={(place) => place}
          same={(place) => categories[place]?.text}
          quiet={zone !== 'main'}
          label="Origins"
          onselect={() => (zone = 'main')}
          onpick={(place) => pickMain(place)}
        >
          {#snippet row(place, spot)}
            {@const cat = categories[place]}
            {@const count = cat.suboptions?.length ?? 0}
            <Row
              label={cat.text}
              find={filter.text}
              selected={spot.selected && zone === 'main'}
              value={count ? String(count) : ''}
            >
              {#snippet lead()}<Art name={artOf(cat)} size={24} lit={spot.selected} />{/snippet}
              {#snippet trail()}{#if count}<span class="more" class:lit={spot.selected && zone === 'main'}><Icon name="right" size={16} /></span>{/if}{/snippet}
            </Row>
          {/snippet}
          {#snippet empty()}
            {#if filter.text.trim()}
              <Empty icon="search" title="No origin matches that." note="Esc clears the filter." />
            {:else}
              <Empty icon="info" title="No origins found." note="Check Data/SKSE/AlternatePerspective." />
            {/if}
          {/snippet}
        </List>
      </div>
    </section>

    <section class="detail">
      {#if category}
        <header class="head">
          <Art name={artOf(category)} size={36} glow lit />
          <div class="head-words">
            <h3>{category.text}</h3>
            {#if hasSubs}
              <div class="subcount">{suboptions.length} choices</div>
            {/if}
          </div>
        </header>

        <div class="desc">
          <ScrollArea bind:this={descArea}>
            <p>{activeDesc}</p>
          </ScrollArea>
        </div>

        <div class="subs">
          {#if hasSubs}
            <div class="subs-label" class:active={zone === 'sub'}>Starting location</div>
            <div class="sub-rows" style:height="calc(var(--u) * {SUB_SHOWN * SUB_ROW})">
              <List
                bind:this={subList}
                items={subRows}
                bind:selected={subAt}
                rowHeight={SUB_ROW}
                key={(idx) => `${catIndex}:${idx}`}
                same={(idx) => suboptions[idx]?.text}
                quiet={zone !== 'sub'}
                label="Starting locations"
                onselect={() => (zone = 'sub')}
                onpick={(idx) => pickSub(idx)}
              >
                {#snippet row(idx, spot)}
                  {@const sub = suboptions[idx]}
                  <Row label={sub.text} selected={spot.selected && zone === 'sub'}>
                    {#snippet lead()}
                      {#if sub.isRandom}
                        <Art name="lodestar" size={20} lit={spot.selected} />
                      {:else}
                        <span class="dot" class:on={spot.selected && zone === 'sub'}></span>
                      {/if}
                    {/snippet}
                  </Row>
                {/snippet}
              </List>
            </div>
          {:else}
            <div class="no-subs">
              <Empty icon="info" title={noSubOptions} note="Press Enter or Choose to begin with this origin." />
            </div>
          {/if}
        </div>
      {/if}
    </section>
  </div>

  <div class="foot">
    <div class="summary">{summary}</div>
    <div class="buttons">
      {#if randomIndex >= 0}
        <Button label="Random" kind="ghost" selected={zone === 'buttons' && button === 0} onpick={pickGlobalRandom} />
      {/if}
      <Button label="Choose" kind="action" selected={zone === 'buttons' && button === 1} disabled={catIndex === undefined} onpick={confirmSelection} />
    </div>
  </div>
</Dialog>

<style>
  .pick {
    display: flex;
    gap: var(--ls-s5);
    margin: 0 calc(var(--u) * -12);
    text-align: left;
  }

  .list {
    flex: 0 0 44%;
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .rows {
    display: flex;
    min-height: 0;
  }

  .more {
    display: flex;
    align-items: center;
    color: var(--ls-faint);
  }

  .more.lit {
    color: var(--ls-ice);
  }

  .detail {
    flex: 1;
    display: flex;
    flex-direction: column;
    min-width: 0;
    padding-right: calc(var(--u) * 12);
  }

  .head {
    display: flex;
    align-items: center;
    gap: var(--ls-s3);
    margin-bottom: var(--ls-s2);
  }

  .head-words {
    flex: 1;
    min-width: 0;
  }

  h3 {
    margin: 0;
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
    overflow-wrap: break-word;
  }

  .subcount {
    font-size: var(--ls-text-caption);
    letter-spacing: .06em;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .desc {
    height: calc(var(--u) * 112);
    margin-bottom: var(--ls-s3);
    padding-bottom: var(--ls-s2);
    border-bottom: 1px solid var(--ls-hairline);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
    overflow-wrap: break-word;
  }

  .desc p {
    margin: 0;
  }

  .subs {
    flex: 1;
    display: flex;
    flex-direction: column;
    min-height: 0;
  }

  .subs-label {
    margin-bottom: var(--ls-s2);
    font-size: var(--ls-text-caption);
    letter-spacing: .12em;
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .subs-label.active {
    color: var(--ls-ice);
  }

  .sub-rows {
    display: flex;
    min-height: 0;
  }

  .dot {
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    border: 1px solid var(--ls-metal-soft);
    transform: rotate(45deg);
  }

  .dot.on {
    border-color: var(--ls-ice);
    background: var(--ls-ice);
  }

  .no-subs {
    flex: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    min-height: calc(var(--u) * 280);
  }

  .foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-top: var(--ls-s4);
    padding: 0 var(--ls-s3);
  }

  .summary {
    font-size: var(--ls-text-small);
    letter-spacing: .04em;
    color: var(--ls-mute);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .buttons {
    display: flex;
    flex: none;
  }

  .buttons :global(.button) {
    margin-left: var(--ls-s3);
  }
</style>
