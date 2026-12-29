<script>
  // What stands above everything else and must be answered: it rises into place over the dimmed menu and
  // sinks back when it goes. All four corners carry the gold knot.
  //   open       it is up
  //   title, kicker, icon   its heading
  //   art        a painted icon (Art.svelte) in the line icon's place: it stands astride the top edge, and
  //              the dialog is lit in its stone's colour. It is drawn with no title too.
  //   buttons    [{ label, kind, icon, art }] (Button.svelte), left to right
  //   selected   the chosen button's index (bind it). The keys and the pad are the page's.
  //   onpick     (index): a button was clicked
  //   width      in full screen units (--uf): the dialog is a frame, and keeps its width at any UI scale
  //   inline     draw it where it stands in the page and not over the whole screen, for a sheet of the design
  import Button from './Button.svelte';
  import Icon from './Icon.svelte';
  import Art from './Art.svelte';
  import Rule from './Rule.svelte';
  import { artBase } from '../paths.js';
  import { stones } from '../art.js';

  let { open = true, title = '', kicker = '', icon = '', art = '', buttons = [], selected = $bindable(0), onpick, width = 620, inline = false, children } = $props();

  const stone = $derived(art ? (stones[art] ?? 'turquoise') : '');

  // It stays drawn while it sinks.
  let up = $state(false);
  let leaving = $state(false);
  $effect(() => {
    let timer;
    if (open) {
      up = true;
      leaving = false;
    } else if (up) {
      leaving = true;
      timer = setTimeout(() => {
        up = false;
        leaving = false;
      }, 180);
    }
    return () => clearTimeout(timer);
  });
</script>

{#if up}
  <div class="veil" class:inline class:leaving>
    {#if !inline}<div class="dim"></div>{/if}
    <div class="dialog {stone}" data-part="frame" class:painted={art} role="dialog" aria-label={title} style:width="calc(var(--uf) * {width})">
      <div class="top"></div>
      {#each ['', 'tr', 'br', 'bl'] as turn}<img class="corner {turn}" data-part="corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />{/each}
      <span class="trim-crown" data-part="crown"></span>
      <span class="trim-foot" data-part="foot"></span>
      {#if title || kicker || art}
        <header>
          {#if art}<span class="icon medal"><Art name={art} size={104} glow lit /></span>{:else if icon}<span class="icon"><Icon name={icon} size={30} /></span>{/if}
          {#if kicker}<div class="kicker">{kicker}</div>{/if}
          {#if title}<h2>{title}</h2>{/if}
        </header>
        <Rule mark />
      {/if}
      <div class="body" data-part="body">{@render children?.()}</div>
      {#if buttons.length}
        <div class="actions">
          {#each buttons as button, at}
            <Button
              label={button.label}
              icon={button.icon}
              art={button.art}
              kind={button.kind ?? (at === 0 ? 'action' : 'ghost')}
              selected={at === selected}
              onenter={() => open && (selected = at)}
              onpick={() => open && onpick?.(at)}
            />
          {/each}
        </div>
      {/if}
    </div>
  </div>
{/if}

<style>
  .veil {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    z-index: 50;
    pointer-events: auto;
  }

  .veil.inline {
    position: relative;
    z-index: auto;
  }

  .veil.leaving {
    pointer-events: none;
  }

  .dim {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background: radial-gradient(ellipse at 50% 50%, rgba(4, 5, 7, .5), rgba(4, 5, 7, .82));
    animation: ls-fade var(--ls-t3) ease both;
  }

  .leaving .dim {
    animation: ls-fade-out .18s ease both;
  }

  /* A deep plate, lit from the top in the colour of its icon's stone. */
  .dialog {
    --stone: var(--ls-ice-rgb);
    position: relative;
    max-width: 92%;
    box-sizing: border-box;
    padding: var(--ls-s6) var(--ls-s6) var(--ls-s5);
    text-align: center;
    color: var(--ls-ink);
    background:
      var(--ls-frame),
      var(--ls-sides),
      radial-gradient(ellipse 64% 52% at 50% 0%, rgba(var(--stone), .24), rgba(var(--stone), 0)),
      var(--ls-toplight),
      var(--ls-mist),
      linear-gradient(180deg, rgba(20, 25, 33, .97), rgba(9, 11, 14, .95) 38%, rgba(6, 7, 9, .96));
    box-shadow: var(--ls-elevation-high), 0 0 calc(var(--u) * 90) calc(var(--u) * -30) rgba(var(--stone), .55);
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .turquoise { --stone: var(--ls-stone-turquoise-rgb); }
  .ruby { --stone: var(--ls-stone-ruby-rgb); }
  .sapphire { --stone: var(--ls-stone-sapphire-rgb); }
  .emerald { --stone: var(--ls-stone-emerald-rgb); }
  .amethyst { --stone: var(--ls-stone-amethyst-rgb); }
  .amber { --stone: var(--ls-stone-amber-rgb); }
  .moonstone { --stone: var(--ls-stone-moonstone-rgb); }
  .onyx { --stone: var(--ls-stone-onyx-rgb); }

  .leaving .dialog {
    animation: ls-sink .18s ease both;
  }

  /* A line of light along the top, brightest in the middle. */
  .top {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), #ffffff, rgba(255, 255, 255, 0));
    box-shadow: 0 0 calc(var(--u) * 14) rgba(var(--stone), .8);
  }

  /* The gold knot at each corner, astride the plate's edge: one picture, turned. Like the
     dialog's width, it is the frame's (--uf). */
  .corner {
    position: absolute;
    top: calc(var(--uf) * -9);
    left: calc(var(--uf) * -9);
    width: calc(var(--uf) * 80);
    height: calc(var(--uf) * 80);
    pointer-events: none;
  }

  .corner.tr {
    left: auto;
    right: calc(var(--uf) * -9);
    transform: rotate(90deg);
  }

  .corner.br {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -9);
    bottom: calc(var(--uf) * -9);
    transform: rotate(180deg);
  }

  .corner.bl {
    top: auto;
    bottom: calc(var(--uf) * -9);
    transform: rotate(270deg);
  }

  /* The trim under the top edge and along the foot, for a theme that draws lines in the knots' place
     (shared/themes/). The default theme draws neither. */
  .trim-crown,
  .trim-foot {
    display: none;
    position: absolute;
    left: 0;
    right: 0;
    pointer-events: none;
  }

  .trim-crown {
    top: 0;
  }

  .trim-foot {
    bottom: 0;
  }

  header {
    position: relative;
    margin-bottom: var(--ls-s2);
  }

  .icon {
    display: flex;
    justify-content: center;
    margin-bottom: var(--ls-s2);
    color: var(--ls-ice);
  }

  /* The painted icon stands half above the dialog's top edge. */
  .medal {
    margin-top: calc(var(--u) * -88);
    margin-bottom: var(--ls-s3);
  }

  .kicker {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .painted .kicker {
    color: rgb(var(--stone));
  }

  h2 {
    margin: 0;
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
  }

  .body {
    position: relative;
    margin-top: var(--ls-s4);
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .actions {
    position: relative;
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    margin-top: var(--ls-s5);
  }

  .actions :global(.button) {
    margin: var(--ls-s2) calc(var(--u) * 9) 0;
  }
</style>
