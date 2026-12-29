<script module>
  // A save's level: what the game has read of it, and until then what its file's name tells.
  export const levelOf = (r) => r.level ?? r.file?.level;
</script>

<script>
  // One saved game: its picture in a frame of gold, and under it whose it is, how long it was played and
  // when it was made. For the list of saves (Saves.svelte) and wherever one save is shown by itself.
  //   row     the save, as a row of the game's list (the menu's contract says what a row holds): the card
  //           shows what the game has read of it (name, raceName, level, playTime, dateString, corrupt,
  //           obsolete), and until then what its file's name tells (`file`: { name, level, played (minutes),
  //           saved }); `shot` is its picture ({ src }), `isNew` marks the row a new save is made in
  //   art     the painted icon the frame holds while there is no picture
  //   width   the picture's width, in units (--u: it follows the UI scale with what is round it); it is as
  //           tall as the game's 320 by 192 makes it
  //   size    the picture's width as a CSS length, in place of width: for a card that is a frame of its own
  //           and fills it whatever the UI scale (the main menu's)
  import Art from './Art.svelte';

  let { row, art = 'save', width = 488, size = '' } = $props();

  const across = $derived(size || `calc(var(--u) * ${width})`);
  const tall = $derived(size ? `calc((${size}) * 0.6066)` : `calc(var(--u) * ${Math.round(width * 0.6066)})`);

  // Whose the save is, cut in the script to what three lines hold (a line clamp is not trusted in the game).
  const longest = 90;
  const cut = (text) => (text.length > longest ? `${text.slice(0, longest - 1).trimEnd()}…` : text);
  const who = (r, race) =>
    cut([r.name ?? r.file?.name, race, levelOf(r) > 0 && `Level ${levelOf(r)}`].filter((part) => part && String(part).trim()).join(', '));
  const played = (r) => r.playTime ?? (r.file ? `${Math.floor(r.file.played / 60)}h ${String(r.file.played % 60).padStart(2, '0')}m` : '');
  const made = (r) => r.dateString ?? r.file?.saved ?? '';
  const said = (text) => !!text && !!String(text).trim();
</script>

<div class="save" style:width={across}>
  <div class="shot" style:height={tall}>
    {#if row.shot}
      {#key row.shot.src}<img src={row.shot.src} alt="" draggable="false" />{/key}
    {:else}
      <Art name={art} size={112} glow={!!row.isNew} dim={!row.isNew} />
    {/if}
  </div>
  {#if row.isNew}
    <div class="note">The game as it stands now, in a save of its own.</div>
  {:else}
    <!-- The name line is always there, empty until something says whose the save is: in the game a block put
         in late (the name comes with what the game reads of the save, when the save's file name told nothing)
         was not drawn until the mouse passed over the card. Only its text changes. -->
    <div class="about">
      <div class="who">{who(row, row.raceName)}</div>
      <div class="facts">
        {#if said(played(row))}<span class="fact" data-cap="Time played">{played(row)}</span>{/if}
        {#if said(made(row))}<span class="fact" data-cap="Saved">{made(row)}</span>{/if}
      </div>
    </div>
    {#if row.corrupt || row.obsolete}
      <div class="note bad">{row.corrupt ? 'The game cannot read this save.' : 'This save is of a version the game no longer loads.'}</div>
    {/if}
  {/if}
</div>

<style>
  .save {
    flex: none;
  }

  /* The save's picture in a frame of gold, whatever the picture's own shape. Until the game has read the
     save the frame holds the save's icon. */
  .shot {
    display: flex;
    align-items: center;
    justify-content: center;
    padding: calc(var(--u) * 3);
    border: 1px solid transparent;
    box-sizing: border-box;
    background:
      radial-gradient(ellipse 70% 80% at 50% 40%, rgba(var(--ls-ice-rgb), .09), rgba(var(--ls-ice-rgb), 0)) padding-box,
      linear-gradient(180deg, #12151a, #08090b) padding-box,
      var(--ls-gold) border-box;
    box-shadow: var(--ls-elevation);
  }

  .shot img {
    display: block;
    width: 100%;
    height: 100%;
    object-fit: cover;
    animation: ls-fade var(--ls-t3) ease both;
  }

  .about {
    margin-top: var(--ls-s4);
  }

  /* A plain block: the script cuts a long name (cut). Empty, it still holds its line, so the facts under it
     do not move when the name comes. */
  .who {
    min-height: calc(var(--ls-text-subhead) * var(--ls-leading-heading));
    overflow-wrap: anywhere;
    font-size: var(--ls-text-subhead);
    font-weight: var(--ls-heading-weight);
    line-height: var(--ls-leading-heading);
    color: var(--ls-ink);
  }

  .facts {
    display: flex;
    flex-wrap: wrap;
  }

  /* What a number is stands over it in small capitals: the fact's data-cap. */
  .fact {
    margin: var(--ls-s3) var(--ls-s6) 0 0;
    font-size: var(--ls-text-body);
    white-space: nowrap;
    color: var(--ls-ink-2);
  }

  .fact::before {
    content: attr(data-cap);
    display: block;
    font-size: var(--ls-text-caption);
    font-weight: 500;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
  }

  .note {
    margin-top: var(--ls-s4);
    font-size: var(--ls-text-small);
    color: var(--ls-mute);
  }

  .note.bad {
    color: var(--ls-loss);
  }
</style>
