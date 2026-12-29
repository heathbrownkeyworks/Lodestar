<script>
  // The system tab's about page (what a page gets and may export is in System.svelte): the Lodestar logo,
  // plugin version, author credit, and acknowledgements for the mods and tools that inspired and power it.
  import Panel from '@lodestar/ui/Panel.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import { unit } from '@lodestar/ui/unit';

  let { version = '0.94.0', hint } = $props();

  const line = 34;

  const inspirations = [
    {
      name: 'SkyUI',
      by: 'schlangster & the SkyUI Team',
      note: 'The enduring standard for Skyrim PC menus, sortable item lists, active-effects HUD and the Mod Configuration Menu.',
    },
    {
      name: 'RaceMenu',
      by: 'Expired',
      note: 'Deep character creation, sculpting, overlay controls and camera workflow that inspired Lodestar’s appearance tools.',
    },
    {
      name: 'TrueHUD & Compass Navigation Overhaul',
      by: 'Ersh & Alexsylex',
      note: 'Modern floating nameplates, target vitals and clean directional navigation.',
    },
    {
      name: 'Flat World Map Framework',
      by: 'CelticJulo & cartography contributors',
      note: 'The tabletop paper-atlas vision behind Lodestar’s illuminated world maps.',
    },
    {
      name: 'MCM Helper',
      by: 'Parapets',
      note: 'Modern mod-configuration architecture and persistent settings patterns.',
    },
  ];

  const builtWith = [
    {
      name: 'Magelight UI',
      by: 'In-game overlay host',
      note: 'D3D11 WebKit compositing, native-to-page bridge, UI-mode arbitration and gamepad layer.',
    },
    {
      name: 'Ultralight',
      by: 'Ultralight Inc.',
      note: 'GPU-accelerated HTML/CSS/JS rendering running directly inside Skyrim.',
    },
    {
      name: 'SKSE64 & CommonLibSSE-NG',
      by: 'SKSE Team, Ryan-rsm-McKenzie, CharmedBaryon & contributors',
      note: 'Script Extender runtime, native hooks and cross-version Skyrim SE/AE bindings.',
    },
    {
      name: 'Svelte',
      by: 'Svelte contributors',
      note: 'Reactive component framework powering every Lodestar surface.',
    },
    {
      name: 'Jost',
      by: 'The Jost Project Authors · OFL 1.1',
      note: 'Geometric typeface used across Lodestar’s interface.',
    },
  ];

  let area = $state();
  let holder = $state();
  let body = $state();
  let long = $state(false);

  $effect(() => {
    if (!area || !holder || !body) return;
    area.toTop();
    long = body.offsetHeight > holder.clientHeight + 1;
  });

  $effect(() => {
    hint(long ? [{ caption: 'PgUp PgDn', text: 'Scroll' }] : []);
  });

  function move(lines, page = 0) {
    if (!area || !holder) return;
    const tall = holder.clientHeight / unit();
    area.scroll((lines * line + page * (tall - line)) / (line * 3));
  }

  // Up, down, PageUp and PageDown scroll when the content overflows; cancel and back return to System.
  export function action(what) {
    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (what === 'pageUp' || what === 'pageDown') {
      move(0, what === 'pageUp' ? -1 : 1);
      return true;
    }
    if (by && long) {
      move(by * 2);
      return true;
    }
    return false;
  }

  export function key(event) {
    const page = event.code === 'PageDown' ? 1 : event.code === 'PageUp' ? -1 : 0;
    if (page) move(0, page);
    return !!page;
  }
</script>

<div class="about">
  <Panel art="lodestar" kicker="Lodestar" title="About">
    <div class="window" bind:this={holder}>
      <ScrollArea bind:this={area} step={line * 3}>
        <div class="body" bind:this={body}>
          <header class="hero">
            <div class="crest">
              <img class="logo" src="../../shared/lodestar-logo.png" alt="Lodestar" draggable="false" />
            </div>

            <div class="meta">
              <span class="pill">Version {version}</span>
              <span class="dot"></span>
              <span class="author">Created by <strong>ColdSun</strong></span>
              <span class="dot"></span>
              <span class="site">coldsunscreations.com</span>
            </div>

            <p class="lead">A unified modern interface and cartography suite for Skyrim Special Edition.</p>
          </header>

          <div class="rule"></div>

          <div class="columns">
            <section class="group">
              <h3>Inspirations &amp; Concepts</h3>
              <ul class="credits">
                {#each inspirations as item (item.name)}
                  <li class="credit">
                    <div class="head">
                      <span class="name">{item.name}</span>
                      <span class="by">{item.by}</span>
                    </div>
                    <p class="note">{item.note}</p>
                  </li>
                {/each}
              </ul>
            </section>

            <section class="group">
              <h3>Built With</h3>
              <ul class="credits">
                {#each builtWith as item (item.name)}
                  <li class="credit">
                    <div class="head">
                      <span class="name">{item.name}</span>
                      <span class="by">{item.by}</span>
                    </div>
                    <p class="note">{item.note}</p>
                  </li>
                {/each}
              </ul>
            </section>
          </div>
        </div>
      </ScrollArea>
    </div>
  </Panel>
</div>

<style>
  .about {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .about :global(.panel) {
    flex: 1;
  }

  .window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .body {
    display: flex;
    flex-direction: column;
    padding: calc(var(--u) * 8) var(--ls-s4) var(--ls-s4) var(--ls-s2);
  }

  .hero {
    display: flex;
    flex-direction: column;
    align-items: center;
    text-align: center;
    padding: calc(var(--u) * 6) 0 calc(var(--u) * 18);
  }

  .crest {
    position: relative;
    display: flex;
    align-items: center;
    justify-content: center;
    margin-bottom: calc(var(--u) * 18);
  }

  .logo {
    position: relative;
    display: block;
    width: calc(var(--u) * 500);
    height: auto;
  }

  .meta {
    display: flex;
    align-items: center;
    justify-content: center;
    flex-wrap: wrap;
    gap: calc(var(--u) * 14);
    font-size: var(--ls-text-small);
    letter-spacing: .04em;
    color: var(--ls-ink-2);
  }

  .pill {
    padding: calc(var(--u) * 3) calc(var(--u) * 12);
    border: 1px solid rgba(var(--ls-ice-rgb), .42);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-ice-rgb), .09);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
  }

  .author strong {
    font-weight: 500;
    color: var(--ls-ink);
  }

  .site {
    color: var(--ls-mute);
  }

  .dot {
    width: calc(var(--u) * 5);
    height: calc(var(--u) * 5);
    background: rgba(var(--ls-ice-rgb), .6);
    transform: rotate(45deg);
  }

  .lead {
    margin: calc(var(--u) * 12) 0 0;
    max-width: calc(var(--u) * 760);
    font-size: var(--ls-text-body);
    line-height: var(--ls-leading);
    color: var(--ls-mute);
  }

  .rule {
    height: 1px;
    margin: calc(var(--u) * 4) 0 calc(var(--u) * 24);
    background: var(--ls-rule);
  }

  .columns {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: calc(var(--u) * 36);
  }

  .group h3 {
    margin: 0 0 calc(var(--u) * 14);
    padding-bottom: calc(var(--u) * 8);
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ice);
    background: var(--ls-rule-lead) left bottom / 100% 1px no-repeat;
  }

  .credits {
    list-style: none;
    margin: 0;
    padding: 0;
  }

  .credit {
    padding: calc(var(--u) * 10) 0;
    background: linear-gradient(var(--ls-hairline), var(--ls-hairline)) left bottom / 100% 1px no-repeat;
  }

  .credit:last-child {
    background: none;
  }

  .head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    flex-wrap: wrap;
    gap: calc(var(--u) * 8);
  }

  .name {
    font-size: var(--ls-text-body);
    font-weight: 500;
    color: var(--ls-ink);
  }

  .by {
    font-size: var(--ls-text-caption);
    color: var(--ls-warm);
  }

  .note {
    margin: calc(var(--u) * 3) 0 0;
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading);
    color: var(--ls-mute);
  }
</style>
