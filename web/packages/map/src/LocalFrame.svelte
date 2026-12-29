<script>
  // Themed cartographic frame and title banner around Skyrim's live 3D local map render texture (LocalMapHolder_mc).
  // The interior is completely transparent and pointer-events: none so Skyrim's local map and markers stay crisp and
  // interactive underneath while replacing vanilla map.swf's grey border and Futura title text.
  import Art from '@lodestar/ui/Art.svelte';
  import { artBase } from '@lodestar/ui/paths';

  let { frame } = $props();

  const styleRect = $derived.by(() => {
    if (!frame) return '';
    const l = Math.max(0, Math.min(1, frame.left ?? 0)) * 100;
    const t = Math.max(0, Math.min(1, frame.top ?? 0)) * 100;
    const w = Math.max(0.1, Math.min(1, frame.width ?? 0)) * 100;
    const h = Math.max(0.1, Math.min(1, frame.height ?? 0)) * 100;
    return `left: ${l.toFixed(2)}%; top: ${t.toFixed(2)}%; width: ${w.toFixed(2)}%; height: ${h.toFixed(2)}%;`;
  });
</script>

{#if frame}
  <div class="local-frame" style={styleRect}>
    {#if frame.title || frame.cleared}
      <div class="banner" data-part="frame">
        <span class="icon"><Art name="map-door" size={34} glow /></span>
        <div class="heading">
          {#if frame.title}<div class="title">{frame.title}</div>{/if}
          {#if frame.cleared}<div class="cleared"><span class="pip"></span>{frame.cleared}</div>{/if}
        </div>
        <img class="corner sm" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
        <img class="corner sm far" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
      </div>
    {/if}
    <div class="bezel">
      <img class="corner" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
      <img class="corner far" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
    </div>
  </div>
{/if}

<style>
  .local-frame {
    position: absolute;
    z-index: 5;
    pointer-events: none;
    animation: ls-fade var(--ls-t3) ease both;
  }

  /* Transparent interior framing the live 3D LocalMapHolder_mc texture with Lodestar's hairline metal bezel. */
  .bezel {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    box-sizing: border-box;
    border: 1px solid var(--ls-bracket);
    box-shadow: var(--ls-elevation);
    background: var(--ls-frame), var(--ls-sides);
  }

  .banner {
    position: absolute;
    left: 50%;
    bottom: calc(100% + var(--uf) * 14);
    transform: translateX(-50%);
    display: flex;
    align-items: center;
    max-width: 92%;
    padding: calc(var(--u) * 10) calc(var(--u) * 24) calc(var(--u) * 10) calc(var(--u) * 18);
    box-sizing: border-box;
    color: var(--ls-ink);
    background: var(--ls-frame), var(--ls-sides), var(--ls-toplight), var(--ls-mist), var(--ls-plate-deep);
    box-shadow: var(--ls-elevation);
  }

  .icon {
    flex: none;
    margin-right: calc(var(--u) * 12);
  }

  .heading {
    display: flex;
    align-items: baseline;
    min-width: 0;
  }

  .title {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-subhead);
    font-weight: 500;
    letter-spacing: .02em;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .cleared {
    display: flex;
    align-items: center;
    flex: none;
    margin-left: calc(var(--u) * 14);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gain);
  }

  .pip {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin-right: calc(var(--u) * 6);
    border-radius: 50%;
    background: var(--ls-gain);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--ls-gain-rgb), .75);
  }

  .corner {
    position: absolute;
    top: calc(var(--uf) * -9);
    left: calc(var(--uf) * -9);
    width: calc(var(--uf) * 68);
    height: calc(var(--uf) * 68);
    pointer-events: none;
  }

  .corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -9);
    bottom: calc(var(--uf) * -9);
    transform: rotate(180deg);
  }

  .corner.sm {
    top: calc(var(--uf) * -4);
    left: calc(var(--uf) * -4);
    width: calc(var(--uf) * 28);
    height: calc(var(--uf) * 28);
  }

  .corner.sm.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -4);
    bottom: calc(var(--uf) * -4);
  }
</style>
