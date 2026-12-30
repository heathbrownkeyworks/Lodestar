<script>
  import { onMount } from 'svelte';
  import { connectMenu, figure, listWindow } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import HintBar from '@lodestar/ui/HintBar.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import BookPage from './BookPage.svelte';
  import { parseBookContent } from './parser.js';

  const validThemes = new Set(['skyrim', 'regal', 'obsidian', 'frost']);
  const sizes = ['sm', 'md', 'lg'];
  const sizeLabels = { sm: 'Small', md: 'Medium', lg: 'Large' };

  let theme = $state('skyrim');
  let up = $state(false);
  let bound = $state({});
  let book = $state(null);
  let bookImages = $state({});

  // Reading preferences (persisted in C++ settings and toggleable live)
  let textSize = $state('md');
  let paperTone = $state('warm'); // 'warm' | 'night'

  // Pagination & physical two-phase page-turn animation
  let spreadIndex = $state(0);
  let turnDir = $state(null);   // 'next' | 'prev' | null
  let turnPhase = $state(0);    // 0 = idle, 1 = folding to spine, 2 = unfolding from spine
  let outgoingPage = $state(null);
  let outgoingShowTitle = $state(false);
  let turnTimer = null;
  let pendingSpread = null;

  // Note scroll state
  let noteEl = $state(null);
  let noteScroll = $state(null);

  function readTheme() {
    const t = document.documentElement.dataset.theme;
    theme = t === 'ostim' ? 'obsidian' : validThemes.has(t) ? t : 'skyrim';
  }

  onMount(() => {
    readTheme();
    const obs = new MutationObserver(readTheme);
    obs.observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
    return () => {
      obs.disconnect();
      clearTurn();
    };
  });

  function clearTurn() {
    if (turnTimer) {
      clearTimeout(turnTimer);
      turnTimer = null;
    }
    pendingSpread = null;
    turnDir = null;
    turnPhase = 0;
    outgoingPage = null;
    outgoingShowTitle = false;
  }

  function applyState(next) {
    if (!next || typeof next !== 'object') return;
    clearTurn();
    book = next;
    bookImages = next.images && typeof next.images === 'object' ? { ...next.images } : {};
    spreadIndex = 0;
    if (next.textSize && sizes.includes(next.textSize)) textSize = next.textSize;
    if (next.paperTone === 'warm' || next.paperTone === 'night') paperTone = next.paperTone;
    if (noteEl) noteEl.scrollTop = 0;
  }

  const bookKind = $derived.by(() => {
    if (!book) return 'book';
    if (book.kind === 'note' || book.kind === 'journal' || book.kind === 'book') return book.kind;
    return book.isNote ? 'note' : 'book';
  });

  const isNote = $derived(bookKind === 'note');
  const isJournal = $derived(bookKind === 'journal');
  const isLetter = $derived(
    isNote && /\b(letter|missive|invitation|warrant|bounty)\b/i.test(book?.title ?? ''),
  );

  const parsed = $derived.by(() => {
    if (!book) return { pages: [], noteBlocks: [] };
    return parseBookContent(book.text ?? '', {
      kind: bookKind,
      isNote,
      title: book.title ?? '',
      textSize,
      images: bookImages,
    });
  });

  const pages = $derived(parsed.pages);
  const totalPages = $derived(Math.max(1, pages.length));
  const totalSpreads = $derived(Math.max(1, Math.ceil(totalPages / 2)));

  // Keep spreadIndex within bounds whenever font size changes pagination
  $effect(() => {
    if (spreadIndex >= totalSpreads) {
      spreadIndex = Math.max(0, totalSpreads - 1);
    }
  });

  const leftPage = $derived(pages[spreadIndex * 2] ?? null);
  const rightPage = $derived(pages[spreadIndex * 2 + 1] ?? null);
  const canPrev = $derived(!isNote && spreadIndex > 0);
  const canNext = $derived(!isNote && spreadIndex < totalSpreads - 1);

  const spreadLabel = $derived.by(() => {
    const first = spreadIndex * 2 + 1;
    const second = Math.min(totalPages, first + 1);
    if (totalPages <= 1 || first === second) return `Page ${first} of ${totalPages}`;
    return `Pages ${first}–${second} of ${totalPages}`;
  });

  const progressPct = $derived(
    totalSpreads <= 1 ? 100 : Math.round(((spreadIndex + 1) / totalSpreads) * 100),
  );

  function turnPage(dir) {
    if (!book || isNote) return;
    const delta = dir === 'next' ? 1 : -1;

    // If a turn is already in progress, commit its pending spread before starting the next.
    if (turnTimer) {
      if (pendingSpread !== null) {
        spreadIndex = pendingSpread;
        pendingSpread = null;
      }
      clearTimeout(turnTimer);
      turnTimer = null;
    }

    const target = spreadIndex + delta;
    if (target < 0 || target >= totalSpreads) {
      clearTurn();
      return;
    }

    const outPage = dir === 'next' ? rightPage : leftPage;
    outgoingPage = outPage;
    outgoingShowTitle = !isJournal && dir === 'prev' && spreadIndex === 0;
    turnDir = dir;
    turnPhase = 1;
    pendingSpread = target;
    menu.send(`turn|${dir}`);

    turnTimer = setTimeout(() => {
      spreadIndex = target;
      pendingSpread = null;
      turnPhase = 2;
      turnTimer = setTimeout(() => {
        clearTurn();
      }, 165);
    }, 165);
  }

  function cycleTextSize() {
    const next = sizes[(sizes.indexOf(textSize) + 1) % sizes.length];
    textSize = next;
    menu.send(`size|${next}`);
  }

  function togglePaperTone() {
    const next = paperTone === 'warm' ? 'night' : 'warm';
    paperTone = next;
    menu.send(`paper|${next}`);
  }

  function takeBook() {
    if (!book?.canTake || book?.stealBlocked) return;
    menu.send('take');
  }

  function scrollNote(delta) {
    if (!noteEl) return;
    noteEl.scrollTop += delta;
    syncNoteScroll();
  }

  function syncNoteScroll() {
    noteScroll = noteEl ? listWindow(noteEl) : null;
  }

  $effect(() => {
    if (!isNote || !noteEl) return;
    // Re-sync scroll thumb when text size or content updates
    textSize;
    parsed.noteBlocks.length;
    requestAnimationFrame(syncNoteScroll);
  });

  const menu = connectMenu({
    onShow(payload, keys) {
      up = true;
      bound = keys ?? {};
      if (payload) {
        applyState(payload);
        if (payload.hasImages) {
          menu.send('images');
        }
      }
    },
    onHide() {
      up = false;
      clearTurn();
    },
    onUpdate(payload) {
      if (!payload || typeof payload !== 'object') return;
      if (payload.images && typeof payload.images === 'object') {
        bookImages = { ...bookImages, ...payload.images };
      }
      if ('title' in payload || 'text' in payload || 'kind' in payload || 'isNote' in payload) {
        applyState({ ...(book ?? {}), ...payload, images: { ...bookImages, ...(payload.images ?? {}) } });
      }
    },
    onAction(action) {
      if (!up || !book) return;
      if (action === 'back' || action === 'cancel') {
        menu.close();
        return;
      }
      if (action === 'secondary') {
        cycleTextSize();
        return;
      }
      if (action === 'tertiary') {
        togglePaperTone();
        return;
      }
      if (action === 'accept' && book.canTake) {
        takeBook();
        return;
      }
      if (isNote) {
        if (action === 'up' || action === 'pageUp') scrollNote(-110);
        if (action === 'down' || action === 'pageDown') scrollNote(110);
        return;
      }
      if (action === 'right' || action === 'nextTab' || action === 'pageDown') {
        turnPage('next');
      } else if (action === 'left' || action === 'previousTab' || action === 'pageUp') {
        turnPage('prev');
      }
    },
  });

  function onKeyDown(e) {
    if (!up || !book) return;
    const key = e.key.toLowerCase();
    if (key === 'f') {
      e.preventDefault();
      cycleTextSize();
    } else if (key === 'v') {
      e.preventDefault();
      togglePaperTone();
    }
  }

  function onWheel(e) {
    if (!up || !book || isNote) return;
    if (Math.abs(e.deltaY) < 6) return;
    e.preventDefault();
    turnPage(e.deltaY > 0 ? 'next' : 'prev');
  }

  const assetDir = $derived(`${artBase()}book/`);
  const bookSrc = $derived(`${assetDir}book-${theme}.png`);
  const journalSrc = $derived(`${assetDir}journal-folio.png`);
  const spreadArtSrc = $derived(isJournal ? journalSrc : bookSrc);
  const noteSrc = $derived(`${assetDir}note-parchment.png`);
  const waxSealSrc = $derived(`${assetDir}wax-seal.png`);
  const dropcapSrc = $derived(`${assetDir}dropcap-frame.png`);
  const dividerSrc = $derived(`${assetDir}divider-ornament.png`);

  const night = $derived(paperTone === 'night');

  // Dynamic underlying pages during phase 1 so the destination page is revealed underneath the folding leaf
  const visibleLeftPage = $derived(
    turnDir === 'prev' && turnPhase === 1 ? (pages[(spreadIndex - 1) * 2] ?? null) : leftPage,
  );
  const visibleRightPage = $derived(
    turnDir === 'next' && turnPhase === 1 ? (pages[(spreadIndex + 1) * 2 + 1] ?? null) : rightPage,
  );
  const visibleLeftShowTitle = $derived(
    !isJournal && (turnDir === 'prev' && turnPhase === 1 ? spreadIndex - 1 === 0 : spreadIndex === 0),
  );

  // Native Lodestar HintBar items (automatically styled by all 4 Lodestar themes)
  const hintItems = $derived.by(() => {
    const items = [];
    if (isNote) {
      items.push({
        action: ['up', 'down'],
        keys: ['W', 'S'],
        pad: ['dpad'],
        label: 'Scroll',
      });
    } else {
      items.push({
        action: ['left', 'right'],
        keys: ['A', 'D'],
        pad: ['LB', 'RB'],
        label: 'Turn Page',
        onpick: canNext ? () => turnPage('next') : canPrev ? () => turnPage('prev') : undefined,
      });
    }
    if (book?.canTake) {
      const noun = isNote ? (isLetter ? 'Letter' : 'Note') : isJournal ? 'Journal' : 'Book';
      const verb = book.stolen ? (book.stealBlocked ? 'Sneak to Steal' : 'Steal') : 'Take';
      items.push({
        action: 'accept',
        keys: ['E'],
        pad: ['A'],
        label: `${verb} ${noun}`,
        tone: book.stolen ? 'loss' : '',
        onpick: book.stealBlocked ? undefined : takeBook,
      });
    }
    items.push({
      keys: ['F'],
      pad: ['X'],
      label: `Text: ${sizeLabels[textSize]}`,
      onpick: cycleTextSize,
    });
    items.push({
      keys: ['V'],
      pad: ['Y'],
      label: night ? 'Paper: Night' : 'Paper: Parchment',
      onpick: togglePaperTone,
    });
    items.push({
      action: 'back',
      keys: ['Tab'],
      pad: ['B'],
      label: 'Close',
      onpick: () => menu.close(),
    });
    return items;
  });

  const barStats = $derived.by(() => {
    if (!book) return [];
    const list = [];
    if (typeof book.value === 'number' && book.value > 0) {
      list.push({ art: 'gold', text: figure(book.value) });
    }
    if (typeof book.weight === 'number' && book.weight > 0) {
      list.push({ art: 'weight', text: book.weight.toFixed(1) });
    }
    return list;
  });
</script>

<svelte:window onkeydown={onKeyDown} onwheel={onWheel} />

{#if up && book}
  <div class="book-root" class:night>
    <!-- Soft atmospheric scrim that dims the live Skyrim world behind the tome -->
    <div class="scrim" aria-hidden="true"></div>

    <!-- Top Native Lodestar Header (inherits Skyrim / Regal / Obsidian / Frost themes) -->
    <header class="top-header">
      <div class="header-inner">
        <div class="title-row">
          <h1 class="menu-title">{book.title || (isNote ? (isLetter ? 'Letter' : 'Note') : isJournal ? 'Journal' : 'Book')}</h1>
          <div class="badge-row">
            {#if book.skill}
              <Tag label="Teaches {book.skill}" tone="gain" />
            {/if}
            {#if book.spell}
              <Tag label="Spell: {book.spell}" tone="ice" />
            {/if}
            {#if book.stolen}
              <Tag label="Stolen" tone="loss" />
            {/if}
            {#if isNote}
              <Tag label={isLetter ? 'Letter' : 'Note'} tone="plain" />
            {:else}
              {#if isJournal}
                <Tag label="Journal" tone="plain" />
              {/if}
              {#if book.unread}
                <Tag label="Unread" tone="warm" />
              {:else}
                <Tag label="Read" tone="plain" />
              {/if}
            {/if}
          </div>
        </div>
        <Rule />
      </div>
    </header>

    <!-- Center Stage: Open Bound Tome OR Clean Leather Journal OR Wax-Sealed Parchment Note/Letter -->
    <main class="stage">
      {#if isNote}
        <article class="note-stage" aria-label={book.title || (isLetter ? 'Letter' : 'Note')}>
          <img src={noteSrc} alt="" class="note-art" />
          {#if night}
            <div class="note-night-veil" aria-hidden="true"></div>
          {/if}

          <div class="note-body-wrap">
            <div
              class="note-scroll size-{textSize}"
              bind:this={noteEl}
              onscroll={syncNoteScroll}
            >
              {#if book.title}
                <h2 class="note-heading">{book.title}</h2>
                <img src={dividerSrc} alt="" class="note-divider" />
              {/if}
              {#each parsed.noteBlocks as block}
                {#if block.kind === 'divider'}
                  <img src={dividerSrc} alt="" class="note-divider inline" />
                {:else if block.kind === 'image'}
                  {@const resolved = bookImages?.[block.key]}
                  {#if resolved?.url}
                    <div class="note-image align-{block.align}">
                      <img src={resolved.url} alt="" class="note-img" />
                    </div>
                  {/if}
                {:else}
                  <p class="note-para align-{block.align}" class:heading={block.heading}>
                    {#each block.runs as run}
                      {#if run.br}
                        <br />
                      {:else}
                        <span class:italic={run.italic} class:bold={run.bold}>{run.text}</span>
                      {/if}
                    {/each}
                  </p>
                {/if}
              {/each}
            </div>
            {#if noteScroll}
              <div class="note-bar">
                <Scrollbar
                  top={noteScroll.top}
                  size={noteScroll.size}
                  onseek={(top) => {
                    if (!noteEl) return;
                    noteEl.scrollTop = top * noteEl.scrollHeight;
                    syncNoteScroll();
                  }}
                />
              </div>
            {/if}
          </div>

          <img src={waxSealSrc} alt="" class="wax-seal" />
        </article>
      {:else}
        <div class="tome-column">
          <article class="tome-stage" class:journal={isJournal} aria-label={book.title || (isJournal ? 'Journal' : 'Book')}>
            <!-- Painted open hardcover tome (theme-matched) or clean leather field journal -->
            <img src={spreadArtSrc} alt="" class="tome-art" />

            <!-- Optional Smoked Night Vellum wash over inner parchment pages -->
            {#if night}
              <div class="page-night-veil left" aria-hidden="true"></div>
              <div class="page-night-veil right" aria-hidden="true"></div>
            {/if}

            <!-- Left Page Content -->
            <div class="page-slot left">
              <BookPage
                page={visibleLeftPage}
                side="left"
                title={book.title}
                showTitle={visibleLeftShowTitle}
                journal={isJournal}
                {dropcapSrc}
                {dividerSrc}
                images={bookImages}
                {textSize}
                {night}
              />
            </div>

            <!-- Right Page Content -->
            <div class="page-slot right">
              <BookPage
                page={visibleRightPage}
                side="right"
                title={book.title}
                showTitle={false}
                journal={isJournal}
                {dropcapSrc}
                {dividerSrc}
                images={bookImages}
                {textSize}
                {night}
              />
            </div>

            <!-- Physical Two-Phase Page-Turn Leaf (100% GPU transform + opacity) -->
            {#if turnDir && turnPhase === 1}
              <div class="turn-leaf {turnDir === 'next' ? 'right fold-to-spine-left' : 'left fold-to-spine-right'}" class:night>
                <div class="turn-leaf-paper">
                  <BookPage
                    page={outgoingPage}
                    side={turnDir === 'next' ? 'right' : 'left'}
                    title={book.title}
                    showTitle={outgoingShowTitle}
                    journal={isJournal}
                    {dropcapSrc}
                    {dividerSrc}
                    images={bookImages}
                    {textSize}
                    {night}
                  />
                </div>
                <div class="turn-leaf-shade {turnDir === 'next' ? 'from-right' : 'from-left'}"></div>
              </div>
            {:else if turnDir && turnPhase === 2}
              <div class="turn-leaf {turnDir === 'next' ? 'left unfold-from-spine-left' : 'right unfold-from-spine-right'}" class:night>
                <div class="turn-leaf-paper">
                  <BookPage
                    page={turnDir === 'next' ? leftPage : rightPage}
                    side={turnDir === 'next' ? 'left' : 'right'}
                    title={book.title}
                    showTitle={!isJournal && (turnDir === 'next' ? false : spreadIndex === 0)}
                    journal={isJournal}
                    {dropcapSrc}
                    {dividerSrc}
                    images={bookImages}
                    {textSize}
                    {night}
                  />
                </div>
                <div class="turn-leaf-shade {turnDir === 'next' ? 'unfold-left' : 'unfold-right'}"></div>
              </div>
            {/if}

            <!-- Clickable outer page edges with subtle hover corner cue -->
            {#if canPrev}
              <button
                type="button"
                class="turn-zone left"
                aria-label="Previous page"
                onclick={() => turnPage('prev')}
              >
                <span class="turn-arrow">‹</span>
              </button>
            {/if}
            {#if canNext}
              <button
                type="button"
                class="turn-zone right"
                aria-label="Next page"
                onclick={() => turnPage('next')}
              >
                <span class="turn-arrow">›</span>
              </button>
            {/if}
          </article>

          <!-- Scholar's Progress Hairline below spine -->
          <div class="progress-strip">
            <span class="spread-caption">{spreadLabel}</span>
            <div class="progress-track">
              <div class="progress-fill" style:width="{progressPct}%"></div>
              <span class="progress-pip" style:left="{progressPct}%"></span>
            </div>
          </div>
        </div>
      {/if}
    </main>

    <!-- Native Lodestar HintBar (exact theme parity across Skyrim, Regal, Obsidian, Frost) -->
    <div class="footer-wrap">
      <HintBar hints={hintItems} {bound} stats={barStats} />
    </div>
  </div>
{/if}

<style>
  :global(html, body) {
    margin: 0;
    padding: 0;
    width: 100%;
    height: 100%;
    overflow: hidden;
    background: transparent;
    user-select: none;
  }

  .book-root {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    font-family: var(--ls-font);
    color: var(--ls-ink);
    animation: ls-fade var(--ls-t2) var(--ls-ease-out) both;
  }

  .scrim {
    position: fixed;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    z-index: 0;
    background:
      var(--ls-aura),
      radial-gradient(circle at 50% 50%, rgba(4, 6, 9, .54) 0%, rgba(3, 4, 7, .82) 64%, rgba(2, 3, 5, .92) 100%);
    pointer-events: none;
  }

  /* ===================== TOP NATIVE LODESTAR HEADER ===================== */
  .top-header {
    position: relative;
    z-index: 3;
    flex: none;
    display: flex;
    justify-content: center;
    padding: calc(var(--uf) * 20) calc(var(--uf) * 64) 0;
    animation: ls-rise var(--ls-t3) var(--ls-ease-out) both;
  }

  .header-inner {
    width: min(calc(var(--uf) * 1160), 86vw);
  }

  .title-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: calc(var(--uf) * 8);
  }

  .menu-title {
    margin: 0;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 28);
    font-weight: var(--ls-heading-weight);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-ink);
    text-shadow: var(--ls-text-shadow);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
    padding-right: calc(var(--u) * 16);
  }

  .badge-row {
    display: flex;
    align-items: center;
    flex: none;
  }

  .badge-row :global(.tag + .tag) {
    margin-left: calc(var(--u) * 8);
  }

  /* ===================== CENTER STAGE ===================== */
  .stage {
    position: relative;
    z-index: 2;
    flex: 1;
    min-height: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: calc(var(--uf) * 6) calc(var(--uf) * 48) calc(var(--uf) * 8);
  }

  /* ===================== OPEN BOUND TOME ===================== */
  .tome-column {
    display: flex;
    flex-direction: column;
    align-items: center;
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  /* Aspect ratio locked to the cropped 1360x896 Sunburst tome masters (~1.518) */
  .tome-stage {
    position: relative;
    height: min(calc(var(--uf) * 804), 75.5vh);
    width: calc(min(calc(var(--uf) * 804), 75.5vh) * 1.518);
    max-width: 90vw;
    flex: none;
  }

  .tome-art {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    height: 100%;
    object-fit: fill;
    pointer-events: none;
    z-index: 1;
  }

  /* Optional Smoked Night Vellum overlay on inner pages */
  .page-night-veil {
    position: absolute;
    top: 6.2%;
    bottom: 13.8%;
    z-index: 2;
    background: linear-gradient(180deg, rgba(16, 17, 21, .9), rgba(11, 12, 16, .93));
    border: 1px solid rgba(226, 200, 146, .18);
    pointer-events: none;
  }

  .page-night-veil.left {
    left: 8.6%;
    width: 39.6%;
    background: linear-gradient(90deg, rgba(14, 15, 19, .92) 0%, rgba(18, 19, 24, .9) 84%, rgba(6, 7, 10, .96) 100%);
  }

  .page-night-veil.right {
    left: 51.8%;
    width: 39.6%;
    background: linear-gradient(90deg, rgba(6, 7, 10, .96) 0%, rgba(18, 19, 24, .9) 16%, rgba(14, 15, 19, .92) 100%);
  }

  /* Live text page columns precisely inset inside the painted parchment margins (above mountain footers) */
  .page-slot {
    position: absolute;
    top: 9.2%;
    bottom: 18.2%;
    z-index: 3;
    overflow: hidden;
  }

  .page-slot.left {
    left: 11.4%;
    width: 34.4%;
  }

  .page-slot.right {
    left: 54.2%;
    width: 34.4%;
  }

  /* ===================== CLEAN LEATHER JOURNAL GEOMETRY ===================== */
  .tome-stage.journal {
    height: min(calc(var(--uf) * 796), 75vh);
    width: calc(min(calc(var(--uf) * 796), 75vh) * 1.5455);
  }

  .tome-stage.journal .page-night-veil {
    top: 3.1%;
    bottom: 3.6%;
  }

  .tome-stage.journal .page-night-veil.left {
    left: 5.0%;
    width: 44.6%;
    border-radius: calc(var(--uf) * 10) 0 0 calc(var(--uf) * 10);
  }

  .tome-stage.journal .page-night-veil.right {
    left: 50.4%;
    width: 44.6%;
    border-radius: 0 calc(var(--uf) * 10) calc(var(--uf) * 10) 0;
  }

  .tome-stage.journal .page-slot {
    top: 5.8%;
    bottom: 6.2%;
  }

  .tome-stage.journal .page-slot.left {
    left: 7.4%;
    width: 39.2%;
  }

  .tome-stage.journal .page-slot.right {
    left: 53.4%;
    width: 39.2%;
  }

  .tome-stage.journal .turn-leaf {
    top: 3.2%;
    bottom: 3.8%;
    width: 44.6%;
  }

  .tome-stage.journal .turn-leaf.left {
    left: 5.0%;
  }

  .tome-stage.journal .turn-leaf.right {
    left: 50.4%;
  }

  .tome-stage.journal .turn-zone {
    top: 5%;
    bottom: 5%;
  }

  .tome-stage.journal .turn-zone.left {
    left: 3.5%;
  }

  .tome-stage.journal .turn-zone.right {
    right: 3.5%;
  }

  /* ===================== TWO-PHASE PHYSICAL PAGE TURN ===================== */
  .turn-leaf {
    position: absolute;
    top: 6.4%;
    bottom: 14.0%;
    width: 39.5%;
    z-index: 6;
    overflow: hidden;
    pointer-events: none;
    background: linear-gradient(180deg, #ecdab8, #e4cea5 55%, #d9bf91);
    box-shadow: 0 4px 22px rgba(0, 0, 0, .42);
    will-change: transform, opacity;
  }

  .turn-leaf.night {
    background: linear-gradient(180deg, #16181d, #111318);
    border: 1px solid rgba(226, 200, 146, .16);
  }

  :global(html[data-theme="frost"]) .turn-leaf:not(.night) {
    background: linear-gradient(180deg, #e7e5df, #dbd9d1);
  }

  .turn-leaf.left {
    left: 8.7%;
  }

  .turn-leaf.right {
    left: 51.8%;
  }

  .turn-leaf-paper {
    position: absolute;
    top: 3.6%;
    bottom: 3.2%;
    left: 6.8%;
    right: 6.8%;
    overflow: hidden;
  }

  .turn-leaf-shade {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    pointer-events: none;
  }

  .turn-leaf-shade.from-right {
    background: linear-gradient(90deg, rgba(0, 0, 0, .28) 0%, rgba(255, 248, 232, .22) 65%, rgba(0, 0, 0, .24) 100%);
  }

  .turn-leaf-shade.from-left {
    background: linear-gradient(90deg, rgba(0, 0, 0, .24) 0%, rgba(255, 248, 232, .22) 35%, rgba(0, 0, 0, .28) 100%);
  }

  .turn-leaf-shade.unfold-left {
    background: linear-gradient(90deg, rgba(255, 248, 232, .18) 0%, rgba(0, 0, 0, 0) 65%, rgba(0, 0, 0, .32) 100%);
  }

  .turn-leaf-shade.unfold-right {
    background: linear-gradient(90deg, rgba(0, 0, 0, .32) 0%, rgba(0, 0, 0, 0) 35%, rgba(255, 248, 232, .18) 100%);
  }

  .fold-to-spine-left {
    transform-origin: 0% 50%;
    animation: ls-book-fold-l .165s cubic-bezier(.4, 0, 1, 1) forwards;
  }

  .unfold-from-spine-left {
    transform-origin: 100% 50%;
    animation: ls-book-unfold-l .165s cubic-bezier(0, 0, .2, 1) forwards;
  }

  .fold-to-spine-right {
    transform-origin: 100% 50%;
    animation: ls-book-fold-r .165s cubic-bezier(.4, 0, 1, 1) forwards;
  }

  .unfold-from-spine-right {
    transform-origin: 0% 50%;
    animation: ls-book-unfold-r .165s cubic-bezier(0, 0, .2, 1) forwards;
  }

  @keyframes ls-book-fold-l {
    from { transform: scaleX(1) skewY(0deg); opacity: 1; }
    to   { transform: scaleX(.02) skewY(-3.4deg); opacity: .92; }
  }

  @keyframes ls-book-unfold-l {
    from { transform: scaleX(.02) skewY(3.4deg); opacity: .92; }
    to   { transform: scaleX(1) skewY(0deg); opacity: 1; }
  }

  @keyframes ls-book-fold-r {
    from { transform: scaleX(1) skewY(0deg); opacity: 1; }
    to   { transform: scaleX(.02) skewY(3.4deg); opacity: .92; }
  }

  @keyframes ls-book-unfold-r {
    from { transform: scaleX(.02) skewY(-3.4deg); opacity: .92; }
    to   { transform: scaleX(1) skewY(0deg); opacity: 1; }
  }

  /* ===================== CLICKABLE TURN ZONES ===================== */
  .turn-zone {
    position: absolute;
    top: 10%;
    bottom: 16%;
    width: 7.5%;
    z-index: 8;
    border: 0;
    padding: 0;
    background: transparent;
    cursor: pointer;
    display: flex;
    align-items: center;
    justify-content: center;
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
  }

  .turn-zone.left {
    left: 6.5%;
    background: linear-gradient(90deg, rgba(0, 0, 0, .18), rgba(0, 0, 0, 0));
  }

  .turn-zone.right {
    right: 6.5%;
    background: linear-gradient(270deg, rgba(0, 0, 0, .18), rgba(0, 0, 0, 0));
  }

  .turn-zone:hover {
    opacity: 1;
  }

  .turn-arrow {
    font-family: var(--ls-font-display);
    font-size: calc(var(--uf) * 44);
    color: var(--ls-ink);
    text-shadow: 0 2px 10px rgba(0, 0, 0, .9);
  }

  /* ===================== PROGRESS HAIRLINE ===================== */
  .progress-strip {
    display: flex;
    flex-direction: column;
    align-items: center;
    margin-top: calc(var(--uf) * 12);
    width: calc(var(--uf) * 440);
  }

  .spread-caption {
    font-family: var(--ls-font-book);
    font-style: italic;
    font-size: calc(var(--u) * 18);
    letter-spacing: .06em;
    color: var(--ls-ink-2);
    text-shadow: var(--ls-text-shadow);
    margin-bottom: calc(var(--uf) * 6);
  }

  .progress-track {
    position: relative;
    width: 100%;
    height: 2px;
    background: var(--ls-rule-soft);
  }

  .progress-fill {
    height: 100%;
    background: var(--ls-gradient-flat);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-far);
    transition: width var(--ls-t2) var(--ls-ease-out);
  }

  .progress-pip {
    position: absolute;
    top: calc(var(--u) * -3);
    width: calc(var(--u) * 8);
    height: calc(var(--u) * 8);
    margin-left: calc(var(--u) * -4);
    background: var(--ls-ink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 10) var(--ls-glow-far);
    transition: left var(--ls-t2) var(--ls-ease-out);
  }

  :global(html[data-theme="regal"]) .progress-pip {
    border-radius: 50%;
    transform: none;
  }

  :global(html[data-theme="obsidian"]) .progress-pip {
    width: calc(var(--u) * 16);
    height: 2px;
    top: 0;
    margin-left: calc(var(--u) * -8);
    transform: none;
  }

  :global(html[data-theme="frost"]) .progress-pip {
    width: 2px;
    height: calc(var(--u) * 12);
    top: calc(var(--u) * -5);
    margin-left: -1px;
    transform: none;
  }

  :global(html[data-theme="ostim"]) .progress-pip {
    box-sizing: border-box;
    border: 1px solid #ffb6c1;
    background: #09080d;
    box-shadow: 0 0 calc(var(--u) * 10) rgba(255, 182, 193, .85);
  }

  /* ===================== WAX-SEALED NOTE SHEET ===================== */
  .note-stage {
    position: relative;
    height: min(calc(var(--uf) * 835), 79vh);
    width: calc(min(calc(var(--uf) * 835), 79vh) * 0.65);
    max-width: 82vw;
    flex: none;
    animation: ls-pop var(--ls-t3) var(--ls-ease-out) both;
  }

  .note-art {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    height: 100%;
    object-fit: fill;
    pointer-events: none;
    z-index: 1;
  }

  .note-night-veil {
    position: absolute;
    top: 5.5%;
    right: 6.5%;
    bottom: 5.5%;
    left: 6.5%;
    z-index: 2;
    background: linear-gradient(180deg, rgba(16, 15, 18, .9), rgba(11, 10, 14, .94));
    border: 1px solid rgba(226, 200, 146, .2);
    pointer-events: none;
  }

  .note-body-wrap {
    position: absolute;
    top: 8.5%;
    right: 11.0%;
    bottom: 9.5%;
    left: 11.5%;
    z-index: 3;
    display: flex;
  }

  .note-scroll {
    flex: 1;
    min-width: 0;
    height: 100%;
    overflow-y: auto;
    padding-right: calc(var(--uf) * 10);
    padding-bottom: calc(var(--uf) * 44);
    box-sizing: border-box;
    font-family: var(--ls-font-hand);
    color: #26180c;
  }

  .book-root.night .note-scroll {
    color: #ece0c8;
  }

  .note-scroll::-webkit-scrollbar {
    width: 0;
    display: none;
  }

  .note-scroll.size-sm { --nt-fs: calc(var(--uf) * 19); }
  .note-scroll.size-md { --nt-fs: calc(var(--uf) * 21.5); }
  .note-scroll.size-lg { --nt-fs: calc(var(--uf) * 25); }

  .note-heading {
    margin: 0 0 calc(var(--uf) * 4);
    text-align: center;
    font-family: var(--ls-font-hand);
    font-size: calc(var(--nt-fs) * 1.22);
    font-weight: 400;
    line-height: 1.2;
    color: #2f1a0a;
  }

  .book-root.night .note-heading {
    color: #f4ddb2;
  }

  .note-divider {
    display: block;
    width: 60%;
    max-width: calc(var(--uf) * 230);
    height: auto;
    margin: calc(var(--uf) * 4) auto calc(var(--uf) * 12);
    opacity: .88;
  }

  .note-divider.inline {
    margin: calc(var(--uf) * 9) auto;
    width: 46%;
  }

  .note-para {
    margin: 0 0 calc(var(--uf) * 11);
    font-size: var(--nt-fs);
    line-height: 1.42;
  }

  .note-para.align-center { text-align: center; }
  .note-para.align-right { text-align: right; }

  .note-para.heading {
    font-size: calc(var(--nt-fs) * 1.15);
    color: #361e0c;
  }

  .book-root.night .note-para.heading {
    color: #f4ddb2;
  }

  .note-para span.italic { font-style: italic; }
  .note-para span.bold { font-weight: 600; }

  .note-image {
    display: flex;
    justify-content: center;
    margin: calc(var(--uf) * 10) 0 calc(var(--uf) * 12);
  }

  .note-image.align-left {
    justify-content: flex-start;
  }

  .note-image.align-right {
    justify-content: flex-end;
  }

  .note-img {
    display: block;
    max-width: 100%;
    max-height: calc(var(--uf) * 560);
    width: auto;
    height: auto;
    object-fit: contain;
  }

  .book-root.night .note-img {
    box-sizing: border-box;
    padding: calc(var(--uf) * 8);
    border-radius: calc(var(--uf) * 4);
    background: rgba(232, 219, 194, .88);
    box-shadow: 0 2px 10px rgba(0, 0, 0, .42);
  }

  .note-bar {
    flex: none;
    width: calc(var(--uf) * 14);
    margin-left: calc(var(--uf) * 4);
  }

  .wax-seal {
    position: absolute;
    right: 9.5%;
    bottom: 6.2%;
    width: 23%;
    height: auto;
    z-index: 4;
    pointer-events: none;
  }

  /* ===================== NATIVE LODESTAR FOOTER ===================== */
  .footer-wrap {
    position: relative;
    z-index: 4;
    flex: none;
    padding: 0 calc(var(--uf) * 44) calc(var(--uf) * 8);
  }
</style>
