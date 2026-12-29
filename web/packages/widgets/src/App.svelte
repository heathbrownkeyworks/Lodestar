<script>
  // SkyUI widgets drawn in Lodestar's look (docs/design/08-widget-skins.md; docs/contracts/widgets.md, the view
  // `widgets`). For a widget whose movie Lodestar has a skin for, the plugin stands in for the movie's
  // functions and sends what the widget shows on 'widgets': the whole list as JSON whenever any of it changes,
  // and an empty text when there is none (the view is then hidden). Each is drawn with the shared meter in the
  // box the plugin gives it: its place in the widget column above the vitals, or where the player put it. While
  // the player stands still (`still`) the widgets fade away with the compass and the crosshair. The page keeps no
  // state of the game and sends nothing but Core's 'ready'.
  import { onMount } from 'svelte';
  import { bridge, connectCore } from '@lodestar/ui';
  import WidgetMeter from '@lodestar/ui/WidgetMeter.svelte';

  // [{ key, kind, name, x, y, w, h, alpha, shown, fill, color, color2, direction, flash, text, icon, still }]
  let widgets = $state.raw([]);

  const number = (value, or = 0) => (typeof value === 'number' && isFinite(value) ? value : or);

  bridge.onRaw('widgets', (raw) => {
    const list = raw ? JSON.parse(raw) : [];
    widgets = Array.isArray(list) ? list.filter((widget) => widget?.kind === 'meter' && widget.key) : [];
  });

  onMount(() => connectCore());
</script>

<div class="widgets">
  {#each widgets as widget (widget.key)}
    <div
      class="widget"
      class:resting={!!widget.still}
      style:left="calc(var(--uf) * {number(widget.x)})"
      style:top="calc(var(--uf) * {number(widget.y)})"
      style:width="calc(var(--uf) * {number(widget.w, 320)})"
      style:height="calc(var(--uf) * {number(widget.h, 64)})"
    >
      <WidgetMeter {widget} />
    </div>
  {/each}
</div>

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* The whole screen. Where a widget stands and the box it is drawn in are in full units (--uf), as the
     plugin sends them; what is drawn in the box at the UI's scale (--u). */
  .widgets {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
  }

  .widget {
    position: absolute;
    animation: ls-fade var(--ls-t3) ease backwards;
    /* Back at once when the player moves again, as the compass comes back. */
    transition: opacity var(--ls-t3) var(--ls-ease-out);
  }

  /* The player stands still: a slow fade, for a clear screen, as the compass and the crosshair fade. */
  .widget.resting {
    opacity: 0;
    transition: opacity 1.6s var(--ls-ease);
  }
</style>
