<script>
  // The Journal's stats tab: the game's categories, and the selected one's stats laid out as a page; under the
  // categories, what the game's Journal shows in its bottom bar (the level, the way to the next one, the date),
  // with the player's name. The part asks its code with 'list' each time the tab comes up and is answered with
  //   { categories: [{ text, stats: [{ text, value }] }], player: { name, level, progress, date } }
  //
  // A category's page: its headline stats as large figures across the top, a group of stats that are best
  // compared as bars where the category has one (the foes felled by kind, the quests done by questline, the
  // bounty by hold), and the rest in two columns under "Other". Which stats are which is known by the game's
  // English names; a stat with another name goes under Other, and a category none of whose names are known
  // has its first stats as its headline. A stat that is 0 is dimmed, and H (the pad's Y) hides them.
  //
  // The keys move in the categories. PageUp and PageDown (the pad's triggers) scroll a page longer than its
  // plate. Typing narrows the page to the stats whose name holds what was typed (filter.svelte.js), shown in
  // two columns. The part is always mounted, so the category, and whether the zeros are hidden, are kept until
  // the game quits. What the frame gives a part and what a part may export is in App.svelte.
  import { figure, keyLabel, padLabel, Filter } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Marked from '@lodestar/ui/Marked.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import FilterField from '@lodestar/ui/Filter.svelte';

  let { active, send, keys } = $props();

  // The key that hides the stats that are 0. The pad's is 'tertiary' (Y).
  const zerosKey = 'KeyH';

  // The game's six categories, in its order, by their English names: the painted icon of each, and how its page
  // is laid out. A category is known by its name, or else by where it stands.
  //   heads   the headline stats, by name
  //   bars    { label, names } or { label, test }: the stats drawn as bars, by name or by a test of the name
  const order = ['general', 'quest', 'combat', 'magic', 'crafting', 'crime'];
  const layouts = {
    general: { art: 'stat-general', heads: ['Days Passed', 'Locations Discovered', 'Dungeons Cleared', 'Most Gold Carried'] },
    quest: {
      art: 'stat-quest',
      heads: ['Quests Completed', 'Questlines Completed', 'Misc Objectives Completed'],
      bars: { label: 'Completed by questline', test: (name) => / quests completed$/i.test(name) },
    },
    combat: {
      art: 'stat-combat',
      heads: ['People Killed', 'Critical Strikes', 'Favorite Weapon'],
      bars: { label: 'Enemies defeated', names: ['People Killed', 'Undead Killed', 'Creatures Killed', 'Animals Killed', 'Automatons Killed', 'Daedra Killed'] },
    },
    magic: { art: 'stat-magic', heads: ['Dragon Souls Collected', 'Shouts Learned', 'Favorite Spell', 'Favorite School'] },
    crafting: { art: 'stat-crafting', heads: ['Weapons Made', 'Armor Made', 'Potions Mixed', 'Magic Items Made'] },
    crime: {
      art: 'stat-crime',
      heads: ['Total Lifetime Bounty', 'Largest Bounty', 'Items Stolen', 'Locks Picked'],
      bars: { label: 'Bounty by hold', test: (name) => / bounty$/i.test(name) },
    },
  };
  const layoutOf = (category, at) => layouts[String(category?.text ?? '').trim().toLowerCase()] ?? layouts[order[at]] ?? null;
  const artOf = (category, at) => layoutOf(category, at)?.art ?? 'stats';

  // How tall a category's row is, in screen units.
  const categoryRow = 64;

  let categories = $state(null); // null until the plugin has answered
  let player = $state({});
  let category = $state(0); // the selected one
  let hideZeros = $state(false);
  let padZeros = $state('Y');
  let area = $state(); // the page's ScrollArea

  const filter = new Filter({ armed: () => active && !!categories?.length, onchange: () => area?.toTop() });

  const chosen = $derived(categories?.[category]);
  const all = $derived(chosen?.stats ?? []);
  const total = $derived((categories ?? []).reduce((sum, c) => sum + (c.stats?.length ?? 0), 0));
  // The way to the next level, as a part of 1, or null when the game did not say.
  const progress = $derived(typeof player.progress === 'number' ? Math.min(1, Math.max(0, player.progress)) : null);

  const name = (stat) => String(stat?.text ?? '').trim().toLowerCase();
  const isZero = (stat) => stat.value === 0;
  const isNumber = (stat) => typeof stat.value === 'number';
  const shownValue = (stat) => (isNumber(stat) ? figure(stat.value) : stat.value === null || stat.value === undefined || stat.value === '' ? '—' : String(stat.value));
  const kept = (stats) => (hideZeros ? stats.filter((stat) => !isZero(stat)) : stats);

  // The chosen category's page: { heads, bars: { label, stats, most } | null, other }. While a filter is on,
  // every matching stat is under other.
  const page = $derived.by(() => {
    if (filter.text.trim()) return { heads: [], bars: null, other: kept(all.filter((stat) => filter.test(stat.text))), found: true };
    const layout = layoutOf(chosen, category);
    const named = (names) => names.map((n) => all.find((stat) => name(stat) === n.toLowerCase())).filter(Boolean);
    let heads = layout ? named(layout.heads) : [];
    if (!heads.length) heads = all.slice(0, Math.min(4, all.length));
    let bars = null;
    if (layout?.bars) {
      const stats = layout.bars.names ? named(layout.bars.names) : all.filter((stat) => !heads.includes(stat) && layout.bars.test(stat.text));
      const numbers = stats.filter(isNumber);
      if (numbers.length > 1) bars = { label: layout.bars.label, stats: kept(numbers), most: Math.max(0, ...numbers.map((stat) => stat.value)) };
    }
    const placed = new Set([...heads, ...(bars ? bars.stats : [])]);
    const barStats = bars ? new Set(layout.bars.names ? named(layout.bars.names) : all.filter((stat) => layout.bars.test(stat.text))) : new Set();
    return { heads, bars, other: kept(all.filter((stat) => !placed.has(stat) && !barStats.has(stat))), found: false };
  });
  const zeros = $derived(all.some(isZero));
  // How many rows the two columns of Other take: the left one is filled first.
  const otherRows = $derived(Math.ceil(page.other.length / 2));

  export function open() {
    padZeros = padLabel('tertiary');
    send('list');
  }

  export function update(message) {
    if (!message.categories) return;
    categories = message.categories;
    player = message.player ?? {};
    category = Math.min(category, Math.max(0, categories.length - 1));
  }

  function toCategory(to) {
    if (to === category) return;
    category = to;
    area?.toTop();
  }

  function toggleZeros() {
    hideZeros = !hideZeros;
  }

  // A page of the stats at a time.
  function pageBy(by) {
    area?.scroll(by * 4);
  }

  // Cancel and back are left to the frame, which closes the Journal.
  export function action(what, event) {
    if (!categories?.length) return false;
    if (what === 'up' || what === 'down') {
      const by = what === 'up' ? -1 : 1;
      toCategory((category + by + categories.length) % categories.length);
    } else if (what === 'pageUp' || what === 'pageDown') {
      pageBy(what === 'pageUp' ? -1 : 1);
    } else if (what === 'tertiary') {
      if (!event.repeat) toggleZeros();
    } else {
      return false;
    }
    return true;
  }

  // Whether a key is one of the menu's, which the part leaves to it.
  const bound = (code) => Object.values(keys ?? {}).some((codes) => codes?.includes(code));

  // PageUp and PageDown scroll the page, and the key for the zeros.
  export function key(event) {
    if (!categories?.length) return false;
    if (event.code === 'PageUp' || event.code === 'PageDown') {
      pageBy(event.code === 'PageUp' ? -1 : 1);
      return true;
    }
    if (event.code === zerosKey && !bound(event.code)) {
      if (!event.repeat) toggleZeros();
      return true;
    }
    return false;
  }

  // What the keys do here now, for the bar at the frame's foot.
  export function hints() {
    if (!categories?.length) return [];
    if (filter.typing) return filter.hints();
    return [
      zeros && { keys: [keyLabel(zerosKey)], pad: [padZeros], label: hideZeros ? 'Show zeros' : 'Hide zeros', onpick: toggleZeros },
      area?.scrolls() && { action: ['pageUp', 'pageDown'], keys: ['PgUp', 'PgDn'], label: 'Scroll' },
      filter.active && filter.clearHint(),
    ].filter(Boolean);
  }
</script>

{#snippet value(stat)}<span class="value" class:words={!isNumber(stat)}>{shownValue(stat)}</span>{/snippet}

{#if active && categories}
  <div class="stats">
    {#if categories.length}
      <div class="side">
        <Panel art="stats" kicker={total ? `${total} counted in all` : ''} title="Categories" flush>
          <div class="categories">
            <List items={categories} bind:selected={() => category, toCategory} rowHeight={categoryRow} label="Categories" onpick={(c, to) => toCategory(to)}>
              {#snippet row(c, here)}
                <Row art={artOf(c, here.index)} artSize={50} label={c.text} value={c.stats?.length ? String(c.stats.length) : ''} selected={here.selected} />
              {/snippet}
            </List>
          </div>

          {#if player.name || player.level || player.date}
            <div class="player">
              <Rule mark />
              {#if player.name || player.level}
                <div class="who">
                  <span class="figure"><Art name="character" size={64} glow /></span>
                  <div class="about">
                    {#if player.name}<div class="name">{player.name}</div>{/if}
                    {#if player.level && progress !== null}
                      <Meter value={progress} max={1} label="Level {player.level}" text="{Math.round(progress * 100)}%" />
                    {:else if player.level}
                      <div class="level">Level {player.level}</div>
                    {/if}
                  </div>
                </div>
              {/if}
              {#if player.date}
                <div class="date">
                  <span class="figure"><Art name="wait" size={36} /></span>
                  <span class="when">{player.date}</span>
                </div>
              {/if}
            </div>
          {/if}
        </Panel>
      </div>

      <div class="detail">
        <Panel art={artOf(chosen, category)} kicker="General Stats" title={chosen.text} flush>
          {#snippet aside()}{#if hideZeros && zeros}<span class="hidden">Zeros hidden</span>{/if}{/snippet}
          <FilterField {filter} count={page.found ? page.other.length : all.length} total={all.length} inset={55} />
          {#if all.length}
            <div class="sheet">
              <ScrollArea bind:this={area}>
                <div class="page">
                  {#key category}
                    {#if page.heads.length}
                      <div class="heads" style:--count={page.heads.length}>
                        {#each page.heads as stat, i (i)}
                          <div class="head" class:zero={isZero(stat)}>
                            <span class="big" class:words={!isNumber(stat)}>{shownValue(stat)}</span>
                            <span class="what">{stat.text}</span>
                          </div>
                        {/each}
                      </div>
                    {/if}

                    {#if page.bars?.stats.length}
                      <section class="part">
                        <div class="cap"><span class="word">{page.bars.label}</span><span class="line"></span></div>
                        {#each page.bars.stats as stat, i (i)}
                          <div class="bar" class:zero={isZero(stat)} style:--fill={page.bars.most ? stat.value / page.bars.most : 0}>
                            <span class="what"><Marked text={stat.text} find={filter.text} /></span>
                            <span class="track"><span class="fill"></span></span>
                            {@render value(stat)}
                          </div>
                        {/each}
                      </section>
                    {/if}

                    {#if page.other.length}
                      <section class="part">
                        {#if page.heads.length || page.bars?.stats.length || page.found}
                          <div class="cap"><span class="word">{page.found ? 'Found' : 'Other'}</span><span class="line"></span></div>
                        {/if}
                        <div class="grid" style:--rows={otherRows}>
                          {#each page.other as stat, i (i)}
                            <div class="cell" class:zero={isZero(stat)}>
                              <span class="what"><Marked text={stat.text} find={filter.text} /></span>
                              {@render value(stat)}
                            </div>
                          {/each}
                        </div>
                      </section>
                    {:else if page.found}
                      <div class="nothing"><Empty icon="search" title="No stat here is called that." note="Esc clears the filter." /></div>
                    {/if}
                  {/key}
                </div>
              </ScrollArea>
            </div>
          {:else}
            <div class="nothing"><Empty art={artOf(chosen, category)} title="Nothing counted here." /></div>
          {/if}
        </Panel>
      </div>
    {:else}
      <div class="none">
        <Panel>
          <Empty art="stats" title="No stats yet." note="What you do in the world is counted here: the places found, the quests done, the foes felled." />
        </Panel>
      </div>
    {/if}
  </div>
{/if}

<style>
  /* Fills the frame's sheet: the categories and the player in a plate at the left, the chosen category's
     page in a plate beside it. */
  .stats {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
  }

  .side {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 520);
  }

  .detail,
  .none {
    display: flex;
    flex: 1;
    min-width: 0;
  }

  .detail {
    margin-left: calc(var(--uf) * 28);
  }

  .stats :global(.panel) {
    flex: 1;
  }

  /* Nothing to list: said in the middle of the plate. */
  .none :global(.body) {
    align-items: center;
    justify-content: center;
  }

  .categories {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .hidden {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  /* The page's window, and the page in it. */
  .sheet {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .page {
    padding: var(--ls-s4) var(--ls-s6) var(--ls-s6) var(--ls-s5);
    animation: ls-rise var(--ls-t3, .3s) var(--ls-ease-out) both;
  }

  .nothing {
    display: flex;
    flex: 1;
    align-items: center;
    justify-content: center;
    padding: var(--ls-s6);
  }

  /* The headline stats: large figures side by side, each over its name, with a faint upright line between
     them and a line under the row. */
  .heads {
    display: grid;
    grid-template-columns: repeat(var(--count), minmax(0, 1fr));
    padding-bottom: var(--ls-s5);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, .06) 70%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .head {
    display: flex;
    flex-direction: column;
    justify-content: flex-end;
    min-width: 0;
    padding: var(--ls-s2) var(--ls-s5);
    background: linear-gradient(180deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .12) 30%, rgba(255, 255, 255, .12) 70%, rgba(255, 255, 255, 0)) left top / 1px 100% no-repeat;
  }

  .head:first-child {
    padding-left: var(--ls-s2);
    background: none;
  }

  .big {
    overflow: hidden;
    font-size: calc(var(--u) * 54);
    font-weight: 300;
    line-height: 1.1;
    font-variant-numeric: tabular-nums;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-ink);
    text-shadow: 0 0 calc(var(--u) * 24) rgba(var(--ls-ice-rgb), .35);
  }

  /* A headline that is a name, not a count: smaller, as a name reads better so. */
  .big.words {
    padding-bottom: calc(var(--u) * 6);
    font-size: var(--ls-text-heading);
    font-weight: 400;
    line-height: 1.25;
  }

  .head .what {
    margin-top: var(--ls-s1);
    overflow: hidden;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    white-space: nowrap;
    text-overflow: ellipsis;
    color: var(--ls-mute);
  }

  .head.zero .big {
    color: var(--ls-mute);
    text-shadow: none;
  }

  /* A part of the page under its heading: small capitals, spaced wide, with a line that runs on to the
     plate's edge. */
  .part {
    margin-top: var(--ls-s6);
  }

  .heads + .part,
  .part:first-child {
    margin-top: var(--ls-s5);
  }

  .cap {
    display: flex;
    align-items: center;
    margin-bottom: var(--ls-s2);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    white-space: nowrap;
  }

  .cap .line {
    flex: 1;
    height: 1px;
    margin-left: var(--ls-s3);
    background: linear-gradient(90deg, rgba(255, 255, 255, .16), rgba(255, 255, 255, .05) 70%, rgba(255, 255, 255, 0));
  }

  /* A stat as a bar: its name, a groove lit as far as it is of the most of the group, with a stud of gold at
     the end of the light, and its value. */
  .bar {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 44);
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
    white-space: nowrap;
    background: linear-gradient(90deg, rgba(255, 255, 255, .07), rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .bar .what {
    flex: 0 0 38%;
    min-width: 0;
    overflow: hidden;
    padding-left: var(--ls-s2);
    text-overflow: ellipsis;
  }

  .track {
    position: relative;
    flex: 1;
    height: calc(var(--u) * 2);
    margin: 0 var(--ls-s6) 0 var(--ls-s4);
    background: rgba(255, 255, 255, .08);
  }

  .fill {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--fill) * 100%);
    background: linear-gradient(90deg, rgba(var(--ls-ice-rgb), .25), rgba(var(--ls-ice-rgb), .7) 60%, var(--ls-ink));
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-ice-rgb), .35);
    transform-origin: left center;
    animation: grow var(--ls-t4, .5s) var(--ls-ease-out) both;
  }

  .fill::after {
    content: '';
    position: absolute;
    top: 50%;
    right: calc(var(--u) * -5);
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin-top: calc(var(--u) * -4);
    background: var(--ls-gold);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 8) var(--ls-glow-near);
  }

  .zero .fill {
    display: none;
  }

  @keyframes grow {
    from {
      transform: scaleX(0);
    }
  }

  /* The rest, in two columns: the left one filled first. */
  .grid {
    display: grid;
    grid-auto-flow: column;
    grid-template-columns: minmax(0, 1fr) minmax(0, 1fr);
    grid-template-rows: repeat(var(--rows), auto);
    column-gap: var(--ls-s7);
  }

  .cell {
    display: flex;
    align-items: center;
    min-width: 0;
    height: calc(var(--u) * 44);
    padding: 0 var(--ls-s2);
    font-size: var(--ls-text-body);
    color: var(--ls-ink);
    white-space: nowrap;
    background: linear-gradient(90deg, rgba(255, 255, 255, .07), rgba(255, 255, 255, .07) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .cell .what {
    flex: 1 1 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .value {
    flex: 0 1 auto;
    min-width: 0;
    max-width: 60%;
    margin-left: var(--ls-s4);
    overflow: hidden;
    text-overflow: ellipsis;
    font-weight: 500;
    font-variant-numeric: tabular-nums;
    text-align: right;
    color: var(--ls-ink);
  }

  .bar .value {
    flex: none;
    padding-right: var(--ls-s2);
    min-width: calc(var(--u) * 70);
  }

  .value.words {
    font-weight: 400;
    color: var(--ls-ink-2);
  }

  /* A stat that is 0 is there, but quiet. */
  .zero .what,
  .zero .value {
    color: var(--ls-mute);
    opacity: .7;
  }

  /* The foot of the categories' plate: who the player is, how far to the next level, and the game's date. */
  .player {
    flex: none;
    padding: 0 var(--ls-s5) var(--ls-s5);
    background: radial-gradient(ellipse 90% 130% at 0% 100%, rgba(var(--ls-ice-rgb), .1), rgba(var(--ls-ice-rgb), 0));
  }

  .who,
  .date {
    display: flex;
    align-items: center;
    margin-top: var(--ls-s4);
  }

  /* The painted icons stand in a column of their own, so the words beside them line up. */
  .figure {
    display: flex;
    justify-content: center;
    flex: none;
    width: calc(var(--u) * 64);
    margin-right: var(--ls-s4);
  }

  .about {
    flex: 1;
    min-width: 0;
  }

  /* Two lines at most: a longer name ends in an ellipsis. */
  .name {
    display: -webkit-box;
    margin-bottom: var(--ls-s2);
    overflow: hidden;
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
  }

  /* The level alone, when the game did not say how far the next one is: as a Meter's label. */
  .level {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink-2);
  }

  /* Two lines at most, clear of the gold knot at the plate's corner. */
  .when {
    display: -webkit-box;
    flex: 1;
    min-width: 0;
    margin-right: var(--ls-s2);
    overflow: hidden;
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink-2);
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
  }
</style>
