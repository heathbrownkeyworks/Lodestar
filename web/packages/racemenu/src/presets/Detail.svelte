<script>
  // The chosen preset, read without loading it: its name and when it was saved, the race and sex it makes,
  // what it holds (head parts, counts of tints and morphs, sculpt), and the plugins it needs, a missing one
  // in the loss colour with a plain warning. Load stands at the foot.
  //   item      { file, name, modified } from the library
  //   detail    the plugin's 'preset' answer for it, or null while it is asked for
  //   model     the character's model, for its races and what the character is now
  //   changes   how many changes the page has made since it opened (character.past)
  //   busy      a load is under way
  //   onload    the player asked to load it
  import Art from '@lodestar/ui/Art.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import ScrollArea from '@lodestar/ui/ScrollArea.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import { when } from './library.js';

  const SEXES = ['Male', 'Female'];

  let { item, detail = null, model = null, changes = 0, busy = false, onload, ondelete } = $props();

  const readable = $derived(!!detail && detail.ok !== false && Array.isArray(detail.parts));
  const races = $derived(model?.races ?? []);
  // The race may come as a name or as an index into the model's races.
  const race = $derived.by(() => {
    if (!readable) return null;
    const found = typeof detail.race === 'number' ? races.find((one) => one.id === detail.race) : races.find((one) => one.name === detail.race);
    return found ?? (detail.race !== undefined && detail.race !== '' ? { name: String(detail.race) } : null);
  });
  const sex = $derived(readable && (detail.sex === 0 || detail.sex === 1) ? SEXES[detail.sex] : '');
  const presetFemale = $derived(detail?.sex === 1 || (detail?.sex !== 0 && model?.sex === 1));
  const sexedRaceArt = (art, female) => (art && female && art.startsWith('race-') && !art.endsWith('-f') ? `${art}-f` : art);
  const mods = $derived(readable ? (detail.mods ?? []) : []);
  const missing = $derived(mods.filter((mod) => !mod.loaded));

  // A preset keeps the race and sex the character has: it was made for another, its head parts may not fit.
  const shift = $derived.by(() => {
    if (!readable || !model) return '';
    const now = races.find((one) => one.id === model.race);
    const out = [];
    if (race && now && race.name !== now.name) out.push(race.name);
    if (sex && model.sex !== undefined && SEXES[model.sex] !== sex) out.push(sex.toLowerCase());
    return out.length ? `Made for a ${out.reverse().join(' ')}: loading it keeps your race and sex, and its parts may not fit.` : '';
  });

  const saved = $derived(when(item?.modified));
  const plural = (count, one, many = `${one}s`) => `${count} ${count === 1 ? one : many}`;
</script>

<div class="detail">
  <header>
    <span class="medal"><span class="halo"></span><Art name={sexedRaceArt(race?.art, presetFemale) ?? 'character'} size={92} glow lit /></span>
    <div class="named">
      <div class="kicker">Preset</div>
      <h2>{item.name}</h2>
      <div class="file"><span class="path">{item.file}</span>{#if saved}<span class="dot">·</span><span class="saved">saved {saved}</span>{/if}</div>
    </div>
  </header>

  <div class="body">
    {#if !detail}
      <div class="wait"><Spinner label="Reading the preset" size={64} /></div>
    {:else if !readable}
      <Empty art="warning" title="It could not be read" note={detail.why ? `The game says: ${detail.why}` : 'The file may be damaged or from another version of RaceMenu.'} />
    {:else}
      <ScrollArea step={80}>
        <div class="facts">
          <div class="fact"><span class="cap">Race</span><span class="figure">{race?.name ?? 'Not said'}</span></div>
          <div class="fact"><span class="cap">Sex</span><span class="figure">{sex || 'Not said'}</span></div>
        </div>
        {#if shift}<p class="shift"><Icon name="info" size={16} /><span>{shift}</span></p>{/if}

        <section>
          <h3>What it holds</h3>
          <div class="counts">
            <div class="count"><span class="number">{detail.tints ?? 0}</span><span class="cap">{detail.tints === 1 ? 'tint' : 'tints'}</span></div>
            <div class="count"><span class="number">{detail.morphs ?? 0}</span><span class="cap">{detail.morphs === 1 ? 'morph' : 'morphs'}</span></div>
            <div class="count" class:off={!detail.sculpt}><span class="number"><Icon name={detail.sculpt ? 'check' : 'minus'} size={20} /></span><span class="cap">{detail.sculpt ? 'Sculpt' : 'No sculpt'}</span></div>
          </div>
          {#if detail.parts.length}
            <div class="sub">{plural(detail.parts.length, 'head part')}</div>
            <ul class="parts">
              {#each detail.parts as part}<li><span class="bead"></span><span class="name">{part}</span></li>{/each}
            </ul>
          {:else}
            <div class="sub">No head parts</div>
          {/if}
        </section>

        <section>
          <h3>Plugins it needs</h3>
          {#if missing.length}
            <div class="warning">
              <Icon name="warning" size={20} />
              <div>
                <strong>{missing.length === 1 ? 'One plugin it needs is not loaded.' : `${missing.length} plugins it needs are not loaded.`}</strong>
                What {missing.length === 1 ? 'it adds' : 'they add'} will be missing from the look, or the game will put something else in its place.
              </div>
            </div>
          {/if}
          {#if mods.length}
            <ul class="mods">
              {#each mods as mod}
                <li class:lost={!mod.loaded}>
                  <Icon name={mod.loaded ? 'check' : 'close'} size={16} />
                  <span class="name">{mod.name}</span>
                  {#if !mod.loaded}<span class="state">Not loaded</span>{/if}
                </li>
              {/each}
            </ul>
          {:else}
            <div class="sub">None beyond the game's own</div>
          {/if}
        </section>
      </ScrollArea>
    {/if}
  </div>

  <footer>
    <Rule soft />
    <div class="load">
      <Button label={busy ? 'Loading' : 'Load preset'} art="load" disabled={busy || !detail} onpick={() => onload?.()} />
      <Button label="Delete" icon="close" kind="danger" disabled={busy} onpick={() => ondelete?.()} />
    </div>
    <p class="replaces">{changes ? `Replaces the current look, and the ${plural(changes, 'change')} made here.` : 'Replaces the current look.'}</p>
  </footer>
</div>

<style>
  .detail {
    display: flex;
    flex-direction: column;
    height: 100%;
    min-height: 0;
  }

  header {
    position: relative;
    display: flex;
    align-items: center;
    gap: var(--ls-s4);
    padding: calc(var(--u) * 26) calc(var(--u) * 28) calc(var(--u) * 18);
    background: radial-gradient(ellipse 60% 90% at 14% 40%, rgba(var(--ls-ice-rgb), .12), rgba(var(--ls-ice-rgb), 0));
  }

  .medal {
    position: relative;
    flex: none;
    animation: ls-pop var(--ls-t4) var(--ls-ease-out) both;
  }

  .halo {
    position: absolute;
    top: 50%;
    left: 50%;
    width: calc(var(--u) * 200);
    height: calc(var(--u) * 200);
    margin: calc(var(--u) * -100) 0 0 calc(var(--u) * -100);
    background: radial-gradient(circle closest-side, rgba(var(--ls-ice-rgb), .2), rgba(var(--ls-ice-rgb), 0));
    pointer-events: none;
  }

  .named {
    min-width: 0;
    flex: 1;
  }

  .kicker,
  h3,
  .cap {
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
  }

  .kicker {
    color: var(--ls-ice);
  }

  h2 {
    display: -webkit-box;
    overflow: hidden;
    margin: calc(var(--u) * 2) 0 0;
    font-size: var(--ls-text-heading);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    letter-spacing: var(--ls-track);
    word-break: break-word;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    -webkit-line-clamp: 2;
    -webkit-box-orient: vertical;
  }

  .file {
    display: flex;
    align-items: baseline;
    gap: calc(var(--u) * 6);
    margin-top: calc(var(--u) * 4);
    min-width: 0;
    font-size: var(--ls-text-small);
    color: var(--ls-faint);
    white-space: nowrap;
  }

  .path {
    overflow: hidden;
    text-overflow: ellipsis;
    min-width: 0;
  }

  .saved {
    flex: none;
    color: var(--ls-mute);
  }

  .body {
    position: relative;
    display: flex;
    flex-direction: column;
    flex: 1;
    min-height: 0;
    padding: 0 calc(var(--u) * 28);
  }

  .wait {
    display: flex;
    align-items: center;
    justify-content: center;
    flex: 1;
  }

  .facts {
    display: flex;
    gap: calc(var(--u) * 12);
    padding-top: calc(var(--u) * 4);
  }

  .fact {
    display: flex;
    flex-direction: column;
    flex: 1;
    gap: calc(var(--u) * 2);
    padding: calc(var(--u) * 10) calc(var(--u) * 14);
    background: rgba(255, 255, 255, .035);
    border: 1px solid var(--ls-hairline);
    border-radius: var(--ls-radius);
  }

  .fact .cap,
  .count .cap {
    color: var(--ls-faint);
  }

  .figure {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-subhead);
    color: var(--ls-ink);
  }

  .shift {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 8);
    margin: calc(var(--u) * 10) 0 0;
    font-size: var(--ls-text-small);
    color: var(--ls-ice);
  }

  section {
    margin-top: calc(var(--u) * 22);
  }

  h3 {
    margin: 0 0 calc(var(--u) * 10);
    color: var(--ls-mute);
  }

  .counts {
    display: flex;
    gap: calc(var(--u) * 12);
  }

  .count {
    display: flex;
    flex: 1;
    flex-direction: column;
    align-items: center;
    padding: calc(var(--u) * 10) 0 calc(var(--u) * 8);
    background: rgba(var(--ls-ice-rgb), .05);
    border: 1px solid rgba(var(--ls-ice-rgb), .18);
    border-radius: var(--ls-radius);
  }

  .number {
    display: flex;
    align-items: center;
    height: calc(var(--u) * 30);
    font-size: var(--ls-text-subhead);
    font-variant-numeric: tabular-nums;
    color: var(--ls-ice);
  }

  .count.off {
    background: none;
    border-color: var(--ls-hairline);
  }

  .count.off .number {
    color: var(--ls-faint);
  }

  .sub {
    margin: calc(var(--u) * 14) 0 calc(var(--u) * 6);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  ul {
    margin: 0;
    padding: 0;
    list-style: none;
  }

  li {
    display: flex;
    align-items: center;
    gap: calc(var(--u) * 10);
    min-width: 0;
    padding: calc(var(--u) * 5) 0;
    font-size: var(--ls-text-small);
    color: var(--ls-ink-2);
  }

  .name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .bead {
    flex: none;
    width: calc(var(--u) * 6);
    height: calc(var(--u) * 6);
    margin: 0 calc(var(--u) * 4);
    transform: rotate(45deg);
    background: var(--ls-metal);
  }

  .mods li {
    color: var(--ls-ink-2);
  }

  .mods li :global(svg) {
    flex: none;
    color: var(--ls-gain);
  }

  .mods li.lost {
    color: var(--ls-loss);
  }

  .mods li.lost :global(svg) {
    color: var(--ls-loss);
  }

  .state {
    flex: none;
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
  }

  .warning {
    display: flex;
    align-items: flex-start;
    gap: calc(var(--u) * 10);
    margin-bottom: calc(var(--u) * 10);
    padding: calc(var(--u) * 10) calc(var(--u) * 14);
    font-size: var(--ls-text-small);
    line-height: var(--ls-leading);
    color: var(--ls-ink-2);
    background: rgba(var(--ls-loss-rgb), .1);
    border: 1px solid rgba(var(--ls-loss-rgb), .45);
    border-radius: var(--ls-radius);
  }

  .warning > :global(svg) {
    flex: none;
    margin-top: calc(var(--u) * 2);
    color: var(--ls-loss);
  }

  .warning strong {
    display: block;
    font-weight: 500;
    color: var(--ls-loss);
  }

  footer {
    padding: calc(var(--u) * 6) calc(var(--u) * 28) calc(var(--u) * 22);
  }

  .load {
    display: flex;
    justify-content: center;
    gap: calc(var(--u) * 12);
    margin-top: calc(var(--u) * 14);
  }

  .replaces {
    margin: calc(var(--u) * 10) 0 0;
    text-align: center;
    font-size: var(--ls-text-caption);
    color: var(--ls-faint);
  }
</style>
