<script>
  // Centre banners: a quest started or done, its objectives, a skill increase, a word of power, a dragon soul,
  // a place discovered. The plugin sends each one on 'banner' as JSON, and an empty text when it hides the view.
  // The page says 'cue' when it puts objectives up (the plugin plays the game's sound for them) and 'idle' when
  // the banner is over. The game hands over its next banner only after that, so every message carries the
  // banner's number.
  // Drawn with the shared Banner: the icon, the word in gold, the name and the marked rule, and under the rule
  // what goes with it: a level and its meter, or the objectives.
  import { onMount } from 'svelte';
  import { bridge, connectCore, sendLayout, shiftOf } from '@lodestar/ui';
  import Art from '@lodestar/ui/Art.svelte';
  import Banner from '@lodestar/ui/Banner.svelte';
  import Meter from '@lodestar/ui/Meter.svelte';
  import { artOf } from './art.js';

  const TITLE_MS = 3500; // the title, with the meter of a skill
  const LEVEL_MS = 2500; // the level gained, after the skill that gained it
  const LINES_MS = 4000; // each screen of objectives
  const LEAVE_MS = 300; // the end of each of those, in which what is up fades
  const FILL_MS = 500; // the meter stands where the player was for this long, then runs to where they are
  const PER_SCREEN = 3;

  // { seq, text, status, sound, type, level, from, to, dragon, levelUp, objectives: [{ text, status }] }
  // type: 0 a quest or a place, 1 a skill, 2 the player's level, 3 a word of power.
  // from and to: how far the player is to the next level, 0 to 1, before and after.
  let banner = $state(null);
  let step = $state(null); // what of the banner is up: { kind: 'title' | 'level' | 'lines', from, ms }
  let leaving = $state(false);
  let filled = $state(0); // what the meter shows
  let timers = [];

  const part = (value) => Math.min(Math.max(value, 0), 1);
  const meter = $derived(banner && (banner.type === 1 || banner.type === 2));
  // Under the rule: the level the meter runs to, or a word of power in the dragon tongue.
  const note = $derived(!banner ? '' : meter ? (banner.level ? `Level ${banner.level}` : '') : banner.dragon);

  const after = (ms, run) => timers.push(setTimeout(run, ms));

  bridge.onRaw('banner', (raw) => {
    if (!raw) {
      timers.forEach(clearTimeout);
      timers = [];
      banner = null;
      step = null;
      return;
    }

    let next;
    try {
      next = JSON.parse(raw);
    } catch {
      return;
    }
    if (!next || typeof next !== 'object') return;
    next.objectives = Array.isArray(next.objectives) ? next.objectives : [];
    // Ignore a duplicate delivery of the banner already playing (e.g. OnReady replay after hibernation wake).
    if (banner && next.seq !== undefined && banner.seq === next.seq) return;
    timers.forEach(clearTimeout);
    timers = [];
    banner = null;
    step = null;
    const steps = [];
    if (next.text) steps.push({ kind: 'title', ms: TITLE_MS });
    if (next.levelUp) steps.push({ kind: 'level', ms: LEVEL_MS });
    for (let from = 0; from < next.objectives.length; from += PER_SCREEN) {
      steps.push({ kind: 'lines', from, ms: LINES_MS });
    }
    banner = next;
    filled = part(next.from);
    after(FILL_MS, () => (filled = part(next.to)));
    run(steps, 0);
  });

  function run(steps, i) {
    const seq = String(banner.seq);
    leaving = false;
    if (i >= steps.length) {
      banner = null;
      step = null;
      bridge.send('idle', seq);
      return;
    }
    step = steps[i];
    if (step.kind === 'lines' && step.from === 0) bridge.send('cue', seq);
    after(step.ms - LEAVE_MS, () => (leaving = true));
    after(step.ms, () => run(steps, i + 1));
  }

  // The room a banner takes at its largest (a long name over two lines with its meter, or three objectives of
  // two lines): 1400 full units wide in the middle, 236 down, 340 tall at the UI's scale.
  const layout = ({ wide, scale }) => [{ name: 'Banners', x: (wide - 1400) / 2, y: 236, w: 1400, h: 340 * scale }];

  onMount(() => {
    connectCore();
    sendLayout(layout);
  });
</script>

{#if banner && step}
  {#key step}
    <div class="stage" class:leaving style:translate={shiftOf('Banners')}>
      {#if step.kind === 'title'}
        <Banner art={artOf(banner)} status={banner.status} title={banner.text} {note}>
          {#if meter}<div class="progress"><Meter value={filled} max={1} tone="warm" /></div>{/if}
        </Banner>
      {:else if step.kind === 'level'}
        <Banner art="level-up" title={banner.levelUp} note={banner.level ? `Level ${banner.level + 1}` : ''} />
      {:else}
        <Banner>
          {#each banner.objectives.slice(step.from, step.from + PER_SCREEN) as line}
            <div class="objective">
              <span class="mark"><Art name="quest-marker" size={26} /></span>
              <span class="words">{#if line.status}<span class="state">{line.status}</span>{/if}<span>{line.text}</span></span>
            </div>
          {/each}
        </Banner>
      {/if}
    </div>
  {/key}
{/if}

<style>
  :global(html),
  :global(body) {
    margin: 0;
    height: 100%;
    background: transparent;
    overflow: hidden;
  }

  /* Every length is in units of a 1080-line screen: where the banner stands and how wide it may run in full
     units (--uf), the banner itself at the UI scale (--u). Under the place name, clear above the crosshair. */
  .stage {
    position: fixed;
    top: calc(var(--uf) * 236);
    left: 0;
    display: flex;
    justify-content: center;
    width: 100%;
    font-family: var(--ls-font);
    letter-spacing: var(--ls-track);
    -webkit-font-smoothing: antialiased;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) backwards;
  }

  .stage.leaving {
    animation: ls-fade-out .3s ease forwards;
  }

  /* A long name wraps inside the banner, and a word longer than the line is broken. */
  .stage :global(.banner) {
    max-width: calc(var(--uf) * 1400);
    overflow-wrap: break-word;
    word-wrap: break-word;
  }

  .stage :global(.banner > div) {
    max-width: 100%;
  }

  .progress {
    width: calc(var(--u) * 360);
    margin-top: calc(var(--u) * 14);
  }

  /* One objective: the quest's mark, what became of it in gold, and its words. The mark is set in the line,
     so it stays at the start of the words when they wrap. */
  .objective {
    margin-top: calc(var(--u) * 10);
    font-size: var(--ls-text-subhead);
    line-height: 1.3;
    text-align: center;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
  }

  .mark {
    display: inline-block;
    margin-right: calc(var(--u) * 10);
    vertical-align: middle;
  }

  .words {
    vertical-align: middle;
  }

  .state {
    margin-right: calc(var(--u) * 12);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }
</style>
