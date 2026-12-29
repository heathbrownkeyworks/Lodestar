// Skyrim Book / Note markup parser & two-page spread paginator.
// Safely converts Skyrim's pseudo-HTML ([pagebreak], <p align=...>, <font face=... size=...>,
// <i>, <b>, <br>, illuminated <img src='img://.../X_letter.png'>) into clean structured blocks.

export function toRoman(num) {
  if (!Number.isFinite(num) || num <= 0) return '';
  const table = [
    [1000, 'M'], [900, 'CM'], [500, 'D'], [400, 'CD'],
    [100, 'C'], [90, 'XC'], [50, 'L'], [40, 'XL'],
    [10, 'X'], [9, 'IX'], [5, 'V'], [4, 'IV'], [1, 'I'],
  ];
  let n = Math.floor(num);
  let out = '';
  for (const [val, sym] of table) {
    while (n >= val) {
      out += sym;
      n -= val;
    }
  }
  return out;
}

function decodeEntities(str) {
  return str
    .replace(/&amp;/g, '&')
    .replace(/&lt;/g, '<')
    .replace(/&gt;/g, '>')
    .replace(/&quot;/g, '"')
    .replace(/&#39;|&apos;/g, "'")
    .replace(/&nbsp;/g, ' ');
}

function parseAttrs(raw) {
  const attrs = {};
  const re = /([a-zA-Z0-9_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)'|['"]([^'">\r\n]+)['"]|([^\s>]+))/g;
  let m;
  while ((m = re.exec(raw))) {
    attrs[m[1].toLowerCase()] = m[2] ?? m[3] ?? m[4] ?? m[5] ?? '';
  }
  return attrs;
}

export function normalizeImageKey(src) {
  if (!src) return '';
  let s = String(src).trim();
  if (/^img:\/\//i.test(s)) s = s.slice(6);
  s = s.replace(/\//g, '\\').toLowerCase().replace(/^\\+/, '');
  if (!s || s.includes('..') || s.includes(':')) return '';
  if (/illuminated_letters\\[a-z]_letter/i.test(s)) return '';
  if (/fancy_font\\[a-z]_/i.test(s)) return '';
  return s;
}

/**
 * Parses a single Skyrim book section (between [pagebreak] tags) into block objects:
 *   { kind: 'paragraph', align: 'left'|'center'|'right', heading: bool, handwritten: bool, dropcap: string|null, runs: [{ text, italic, bold, handwritten, br }] }
 *   { kind: 'divider' }
 */
function parseSection(sectionText, defaultHandwritten) {
  // Collapse double/multiple <br> tags (with optional whitespace/newlines between them) into true paragraph breaks,
  // and trim a single raw newline immediately following a single <br> so letters don't get triple blank gaps.
  const prepped = sectionText
    .replace(/(<br\s*\/?>\s*){2,}/gi, '\n\n')
    .replace(/<br\s*\/?>[ \t]*\n/gi, '<br>');

  const blocks = [];
  let align = 'left';
  let italic = false;
  let bold = false;
  let fontStack = [{ handwritten: defaultHandwritten, size: 20 }];

  let curRuns = [];
  let curDropcap = null;
  let curAlign = align;
  let curHeading = false;
  let curHandwritten = defaultHandwritten;

  const curFont = () => fontStack[fontStack.length - 1];

  const flushParagraph = () => {
    // Trim leading/trailing empty runs and stray boundary <br>s
    while (curRuns.length && (curRuns[0].br || !curRuns[0].text.trim())) curRuns.shift();
    while (curRuns.length && (curRuns[curRuns.length - 1].br || !curRuns[curRuns.length - 1].text.trim())) curRuns.pop();
    if (!curRuns.length && !curDropcap) return;

    const fullText = curRuns.map((r) => (r.br ? '\n' : r.text)).join('').trim();
    if (!curDropcap && /^[-*_~=]{3,}$/.test(fullText)) {
      blocks.push({ kind: 'divider' });
    } else {
      blocks.push({
        kind: 'paragraph',
        align: curAlign,
        heading: curHeading,
        handwritten: curHandwritten,
        dropcap: curDropcap,
        runs: curRuns,
      });
    }
    curRuns = [];
    curDropcap = null;
    curAlign = align;
    curHeading = curFont().size >= 24;
    curHandwritten = curFont().handwritten;
  };

  const pushText = (raw) => {
    const text = decodeEntities(raw);
    if (!text) return;
    // Split on double-newlines as paragraph breaks
    const parts = text.split(/\n{2,}/);
    for (let i = 0; i < parts.length; i++) {
      if (i > 0) flushParagraph();
      const lines = parts[i].split('\n');
      for (let j = 0; j < lines.length; j++) {
        if (j > 0 && (curRuns.length || curDropcap)) {
          const prev = curRuns[curRuns.length - 1];
          if (!prev || !prev.br) {
            curRuns.push({ br: true, text: '' });
          }
        }
        const segment = lines[j];
        if (!segment || !segment.trim()) continue;
        if (!curRuns.length && !curDropcap) {
          curAlign = align;
          curHeading = curFont().size >= 24;
          curHandwritten = curFont().handwritten;
        }
        curRuns.push({
          text: segment,
          italic,
          bold,
          handwritten: curFont().handwritten,
        });
      }
    }
  };

  const tagRe = /<(\/?)([a-zA-Z0-9]+)([^>]*)>/g;
  let lastIdx = 0;
  let m;
  while ((m = tagRe.exec(prepped))) {
    if (m.index > lastIdx) {
      pushText(prepped.slice(lastIdx, m.index));
    }
    lastIdx = tagRe.lastIndex;

    const closing = m[1] === '/';
    const tag = m[2].toLowerCase();
    const attrs = closing ? {} : parseAttrs(m[3]);

    if (tag === 'p') {
      flushParagraph();
      if (!closing) {
        const a = (attrs.align || 'left').toLowerCase();
        align = a === 'center' || a === 'right' ? a : 'left';
        curAlign = align;
      } else {
        align = 'left';
        curAlign = 'left';
      }
    } else if (tag === 'br') {
      if (curRuns.length || curDropcap) {
        curRuns.push({ br: true, text: '' });
      }
    } else if (tag === 'i' || tag === 'em') {
      italic = !closing;
    } else if (tag === 'b' || tag === 'strong') {
      bold = !closing;
    } else if (tag === 'font') {
      if (!closing) {
        const prev = curFont();
        const face = (attrs.face || '').toLowerCase();
        const handwritten = face
          ? face.includes('handwritten') || face.includes('script')
          : prev.handwritten;
        const size = attrs.size ? Number.parseInt(attrs.size, 10) || prev.size : prev.size;
        fontStack.push({ handwritten, size });
        if (!curRuns.length && !curDropcap) {
          curHeading = size >= 24;
          curHandwritten = handwritten;
        }
      } else if (fontStack.length > 1) {
        fontStack.pop();
      }
    } else if (tag === 'img' && !closing) {
      const src = attrs.src || '';
      const slashSrc = src.replace(/\\/g, '/');
      const letterMatch = slashSrc.match(/(?:illuminated_letters\/([a-z])_letter|fancy_font\/([a-z])_)/i);
      if (letterMatch) {
        if (curRuns.length) flushParagraph();
        curDropcap = (letterMatch[1] || letterMatch[2]).toUpperCase();
        curAlign = 'left';
        curHeading = false;
        curHandwritten = curFont().handwritten;
      } else {
        const key = normalizeImageKey(src);
        if (key) {
          flushParagraph();
          const width = attrs.width ? Math.max(0, Number.parseInt(attrs.width, 10) || 0) : 0;
          const height = attrs.height ? Math.max(0, Number.parseInt(attrs.height, 10) || 0) : 0;
          blocks.push({
            kind: 'image',
            key,
            width,
            height,
            align,
          });
        }
      }
    }
  }
  if (lastIdx < prepped.length) {
    pushText(prepped.slice(lastIdx));
  }
  flushParagraph();

  return blocks;
}

function blockWeight(block, charsPerLine, maxLines, images) {
  if (block.kind === 'divider') return 1.8;
  if (block.kind === 'image') {
    const h = block.height || images?.[block.key]?.height || 360;
    return Math.min(maxLines * 0.95, Math.max(2.6, (h / 440) * maxLines));
  }
  let lines = 0;
  let lineChars = block.dropcap ? 6 : 0;
  for (const run of block.runs) {
    if (run.br) {
      lines += Math.max(1, Math.ceil(lineChars / charsPerLine));
      lineChars = 0;
    } else {
      lineChars += run.text.length;
    }
  }
  if (lineChars > 0 || block.dropcap) {
    lines += Math.max(1, Math.ceil(lineChars / charsPerLine));
  }
  if (block.dropcap) lines = Math.max(lines, 3.4);
  if (block.heading) lines = lines * 1.45 + 0.9;
  return lines + 0.85; // paragraph spacing
}

function splitParagraph(block, maxChars) {
  // Splits an overly long paragraph cleanly at word boundaries so it never overflows a page.
  const fullRuns = block.runs;
  const firstRuns = [];
  const restRuns = [];
  let count = block.dropcap ? 36 : 0;
  let splitDone = false;

  for (const run of fullRuns) {
    if (splitDone) {
      restRuns.push(run);
      continue;
    }
    if (run.br) {
      if (count > maxChars * 0.6) {
        splitDone = true;
      } else {
        firstRuns.push(run);
        count += 24;
      }
      continue;
    }
    if (count + run.text.length <= maxChars) {
      firstRuns.push(run);
      count += run.text.length;
    } else {
      const remain = Math.max(24, maxChars - count);
      let cut = run.text.lastIndexOf(' ', remain);
      if (cut < 12) cut = Math.min(remain, run.text.length);
      const head = run.text.slice(0, cut).trimEnd();
      const tail = run.text.slice(cut).trimStart();
      if (head) firstRuns.push({ ...run, text: head });
      if (tail) restRuns.push({ ...run, text: tail });
      splitDone = true;
    }
  }

  return [
    { ...block, runs: firstRuns },
    restRuns.length ? { ...block, dropcap: null, runs: restRuns } : null,
  ];
}

/**
 * Parses full Skyrim book text into paginated pages ready for 2-page spreads (book or journal) or a single-scroll note.
 * @param {string} rawText
 * @param {{ kind?: 'book'|'journal'|'note', isNote?: boolean, title?: string, textSize?: 'sm'|'md'|'lg' }} opts
 */
export function parseBookContent(rawText, opts = {}) {
  const kind = opts.kind ?? (opts.isNote ? 'note' : 'book');
  const isNote = kind === 'note';
  const isJournal = kind === 'journal';
  const textSize = opts.textSize ?? 'md';
  const normalized = (rawText || '').replace(/\r\n?/g, '\n').trim();

  if (!normalized) {
    return { pages: [{ number: 1, blocks: [] }], noteBlocks: [] };
  }

  const rawSections = normalized.split(/\[pagebreak\]/gi);
  const parsedSections = rawSections.map((sec) => parseSection(sec, isNote));

  // Auto-promote the opening prose letter on bound books (and printed journals) if no explicit drop-cap exists.
  // Skip handwritten journal entries so personal diary entries keep natural quill flow.
  if (!isNote) {
    const hasExplicitDropcap = parsedSections.some((sec) => sec.some((b) => b.dropcap));
    if (!hasExplicitDropcap) {
      outer: for (const sec of parsedSections) {
        for (const block of sec) {
          if (
            block.kind === 'paragraph' &&
            !block.heading &&
            block.align === 'left' &&
            !(isJournal && block.handwritten) &&
            block.runs.length
          ) {
            const firstRun = block.runs.find((r) => !r.br && r.text.trim().length > 0);
            if (firstRun) {
              const trimmed = firstRun.text.trimStart();
              const ch = trimmed[0];
              if (ch && /[A-Z]/.test(ch) && trimmed.length >= 20) {
                block.dropcap = ch;
                firstRun.text = trimmed.slice(1);
                break outer;
              }
            }
          }
        }
      }
    }
  }

  if (isNote) {
    const noteBlocks = [];
    parsedSections.forEach((sec, idx) => {
      if (idx > 0 && sec.length) noteBlocks.push({ kind: 'divider' });
      noteBlocks.push(...sec);
    });
    return { pages: [{ number: 1, blocks: noteBlocks }], noteBlocks };
  }

  // Capacity calibrated to open-tome (book-*.png) vs clean open-journal (journal-folio.png) page boxes.
  const metricTable = isJournal
    ? {
        sm: { charsPerLine: 47, maxLines: 22.0 },
        md: { charsPerLine: 41, maxLines: 19.0 },
        lg: { charsPerLine: 35, maxLines: 15.5 },
      }
    : {
        sm: { charsPerLine: 44, maxLines: 20.5 },
        md: { charsPerLine: 39, maxLines: 17.5 },
        lg: { charsPerLine: 33, maxLines: 14.5 },
      };
  const metrics = metricTable[textSize] ?? metricTable.md;

  const pages = [];
  for (let sIdx = 0; sIdx < parsedSections.length; sIdx++) {
    const queue = [...parsedSections[sIdx]];
    if (!queue.length && sIdx > 0) continue;

    let current = [];
    let usedLines = 0;
    const isTitlePage = !isJournal && pages.length === 0 && opts.title;
    const pageCapacity = () => (pages.length === 0 && isTitlePage ? metrics.maxLines - 2.6 : metrics.maxLines);

    while (queue.length) {
      const block = queue.shift();
      const cap = pageCapacity();
      const weight = blockWeight(block, metrics.charsPerLine, metrics.maxLines, opts.images);

      if (usedLines + weight <= cap || (!current.length && (block.kind !== 'paragraph' || weight <= cap * 1.12))) {
        current.push(block);
        usedLines += weight;
      } else if (!current.length && block.kind === 'paragraph') {
        const [head, tail] = splitParagraph(block, Math.floor((cap - 1.2) * metrics.charsPerLine));
        current.push(head);
        pages.push({ number: pages.length + 1, blocks: current });
        current = [];
        usedLines = 0;
        if (tail) queue.unshift(tail);
      } else {
        if (block.kind === 'paragraph' && cap - usedLines >= 4.2) {
          const [head, tail] = splitParagraph(block, Math.floor((cap - usedLines - 0.8) * metrics.charsPerLine));
          if (head.runs.length) {
            current.push(head);
            pages.push({ number: pages.length + 1, blocks: current });
            current = [];
            usedLines = 0;
            if (tail) queue.unshift(tail);
            continue;
          }
        }
        pages.push({ number: pages.length + 1, blocks: current });
        current = [block];
        usedLines = weight;
      }
    }

    if (current.length || pages.length === 0) {
      pages.push({ number: pages.length + 1, blocks: current });
    }
  }

  return { pages, noteBlocks: [] };
}
