<script>
  import { toRoman } from './parser.js';

  let {
    page = null,
    side = 'left',
    title = '',
    showTitle = false,
    journal = false,
    dropcapSrc = '',
    dividerSrc = '',
    images = {},
    textSize = 'md',
    night = false,
  } = $props();

  const runningHeader = $derived((title || 'Journal').trim());
</script>

<div class="page-sheet {side} size-{textSize}" class:night class:journal>
  {#if journal}
    <div class="journal-head {side}" aria-hidden="true">
      {#if side === 'left'}
        <svg class="corner-star" viewBox="0 0 24 24" width="24" height="24">
          <path d="M12 1 L14.2 9.8 L23 12 L14.2 14.2 L12 23 L9.8 14.2 L1 12 L9.8 9.8 Z" fill="currentColor" />
        </svg>
      {/if}
      <span class="journal-rule"></span>
      <span class="journal-running">{runningHeader}</span>
      <span class="journal-rule"></span>
      {#if side === 'right'}
        <svg class="corner-star" viewBox="0 0 24 24" width="24" height="24">
          <path d="M12 1 L14.2 9.8 L23 12 L14.2 14.2 L12 23 L9.8 14.2 L1 12 L9.8 9.8 Z" fill="currentColor" />
        </svg>
      {/if}
    </div>
  {:else if showTitle && title}
    <div class="book-heading">
      <h2 class="book-title">{title}</h2>
      {#if dividerSrc}
        <img src={dividerSrc} alt="" class="title-divider" />
      {/if}
    </div>
  {/if}

  <div class="prose">
    {#if page?.blocks?.length}
      {#each page.blocks as block}
        {#if block.kind === 'divider'}
          <div class="ornament-break">
            {#if journal}
              <span class="journal-inline-rule" aria-hidden="true"></span>
              <svg class="inline-star" viewBox="0 0 24 24" width="14" height="14" aria-hidden="true">
                <path d="M12 2 L14 10 L22 12 L14 14 L12 22 L10 14 L2 12 L10 10 Z" fill="currentColor" />
              </svg>
              <span class="journal-inline-rule" aria-hidden="true"></span>
            {:else if dividerSrc}
              <img src={dividerSrc} alt="" class="inline-divider" />
            {/if}
          </div>
        {:else if block.kind === 'image'}
          {@const resolved = images?.[block.key]}
          {@const solo = page.blocks.length === 1}
          {@const displayW = block.width || resolved?.width || 0}
          <div class="book-image align-{block.align}" class:solo>
            {#if resolved?.url}
              <img
                src={resolved.url}
                alt=""
                class="book-img"
                style={displayW > 0 && displayW < 220 && !solo
                  ? `max-width: min(100%, calc(var(--uf) * ${Math.round(displayW * 1.45)}));`
                  : ''}
              />
            {/if}
          </div>
        {:else}
          <p
            class="para align-{block.align}"
            class:heading={block.heading}
            class:hand={block.handwritten}
            class:has-dropcap={!!block.dropcap}
          >
            {#if block.dropcap}
              {#if journal}
                <span class="journal-dropcap" aria-hidden="true">{block.dropcap}</span>
              {:else}
                <span class="dropcap" aria-hidden="true">
                  {#if dropcapSrc}
                    <img src={dropcapSrc} alt="" class="dropcap-frame" />
                  {/if}
                  <span class="dropcap-letter">{block.dropcap}</span>
                </span>
              {/if}
            {/if}
            {#each block.runs as run}
              {#if run.br}
                <br />
              {:else}
                <span class:italic={run.italic} class:bold={run.bold} class:hand={run.handwritten}>{run.text}</span>
              {/if}
            {/each}
          </p>
        {/if}
      {/each}
    {/if}
  </div>

  {#if journal}
    <div class="journal-foot {side}" aria-hidden="true">
      {#if side === 'left'}
        <svg class="corner-star" viewBox="0 0 24 24" width="24" height="24">
          <path d="M12 1 L14.2 9.8 L23 12 L14.2 14.2 L12 23 L9.8 14.2 L1 12 L9.8 9.8 Z" fill="currentColor" />
        </svg>
      {:else}
        <span class="corner-spacer"></span>
      {/if}
      {#if page?.number}
        <span class="journal-folio-wrap">
          <span class="journal-folio-dash"></span>
          <span class="journal-folio-num">{page.number}</span>
          <span class="journal-folio-dash"></span>
        </span>
      {:else}
        <span class="journal-folio-wrap"></span>
      {/if}
      {#if side === 'right'}
        <svg class="corner-star" viewBox="0 0 24 24" width="24" height="24">
          <path d="M12 1 L14.2 9.8 L23 12 L14.2 14.2 L12 23 L9.8 14.2 L1 12 L9.8 9.8 Z" fill="currentColor" />
        </svg>
      {:else}
        <span class="corner-spacer"></span>
      {/if}
    </div>
  {:else if page?.number}
    <div class="folio-num {side}">{toRoman(page.number)}</div>
  {/if}
</div>

<style>
  .page-sheet {
    position: relative;
    width: 100%;
    height: 100%;
    box-sizing: border-box;
    display: flex;
    flex-direction: column;
    font-family: var(--ls-font-book);
    color: #251a10;
    --ink-heading: #2e1d0f;
    --ink-muted: rgba(42, 26, 12, .9);
    --dropcap-ink: #8a5e18;
    --dropcap-bg: rgba(246, 236, 214, .82);
    overflow: hidden;
  }

  .page-sheet.night {
    color: #e6dcc7;
    --ink-heading: #f2dfb8;
    --ink-muted: rgba(232, 218, 186, .88);
    --dropcap-ink: #f0c975;
    --dropcap-bg: rgba(16, 18, 22, .88);
  }

  :global(html[data-theme="frost"]) .page-sheet:not(.night) {
    color: #19222c;
    --ink-heading: #132234;
    --ink-muted: rgba(20, 38, 56, .92);
    --dropcap-ink: #275378;
    --dropcap-bg: rgba(235, 242, 248, .82);
  }

  .page-sheet.size-sm {
    --bk-fs: calc(var(--uf) * 18.5);
    --bk-lh: 1.48;
  }

  .page-sheet.size-md {
    --bk-fs: calc(var(--uf) * 21);
    --bk-lh: 1.5;
  }

  .page-sheet.size-lg {
    --bk-fs: calc(var(--uf) * 24.5);
    --bk-lh: 1.46;
  }

  .book-heading {
    flex: none;
    text-align: center;
    margin-bottom: calc(var(--uf) * 14);
  }

  .book-title {
    margin: 0;
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--uf) * 26);
    font-weight: 600;
    letter-spacing: .09em;
    line-height: 1.22;
    text-transform: uppercase;
    color: var(--ink-heading);
  }

  .title-divider {
    display: block;
    width: 68%;
    max-width: calc(var(--uf) * 280);
    height: auto;
    margin: calc(var(--uf) * 8) auto 0;
    opacity: .92;
  }

  .prose {
    flex: 1;
    min-height: 0;
    display: flex;
    flex-direction: column;
    overflow: hidden;
    padding-bottom: calc(var(--uf) * 48);
  }

  .book-image {
    flex: none;
    display: flex;
    justify-content: center;
    align-items: center;
    max-width: 100%;
    min-height: 0;
    margin: calc(var(--uf) * 8) 0 calc(var(--uf) * 12);
  }

  .book-image.align-left {
    justify-content: flex-start;
  }

  .book-image.align-right {
    justify-content: flex-end;
  }

  .book-image.solo {
    flex: 1;
    justify-content: center;
    margin: calc(var(--uf) * 6) 0;
  }

  .book-img {
    display: block;
    max-width: 100%;
    max-height: 100%;
    width: auto;
    height: auto;
    object-fit: contain;
  }

  .page-sheet.night .book-img {
    box-sizing: border-box;
    padding: calc(var(--uf) * 8);
    border-radius: calc(var(--uf) * 4);
    background: rgba(232, 219, 194, .88);
    box-shadow: 0 2px 10px rgba(0, 0, 0, .42);
  }

  .para {
    margin: 0 0 calc(var(--uf) * 14);
    font-size: var(--bk-fs);
    line-height: var(--bk-lh);
    font-weight: 400;
    text-align: left;
    word-wrap: break-word;
  }

  .para.align-center {
    text-align: center;
  }

  .para.align-right {
    text-align: right;
  }

  .para.heading {
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--bk-fs) * 1.18);
    font-weight: 600;
    letter-spacing: .08em;
    text-transform: uppercase;
    color: var(--ink-heading);
    margin-top: calc(var(--uf) * 6);
    margin-bottom: calc(var(--uf) * 12);
  }

  .para.hand,
  span.hand {
    font-family: var(--ls-font-hand);
    font-size: calc(var(--bk-fs) * 1.06);
  }

  span.italic {
    font-style: italic;
  }

  span.bold {
    font-weight: 600;
  }

  .dropcap {
    position: relative;
    float: left;
    width: calc(var(--uf) * 76);
    height: calc(var(--uf) * 76);
    margin: calc(var(--uf) * 3) calc(var(--uf) * 13) calc(var(--uf) * 4) 0;
    display: flex;
    align-items: center;
    justify-content: center;
    background: var(--dropcap-bg);
  }

  .dropcap-frame {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    width: 100%;
    height: 100%;
    object-fit: contain;
    pointer-events: none;
  }

  .dropcap-letter {
    position: relative;
    z-index: 1;
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--uf) * 40);
    font-weight: 600;
    line-height: 1;
    color: var(--dropcap-ink);
    text-shadow: 0 1px 0 rgba(255, 255, 255, .28);
  }

  .ornament-break {
    display: flex;
    justify-content: center;
    margin: calc(var(--uf) * 12) 0 calc(var(--uf) * 14);
  }

  .inline-divider {
    width: 56%;
    max-width: calc(var(--uf) * 230);
    height: auto;
    opacity: .88;
  }

  .folio-num {
    position: absolute;
    bottom: calc(var(--uf) * 36);
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--uf) * 19);
    font-weight: 600;
    letter-spacing: .14em;
    color: var(--ink-muted);
    pointer-events: none;
  }

  .folio-num.left {
    left: calc(var(--uf) * 10);
  }

  .folio-num.right {
    right: calc(var(--uf) * 10);
  }

  /* Frost's mountain peaks sit on the outer bottom corners, so center the folio cleanly in the open valley. */
  :global(html[data-theme="frost"]) .folio-num.left,
  :global(html[data-theme="frost"]) .folio-num.right {
    left: 0;
    right: 0;
    text-align: center;
    bottom: calc(var(--uf) * 28);
  }

  /* ===================== JOURNAL FOLIO PAGE CHROME ===================== */
  .page-sheet.journal {
    --j-rule: rgba(58, 46, 34, .34);
    --j-star: rgba(74, 62, 50, .72);
    --j-running: rgba(52, 40, 28, .78);
    --j-dropcap: #8c6a2b;
  }

  .page-sheet.journal.night {
    --j-rule: rgba(212, 194, 158, .28);
    --j-star: rgba(170, 208, 232, .8);
    --j-running: rgba(226, 210, 178, .76);
    --j-dropcap: #e4c078;
  }

  :global(html[data-theme="frost"]) .page-sheet.journal:not(.night) {
    --j-rule: rgba(34, 58, 82, .34);
    --j-star: rgba(42, 78, 110, .78);
    --j-running: rgba(28, 48, 68, .78);
    --j-dropcap: #2a557c;
  }

  .journal-head {
    flex: none;
    display: flex;
    align-items: center;
    margin-bottom: calc(var(--uf) * 20);
    color: var(--j-star);
  }

  .journal-rule {
    flex: 1;
    height: 1px;
    background: var(--j-rule);
    min-width: calc(var(--uf) * 16);
  }

  .journal-running {
    flex: 0 1 auto;
    max-width: 68%;
    padding: 0 calc(var(--uf) * 12);
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--uf) * 13);
    font-weight: 600;
    letter-spacing: .16em;
    text-transform: uppercase;
    color: var(--j-running);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .corner-star {
    flex: none;
    width: calc(var(--uf) * 18);
    height: calc(var(--uf) * 18);
    color: var(--j-star);
  }

  .corner-spacer {
    flex: none;
    width: calc(var(--uf) * 18);
    height: calc(var(--uf) * 18);
  }

  .page-sheet.journal .prose {
    padding: 0 calc(var(--uf) * 10) calc(var(--uf) * 12);
  }

  .journal-dropcap {
    float: left;
    font-family: var(--ls-font-book-title);
    font-size: calc(var(--bk-fs) * 3.05);
    font-weight: 400;
    line-height: .82;
    color: var(--j-dropcap);
    margin: calc(var(--uf) * 4) calc(var(--uf) * 10) calc(var(--uf) * 2) 0;
  }

  .journal-inline-rule {
    width: 24%;
    height: 1px;
    background: var(--j-rule);
    align-self: center;
  }

  .inline-star {
    width: calc(var(--uf) * 13);
    height: calc(var(--uf) * 13);
    margin: 0 calc(var(--uf) * 10);
    color: var(--j-star);
    flex: none;
  }

  .journal-foot {
    flex: none;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding-top: calc(var(--uf) * 8);
    color: var(--j-star);
  }

  .journal-folio-wrap {
    display: flex;
    align-items: center;
    justify-content: center;
  }

  .journal-folio-dash {
    width: calc(var(--uf) * 24);
    height: 1px;
    background: var(--j-rule);
  }

  .journal-folio-num {
    padding: 0 calc(var(--uf) * 10);
    font-family: var(--ls-font-book);
    font-size: calc(var(--uf) * 16.5);
    font-weight: 400;
    letter-spacing: .06em;
    color: var(--j-running);
  }
</style>
