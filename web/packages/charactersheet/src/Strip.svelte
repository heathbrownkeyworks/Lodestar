<script>
  // The mod's panel over the inventory and magic menus (ShowStatsInventory): equipment, armor, weapon and effect,
  // four narrow columns of label and value in the right-hand band of the screen, above the item card, where the mod's
  // own movie put it. It is its own click-through view beside Lodestar's page, never inside it, and it takes no keys
  // (docs/design/12-character-sheet.md). Nothing here can be chosen, so rows are plain: a name at the left, its figure
  // at the right, a small painted icon before it. A column that has more rows than fit ends in "+ N more".
  //   columns   [{ id, title, rows: [{ name, value, icon }] }] as 'panel' sends them, or null: draws nothing
  import Screen from '@lodestar/ui/Screen.svelte';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import { artOf } from './icons.js';
  import { headings } from './words.js';

  let { columns = null } = $props();

  const MOST = 11; // rows drawn in a column

  const drawn = $derived(
    (columns ?? [])
      .filter((col) => col.rows.length || col.title)
      .map((col) => ({ ...col, title: col.title || headings[col.id] || col.id, more: Math.max(0, col.rows.length - MOST), rows: col.rows.slice(0, MOST) })),
  );
</script>

{#if drawn.length}
  <Screen scrim={false}>
    <aside class="glance" aria-label="Character">
      <Panel kicker="Right now" title="Character" tone="plate">
        <div class="cols">
          {#each drawn as col (col.id)}
            <section class="col {col.id}">
              <h3>{col.title}</h3>
              {#each col.rows as row, i (row.name + '|' + i)}
                {@const picture = artOf(row.icon)}
                <div class="row">
                  <span class="icon">{#if picture}<Art name={picture} size={20} />{/if}</span>
                  <span class="name">{row.name}</span>
                  <span class="value">{row.value}</span>
                </div>
              {:else}
                <div class="row none"><span class="name">None</span></div>
              {/each}
              {#if col.more}<div class="more">+ {col.more} more</div>{/if}
            </section>
          {/each}
        </div>
      </Panel>
    </aside>
  </Screen>
{/if}

<style>
  /* The right-hand band: the card stands under it, the list at the left. In frame units, so it holds its place at
     every screen size. */
  .glance {
    position: absolute;
    top: calc(var(--uf) * 56);
    right: calc(var(--uf) * 64);
    width: calc(var(--uf) * 780);
    pointer-events: none;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .cols {
    display: flex;
    gap: calc(var(--u) * 18);
  }

  .col {
    display: flex;
    flex: 1 1 0;
    flex-direction: column;
    min-width: 0;
  }

  /* Slots are short and the items long: the equipment column has the room for both. */
  .col.equip {
    flex-grow: 1.55;
  }

  h3 {
    margin: 0 0 calc(var(--u) * 6);
    padding-bottom: calc(var(--u) * 5);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    background: linear-gradient(90deg, rgba(255, 255, 255, .28), rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .row {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 29);
    min-width: 0;
    font-size: calc(var(--u) * 16);
    color: var(--ls-ink-2);
    white-space: nowrap;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .06) 14%, rgba(255, 255, 255, .06) 80%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .icon {
    display: flex;
    flex: none;
    width: calc(var(--u) * 20);
    margin-right: calc(var(--u) * 7);
  }

  /* The name gives way first: the figure is what the panel is for, and a long one ends in an ellipsis too. */
  .name {
    flex: 0 3 auto;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .value {
    flex: 0 1 auto;
    min-width: 0;
    margin-left: auto;
    padding-left: calc(var(--u) * 8);
    overflow: hidden;
    text-overflow: ellipsis;
    font-variant-numeric: tabular-nums;
    color: var(--ls-ink);
  }

  .none {
    color: var(--ls-mute);
  }

  .more {
    margin-top: calc(var(--u) * 6);
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }
</style>
