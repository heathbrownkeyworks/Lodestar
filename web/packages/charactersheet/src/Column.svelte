<script>
  // One column of the sheet: a plate headed with the mod's own name for the column, and the mod's rows under it, each
  // a painted icon, a name and what it is worth. The sheet reads: no row does anything, so a chosen row is only the
  // one the player is reading, and its text is written out whole under the columns (Sheet.svelte).
  //   col       { id, title, rows: [{ name, value, icon }] }
  //   rows      the rows to draw: col.rows, each with its place in the list as `id`, less those a filter has taken out
  //   title     what the plate is headed with: the mod's, or the page's own when the mod gave none
  //   focused   the keys are in this column: the light on its chosen row is full, else dimmer
  //   selected  the chosen row (bind it)
  //   find      what the filter has typed, lit in each name
  //   place     where this column is, for the list's memory of its row (List.svelte)
  //   onfocus   the mouse chose a row of this column
  import Panel from '@lodestar/ui/Panel.svelte';
  import List from '@lodestar/ui/List.svelte';
  import Row from '@lodestar/ui/Row.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import { artOf } from './icons.js';

  let { col, rows = [], title = '', focused = false, selected = $bindable(0), find = '', place = '', onfocus } = $props();

  let list = $state();
  export const act = (action, event) => list?.act(action, event) ?? false;

  const kicker = $derived(col.rows.length === rows.length ? `${rows.length}` : `${rows.length} of ${col.rows.length}`);
</script>

<div class="column" class:focused>
  <Panel {title} {kicker} flush>
    <List
      items={rows}
      bind:selected
      bind:this={list}
      rowHeight={46}
      key={(row) => row.id}
      same={(row) => row.name}
      quiet={!focused}
      {place}
      label={title}
      onselect={() => onfocus?.()}
      onpick={() => onfocus?.()}
    >
      {#snippet row(item, here)}
        {@const picture = artOf(item.icon)}
        <Row label={item.name} value={item.value} art={picture} artSize={32} {find} selected={here.selected && focused}>
          {#snippet lead()}
            {#if picture}<Art name={picture} size={32} glow lit={here.selected && focused} />{:else}<span class="blank"><Icon name="marker" size={14} /></span>{/if}
          {/snippet}
        </Row>
      {/snippet}
      {#snippet empty()}
        <Empty icon={find ? 'search' : 'info'} title={find ? 'Nothing here is called that.' : 'Nothing to show.'} />
      {/snippet}
    </List>
  </Panel>
</div>

<style>
  .column {
    display: flex;
    flex: 1 1 0;
    min-width: 0;
    min-height: 0;
  }

  .column :global(.panel) {
    flex: 1;
  }

  /* A row whose icon the mod names and the page has no picture for: a small diamond in the icon's place, so the
     names of all the rows start where the others' do. */
  .blank {
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 32);
    height: calc(var(--u) * 32);
    color: var(--ls-mute);
    opacity: .7;
  }
</style>
