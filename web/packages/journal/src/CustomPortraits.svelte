<script>
  // Custom Portraits screen (opened from Lodestar Settings -> HUD -> Custom Portraits).
  // Lets the player pick themselves or any party follower, browse image files on their computer inside a
  // fully themed Lodestar browser, frame the crop with live square + circular HUD previews, and import it.
  // Imported portraits become locked (custom) until replaced here or unlocked via Retake.
  import { onMount, onDestroy, tick } from 'svelte';
  import { keyLabel, listWindow } from '@lodestar/ui';
  import Panel from '@lodestar/ui/Panel.svelte';
  import Button from '@lodestar/ui/Button.svelte';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Portrait from '@lodestar/ui/Portrait.svelte';
  import Slider from '@lodestar/ui/Slider.svelte';
  import Tag from '@lodestar/ui/Tag.svelte';
  import Rule from '@lodestar/ui/Rule.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';
  import Spinner from '@lodestar/ui/Spinner.svelte';
  import Empty from '@lodestar/ui/Empty.svelte';
  import TextEntry from '@lodestar/ui/TextEntry.svelte';
  import { portraitUrl } from '@lodestar/ui/paths';

  let { portraits = [], followersEnabled = true, send, close, hint, keys } = $props();

  const DRIVES = '::drives::';
  const THUMB_BATCH = 36;

  // Selection & navigation state.
  let zone = $state('characters'); // 'characters' | 'files'
  let charAt = $state(0);
  let fileAt = $state(0);

  // Filesystem browser state.
  let places = $state.raw([]);
  let currentPath = $state('');
  let parentPath = $state('');
  let isDrives = $state(false);
  let crumbs = $state.raw([]);
  let entries = $state.raw([]);
  let listLoading = $state(true);
  let listError = $state('');
  let sortMode = $state('name'); // 'name' | 'newest'
  let filterText = $state('');
  let editingPath = $state(false);
  let pathDraft = $state('');

  // Thumbnail & active image preview state.
  let thumbs = $state({}); // path -> { ok, src, width, height }
  let selectedPath = $state('');
  let preview = $state(null); // { path, loading, ok, src, width, height, error }

  // Framing controls (matches ComputeCustomCrop in CustomImport.cpp).
  let zoom = $state(1.0);
  let offsetX = $state(0.0);
  let offsetY = $state(0.0);
  let dragging = $state(false);
  let dragOrigin = null;

  // Async operation & notice state.
  let importing = $state(false);
  let retaking = $state(false);
  let notice = $state(null); // { tone: 'gain' | 'ice' | 'loss', text: string }

  // Request sequence counters for stale-response filtering.
  let listReq = 0;
  let thumbReq = 0;
  let previewReq = 0;
  let requestedThumbs = new Set();

  // Scroll containers & scrollbar windows.
  let charList = $state();
  let charScroll = $state(null);
  let browserList = $state();
  let browserScroll = $state(null);
  let pathInput = $state();
  let filterInput = $state();

  const within = (n, low, high) => Math.max(low, Math.min(high, n));

  const selectedChar = $derived(portraits[Math.min(charAt, Math.max(0, portraits.length - 1))] ?? null);

  const filteredEntries = $derived.by(() => {
    const q = filterText.trim().toLowerCase();
    if (!q) return entries;
    return entries.filter((e) => e.name.toLowerCase().includes(q));
  });

  const folderEntries = $derived(filteredEntries.filter((e) => e.kind === 'dir' || e.kind === 'drive'));
  const imageEntries = $derived(filteredEntries.filter((e) => e.kind === 'image'));

  const activePlaceId = $derived.by(() => {
    const cur = currentPath.toLowerCase();
    const match = places.find((p) => p.path.toLowerCase() === cur);
    return match?.id ?? '';
  });

  const canImport = $derived(
    !!selectedChar &&
      !!selectedPath &&
      !importing &&
      ((preview?.path === selectedPath && preview.ok) || !!thumbs[selectedPath]?.ok || (preview?.path === selectedPath && preview.loading)),
  );

  // Computes CSS percentage positioning matching C++ ComputeCustomCrop(width, height, { zoom, offsetX, offsetY }).
  const cropSidePx = $derived.by(() => {
    if (!preview?.ok || !preview.width || !preview.height) return 0;
    const baseSide = Math.min(preview.width, preview.height);
    return Math.max(1, Math.min(baseSide, Math.round(baseSide / zoom)));
  });

  const lowRes = $derived(cropSidePx > 0 && cropSidePx < 256);

  const cropStyle = $derived.by(() => {
    if (!preview?.ok || !preview.width || !preview.height) return null;
    const w = preview.width;
    const h = preview.height;
    const side = cropSidePx || 1;
    const maxPanX = w - side;
    const maxPanY = h - side;
    const leftPx = Math.round(maxPanX * ((offsetX + 1) * 0.5));
    const topPx = Math.round(maxPanY * ((offsetY + 1) * 0.5));
    const widthPct = (w / side) * 100;
    const heightPct = (h / side) * 100;
    const leftPct = -(leftPx / side) * 100;
    const topPct = -(topPx / side) * 100;
    return {
      width: `${widthPct.toFixed(3)}%`,
      height: `${heightPct.toFixed(3)}%`,
      left: `${leftPct.toFixed(3)}%`,
      top: `${topPct.toFixed(3)}%`,
    };
  });

  function formatBytes(bytes) {
    if (!bytes || bytes < 1024) return `${bytes || 0} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
  }

  function charRole(p) {
    if (p.player) return 'Player';
    return p.nearby ? 'Follower' : 'Follower — away';
  }

  function charStatus(p) {
    if (p.custom && p.locked) return 'Custom portrait — locked until replaced or retaken';
    if (p.locked) return 'Locked — kept across appearance changes';
    if (p.pending) return 'Queued for automatic capture';
    if (!p.player && !followersEnabled) return 'Follower frame is hidden in HUD settings';
    return 'Automatic in-game portrait';
  }

  function browse(targetPath, nextSort = sortMode) {
    const req = ++listReq;
    sortMode = nextSort;
    editingPath = false;
    filterText = '';
    listLoading = true;
    listError = '';
    fileAt = 0;
    requestedThumbs = new Set();
    if (browserList) browserList.scrollTop = 0;
    send(`cp|list|${JSON.stringify({ req, path: targetPath, sort: nextSort })}`);
  }

  function requestMissingThumbs(list) {
    const needed = [];
    for (const item of list) {
      if (item.kind !== 'image') continue;
      if (thumbs[item.path] || requestedThumbs.has(item.path)) continue;
      needed.push(item.path);
      requestedThumbs.add(item.path);
      if (needed.length >= THUMB_BATCH) break;
    }
    if (!needed.length) return;
    const req = ++thumbReq;
    send(`cp|thumbs|${JSON.stringify({ req, paths: needed })}`);
  }

  function selectImage(entry) {
    if (!entry || entry.kind !== 'image') return;
    notice = null;
    if (selectedPath === entry.path && preview?.path === entry.path && (preview.ok || preview.loading)) {
      return;
    }
    selectedPath = entry.path;
    zoom = 1.0;
    offsetX = 0.0;
    offsetY = 0.0;
    const req = ++previewReq;
    const cachedThumb = thumbs[entry.path];
    const hasThumb = !!(cachedThumb?.ok && cachedThumb.src);
    if (hasThumb && cachedThumb.height > cachedThumb.width * 1.15) {
      offsetY = -0.45;
    }
    preview = {
      path: entry.path,
      loading: !hasThumb,
      ok: hasThumb,
      src: hasThumb ? cachedThumb.src : '',
      width: cachedThumb?.width ?? 0,
      height: cachedThumb?.height ?? 0,
      error: '',
    };
    send(`cp|preview|${JSON.stringify({ req, path: entry.path })}`);
  }

  function openEntry(entry) {
    if (!entry) return;
    if (entry.kind === 'dir' || entry.kind === 'drive') {
      browse(entry.path);
    } else if (entry.kind === 'image') {
      selectImage(entry);
    }
  }

  function goUp() {
    if (isDrives || !parentPath) return;
    browse(parentPath);
  }

  function toggleSort() {
    const next = sortMode === 'name' ? 'newest' : 'name';
    browse(currentPath || DRIVES, next);
  }

  function startPathEdit() {
    editingPath = true;
    pathDraft = isDrives ? '' : currentPath;
    tick().then(() => pathInput?.focus?.());
  }

  function submitPathEdit() {
    const target = pathDraft.trim();
    editingPath = false;
    browse(target || DRIVES);
  }

  function cancelPathEdit() {
    editingPath = false;
  }

  function resetCrop() {
    zoom = 1.0;
    offsetX = 0.0;
    offsetY = preview?.ok && preview.height > preview.width * 1.15 ? -0.45 : 0.0;
  }

  function doImport() {
    if (!canImport || !selectedChar) return;
    importing = true;
    notice = null;
    send(
      `cp|import|${JSON.stringify({
        form: selectedChar.form,
        path: selectedPath,
        zoom: +zoom.toFixed(3),
        offsetX: +offsetX.toFixed(4),
        offsetY: +offsetY.toFixed(4),
      })}`,
    );
  }

  function doRetake() {
    if (!selectedChar || importing || retaking) return;
    retaking = true;
    notice = null;
    send(`unlockRetake|${JSON.stringify({ form: selectedChar.form })}`);
  }

  // Interactive drag-to-pan on the square framing preview.
  function startDrag(event) {
    if (!preview?.ok || importing) return;
    event.preventDefault();
    dragging = true;
    dragOrigin = {
      x: event.clientX,
      y: event.clientY,
      ox: offsetX,
      oy: offsetY,
      box: event.currentTarget.getBoundingClientRect().width || 120,
    };
    window.addEventListener('mousemove', onDrag);
    window.addEventListener('mouseup', endDrag);
  }

  function onDrag(event) {
    if (!dragging || !dragOrigin || !preview?.ok) return;
    const w = preview.width;
    const h = preview.height;
    const baseSide = Math.min(w, h);
    const side = Math.max(1, Math.min(baseSide, Math.round(baseSide / zoom)));
    const maxPanX = w - side;
    const maxPanY = h - side;
    const dx = event.clientX - dragOrigin.x;
    const dy = event.clientY - dragOrigin.y;
    if (maxPanX > 0) {
      const scale = (side / dragOrigin.box) * 2.0 / maxPanX;
      offsetX = within(dragOrigin.ox - dx * scale, -1, 1);
    }
    if (maxPanY > 0) {
      const scale = (side / dragOrigin.box) * 2.0 / maxPanY;
      offsetY = within(dragOrigin.oy - dy * scale, -1, 1);
    }
  }

  function endDrag() {
    dragging = false;
    dragOrigin = null;
    window.removeEventListener('mousemove', onDrag);
    window.removeEventListener('mouseup', endDrag);
  }

  function measure() {
    charScroll = listWindow(charList);
    browserScroll = listWindow(browserList);
  }

  function wheelChars(event) {
    if (!charList) return;
    charList.scrollTop += Math.sign(event.deltaY) * (charList.clientHeight / 3);
    charScroll = listWindow(charList);
  }

  function seekChars(top) {
    if (!charList) return;
    charList.scrollTop = top * charList.scrollHeight;
    charScroll = listWindow(charList);
  }

  function wheelBrowser(event) {
    if (!browserList) return;
    browserList.scrollTop += Math.sign(event.deltaY) * (browserList.clientHeight / 3);
    browserScroll = listWindow(browserList);
    maybeLoadMoreThumbs();
  }

  function seekBrowser(top) {
    if (!browserList) return;
    browserList.scrollTop = top * browserList.scrollHeight;
    browserScroll = listWindow(browserList);
    maybeLoadMoreThumbs();
  }

  function maybeLoadMoreThumbs() {
    if (!browserList || !imageEntries.length) return;
    if (browserList.scrollTop + browserList.clientHeight >= browserList.scrollHeight - 240) {
      requestMissingThumbs(imageEntries);
    }
  }

  function revealFile(index) {
    const el = browserList?.querySelector(`[data-entry="${index}"]`);
    if (!el || !browserList) return;
    const frame = browserList.getBoundingClientRect();
    const box = el.getBoundingClientRect();
    if (box.top < frame.top) browserList.scrollTop -= frame.top - box.top + 8;
    else if (box.bottom > frame.bottom) browserList.scrollTop += box.bottom - frame.bottom + 8;
    browserScroll = listWindow(browserList);
    maybeLoadMoreThumbs();
  }

  function gridColumns() {
    const grid = browserList?.querySelector('.images');
    if (!grid || grid.children.length < 2) return 1;
    const firstTop = grid.children[0].getBoundingClientRect().top;
    let cols = 1;
    while (cols < grid.children.length && Math.abs(grid.children[cols].getBoundingClientRect().top - firstTop) < 4) {
      cols += 1;
    }
    return Math.max(1, cols);
  }

  // Handles plugin messages routed from LodestarSettings.update(message).
  export function update(cp) {
    if (!cp || typeof cp !== 'object') return;
    if (cp.kind === 'places') {
      places = Array.isArray(cp.places) ? cp.places : [];
      browse(cp.startPath || places[0]?.path || DRIVES);
    } else if (cp.kind === 'list') {
      if (cp.req && cp.req !== listReq) return;
      currentPath = cp.path ?? '';
      parentPath = cp.parent ?? '';
      isDrives = !!cp.isDrives;
      crumbs = Array.isArray(cp.crumbs) ? cp.crumbs : [];
      entries = Array.isArray(cp.entries) ? cp.entries : [];
      listError = cp.error ?? '';
      listLoading = false;
      fileAt = 0;
      const imgs = entries.filter((e) => e.kind === 'image');
      requestMissingThumbs(imgs);
      // Auto-select when a folder has a single image (e.g. a dedicated portrait folder) so Import is immediately ready.
      if (imgs.length === 1) {
        selectImage(imgs[0]);
      } else if (selectedPath && !imgs.some((e) => e.path === selectedPath)) {
        selectedPath = '';
        preview = null;
      }
      tick().then(measure);
    } else if (cp.kind === 'thumb') {
      if (cp.req && cp.req !== thumbReq) return;
      if (cp.path) {
        const nextThumb = { ok: !!cp.ok, src: cp.src ?? '', width: cp.width ?? 0, height: cp.height ?? 0 };
        thumbs = { ...thumbs, [cp.path]: nextThumb };
        // If this thumbnail belongs to the currently selected image while its 512px preview is still loading, show it right away.
        if (cp.path === selectedPath && nextThumb.ok && preview?.path === cp.path && !preview.ok) {
          preview = { ...preview, loading: false, ok: true, src: nextThumb.src, width: nextThumb.width, height: nextThumb.height };
          if (nextThumb.height > nextThumb.width * 1.15) {
            offsetY = -0.45;
          }
        }
      }
    } else if (cp.kind === 'preview') {
      if (cp.req && cp.req !== previewReq) return;
      if (cp.path === selectedPath) {
        const w = cp.width ?? 0;
        const h = cp.height ?? 0;
        preview = {
          path: cp.path,
          loading: false,
          ok: !!cp.ok,
          src: cp.src ?? '',
          width: w,
          height: h,
          error: cp.error ?? '',
        };
        if (cp.ok && h > w * 1.15) {
          offsetY = -0.45;
        }
      }
    } else if (cp.kind === 'imported') {
      importing = false;
      if (cp.ok) {
        const who = portraits.find((p) => p.form === cp.form)?.name ?? selectedChar?.name ?? 'Character';
        notice = { tone: 'gain', text: `Imported custom portrait for ${who}. Portrait is now locked.` };
      } else {
        notice = { tone: 'loss', text: cp.error || 'Could not import portrait image.' };
      }
    } else if (cp.kind === 'retaken') {
      retaking = false;
      const who = portraits.find((p) => p.form === cp.form)?.name ?? selectedChar?.name ?? 'Character';
      if (cp.ok !== false) {
        notice = { tone: 'ice', text: `${who}'s portrait unlocked and queued for retake.` };
      } else {
        notice = { tone: 'loss', text: `Could not retake portrait for ${who}.` };
      }
    }
  }

  export function locked() {
    return importing || retaking || editingPath || document.activeElement === filterInput;
  }

  export function key(event) {
    const inFilter = document.activeElement === filterInput;
    if (editingPath) {
      if (event.code === 'Escape') {
        cancelPathEdit();
        return true;
      }
      if (event.code === 'Enter' || event.code === 'NumpadEnter') {
        submitPathEdit();
        return true;
      }
      return true;
    }
    if (inFilter) {
      if (event.code === 'Escape' || event.code === 'Enter' || event.code === 'NumpadEnter') {
        filterInput.blur();
        return true;
      }
      return true;
    }
    if (event.code === 'Backspace' && !event.repeat && zone === 'files') {
      goUp();
      return true;
    }
    if (event.code === 'KeyL' && !event.repeat) {
      startPathEdit();
      return true;
    }
    if (event.code === 'KeyF' && !event.repeat) {
      filterInput?.focus();
      return true;
    }
    return false;
  }

  export function action(what, event) {
    const back = (what === 'cancel' || what === 'back') && !event.repeat;
    if (editingPath) {
      if (back) cancelPathEdit();
      else if (what === 'accept' && !event.repeat) submitPathEdit();
      return true;
    }
    if (document.activeElement === filterInput) {
      if (back || (what === 'accept' && !event.repeat)) filterInput.blur();
      return true;
    }
    if (back) {
      close?.();
      return true;
    }
    if (what === 'secondary' && !event.repeat && selectedChar) {
      doRetake();
      return true;
    }
    if (what === 'tertiary' && !event.repeat && canImport) {
      doImport();
      return true;
    }

    const by = what === 'up' ? -1 : what === 'down' ? 1 : 0;
    if (zone === 'characters') {
      if (by && portraits.length) {
        charAt = (charAt + by + portraits.length) % portraits.length;
        notice = null;
      } else if ((what === 'right' || what === 'accept') && !event.repeat && filteredEntries.length) {
        zone = 'files';
        revealFile(fileAt);
      }
      return true;
    }

    if (zone === 'files') {
      const total = filteredEntries.length;
      if (!total) {
        if (what === 'left' && !event.repeat) zone = 'characters';
        return true;
      }
      const foldersCount = folderEntries.length;
      const cols = gridColumns();
      if (what === 'up') {
        if (fileAt >= foldersCount && fileAt - foldersCount >= cols) fileAt -= cols;
        else if (fileAt > 0) fileAt -= 1;
        revealFile(fileAt);
      } else if (what === 'down') {
        if (fileAt >= foldersCount && fileAt + cols < total) fileAt += cols;
        else if (fileAt + 1 < total) fileAt += 1;
        revealFile(fileAt);
      } else if (what === 'left' && !event.repeat) {
        if (fileAt < foldersCount || (fileAt - foldersCount) % cols === 0) zone = 'characters';
        else {
          fileAt -= 1;
          revealFile(fileAt);
        }
      } else if (what === 'right' && !event.repeat) {
        if (fileAt + 1 < total) {
          fileAt += 1;
          revealFile(fileAt);
        }
      } else if (what === 'accept' && !event.repeat) {
        openEntry(filteredEntries[fileAt]);
      }
      return true;
    }
    return true;
  }

  $effect(() => {
    if (portraits.length && charAt >= portraits.length) charAt = portraits.length - 1;
    else if (!portraits.length) charAt = 0;
  });

  $effect(() => {
    if (filteredEntries.length && fileAt >= filteredEntries.length) fileAt = filteredEntries.length - 1;
    else if (!filteredEntries.length) fileAt = 0;
  });

  $effect(() => {
    void portraits.length;
    void filteredEntries.length;
    const raf = requestAnimationFrame(measure);
    return () => cancelAnimationFrame(raf);
  });

  $effect(() => {
    if (editingPath) {
      hint([
        { action: 'accept', text: 'Go to folder' },
        { action: 'cancel', text: 'Cancel' },
      ]);
      return;
    }
    const items = [];
    if (zone === 'characters') {
      items.push({ action: 'accept', text: 'Browse images' });
    } else {
      const entry = filteredEntries[fileAt];
      items.push({ action: 'accept', text: entry?.kind === 'image' ? 'Preview' : 'Open' });
    }
    if (canImport) items.push({ action: 'tertiary', text: 'Import' });
    if (selectedChar) items.push({ action: 'secondary', text: selectedChar.locked ? 'Retake (Unlock)' : 'Retake' });
    items.push({ caption: keyLabel('KeyL'), text: 'Path' });
    items.push({ action: 'cancel', text: 'Back to HUD' });
    hint(items);
  });

  onMount(() => {
    send('cp|places');
    const watch = window.ResizeObserver ? new ResizeObserver(measure) : null;
    if (watch && charList) watch.observe(charList);
    if (watch && browserList) watch.observe(browserList);
    window.addEventListener('resize', measure);
    return () => {
      watch?.disconnect();
      window.removeEventListener('resize', measure);
    };
  });

  onDestroy(() => {
    endDrag();
    send('cp|cancel');
  });
</script>

<div class="custom-portraits">
  <!-- Left Panel: Party Characters, Live Crop Preview (Square + Circle), Import & Retake -->
  <div class="rail">
    <Panel art="person" kicker="Custom Portraits" title="Characters" flush>
      {#snippet aside()}
        <Button label="Back" icon="left" kind="ghost" onpick={close} />
      {/snippet}

      <div class="char-window" class:above={charScroll && charScroll.top > 0.001} class:below={charScroll && charScroll.top + charScroll.size < 0.999}>
        <div class="char-list" bind:this={charList} onwheel={wheelChars}>
          {#if portraits.length}
            {#each portraits as p, i (p.form)}
              {@const active = i === charAt}
              {@const lit = zone === 'characters' && active}
              <button
                class="char-row"
                class:selected={lit}
                class:kept={active && zone !== 'characters'}
                onclick={() => {
                  charAt = i;
                  zone = 'characters';
                  notice = null;
                }}
              >
                <span class="light"><span class="bar"></span></span>
                <span class="char-thumb" class:locked={p.locked} class:pending={p.pending}>
                  <Portrait src={portraitUrl(p.file ?? '')} grey={!p.player && !p.nearby} square />
                </span>
                <span class="char-info">
                  <span class="char-name">{p.name}</span>
                  <span class="char-sub">{charRole(p)}</span>
                </span>
                <span class="char-badge">
                  {#if p.custom && p.locked}
                    <Tag label="Custom" icon="lock" tone="plain" />
                  {:else if p.locked}
                    <Tag label="Locked" icon="lock" tone="plain" />
                  {:else if p.pending}
                    <Tag label="Queued" tone="ice" />
                  {:else}
                    <span class="auto-label">Auto</span>
                  {/if}
                </span>
              </button>
            {/each}
          {:else}
            <div class="char-empty">
              <Empty icon="person" title="No characters" note="Load a game to replace your player or follower portraits." />
            </div>
          {/if}
        </div>
        {#if charScroll}<Scrollbar top={charScroll.top} size={charScroll.size} onseek={seekChars} />{/if}
      </div>

      {#if selectedChar}
        <div class="dock">
          <Rule mark />
          <div class="dock-head">
            <div class="dock-who">
              <span class="dock-name">{selectedChar.name}</span>
              <span class="dock-status">{charStatus(selectedChar)}</span>
            </div>
            {#if preview?.ok && preview.path === selectedPath}
              <span class="dock-dims">{preview.width}×{preview.height}</span>
            {/if}
          </div>

          <div class="preview-band">
            <!-- Square HUD Preview (interactive drag-to-pan when an image is selected) -->
            <div class="preview-slot">
              <!-- svelte-ignore a11y_no_static_element_interactions -->
              <div
                class="crop-box"
                class:interactive={preview?.ok && preview.path === selectedPath}
                class:dragging
                onmousedown={startDrag}
                title={preview?.ok ? 'Drag to reposition framing' : undefined}
              >
                {#if preview?.path === selectedPath && preview.loading}
                  <div class="preview-busy"><Spinner /></div>
                {:else if preview?.path === selectedPath && preview.ok && cropStyle}
                  <img
                    class="crop-img"
                    src={preview.src}
                    alt=""
                    draggable="false"
                    style:width={cropStyle.width}
                    style:height={cropStyle.height}
                    style:left={cropStyle.left}
                    style:top={cropStyle.top}
                  />
                {:else}
                  <Portrait src={portraitUrl(selectedChar.file ?? '')} grey={!selectedChar.player && !selectedChar.nearby} square />
                {/if}
              </div>
              <span class="preview-caption">{preview?.ok && preview.path === selectedPath ? 'Square · Drag' : 'Current'}</span>
            </div>

            <!-- Circular Frost Aperture Preview -->
            <div class="preview-slot circle-slot">
              <div class="circle-box">
                {#if preview?.path === selectedPath && preview.ok && cropStyle}
                  <img
                    class="crop-img"
                    src={preview.src}
                    alt=""
                    draggable="false"
                    style:width={cropStyle.width}
                    style:height={cropStyle.height}
                    style:left={cropStyle.left}
                    style:top={cropStyle.top}
                  />
                {:else}
                  <Portrait src={portraitUrl(selectedChar.file ?? '')} grey={!selectedChar.player && !selectedChar.nearby} />
                {/if}
              </div>
              <span class="preview-caption">Aperture</span>
            </div>

            <!-- Framing Zoom & Reset -->
            <div class="crop-controls">
              {#if preview?.path === selectedPath && preview.ok}
                <div class="zoom-row">
                  <span class="zoom-label">Zoom</span>
                  <span class="zoom-val">{Math.round(zoom * 100)}%</span>
                </div>
                <Slider value={zoom} min={1} max={3} step={0.05} label="Zoom" onchange={(v) => (zoom = v)} />
                <div class="crop-foot">
                  <button class="reset-link" onclick={resetCrop}>Reset framing</button>
                  <span class="crop-res" class:warn={lowRes}>
                    {#if lowRes}
                      <Icon name="warning" size={13} />
                      <span>{cropSidePx}px · 512+ best</span>
                    {:else}
                      <span>{cropSidePx}px → 512px</span>
                    {/if}
                  </span>
                </div>
              {:else if preview?.path === selectedPath && !preview.loading && !preview.ok}
                <div class="preview-error">{preview.error || 'Could not load image.'}</div>
              {:else}
                <div class="preview-tip">Choose an image to preview &amp; import. Best at 512×512 (1:1); non-square images can be zoomed and dragged.</div>
              {/if}
            </div>
          </div>

          <div class="dock-actions">
            <Button
              label={importing ? 'Importing…' : selectedPath ? 'Import Portrait' : 'Select an Image'}
              icon={selectedPath ? 'check' : 'image'}
              kind="action"
              disabled={!canImport || importing}
              onpick={doImport}
            />
            <span class="action-gap">
              <Button
                label="Retake"
                icon={selectedChar.locked ? 'unlock' : 'refresh'}
                kind="ghost"
                disabled={importing || retaking}
                onpick={doRetake}
              />
            </span>
          </div>

          {#if notice}
            <div class="notice {notice.tone}">{notice.text}</div>
          {/if}
        </div>
      {/if}
    </Panel>
  </div>

  <!-- Right Panel: Themed File Browser -->
  <div class="browser">
    <Panel art="display" kicker="Browse Computer" title="Select Portrait Image" flush>
      {#snippet aside()}
        <div class="browser-aside">
          <span class="counts">
            {#if isDrives}
              {folderEntries.length} {folderEntries.length === 1 ? 'drive' : 'drives'}
            {:else}
              {imageEntries.length} {imageEntries.length === 1 ? 'image' : 'images'}{#if folderEntries.length} · {folderEntries.length} {folderEntries.length === 1 ? 'folder' : 'folders'}{/if}
            {/if}
          </span>
          <button class="sort-btn" onclick={toggleSort} title="Toggle sort order">
            <Icon name="sort" size={16} />
            <span>{sortMode === 'newest' ? 'Newest' : 'Name'}</span>
          </button>
        </div>
      {/snippet}

      <!-- Quick Places Strip -->
      <div class="places">
        {#each places as place (place.id)}
          <button
            class="place-chip"
            class:active={place.id === activePlaceId}
            onclick={() => browse(place.path)}
          >
            <Icon name={place.kind === 'drive' ? 'drive' : 'folder'} size={15} />
            <span>{place.label}</span>
          </button>
        {/each}
      </div>

      <!-- Path Breadcrumbs / Direct Path Input & Name Filter -->
      <div class="toolbar">
        <button class="tool-btn" disabled={isDrives || !parentPath} onclick={goUp} title="Up one folder (Backspace)">
          <Icon name="up" size={18} />
          <span>Up</span>
        </button>

        {#if editingPath}
          <div class="path-editor">
            <TextEntry
              bind:this={pathInput}
              bind:value={pathDraft}
              label="Folder path"
              select
              keepFocus={false}
              onkey={(e) => {
                if (e.code === 'Enter' || e.code === 'NumpadEnter') {
                  e.preventDefault();
                  submitPathEdit();
                } else if (e.code === 'Escape') {
                  e.preventDefault();
                  cancelPathEdit();
                }
              }}
            />
            <button class="tool-btn go" onclick={submitPathEdit}>Go</button>
            <button class="tool-btn" onclick={cancelPathEdit}>Cancel</button>
          </div>
        {:else}
          <div class="crumbs">
            <button class="crumb" class:current={isDrives} onclick={() => browse(DRIVES)}>This PC</button>
            {#each crumbs as c, idx (c.path)}
              <span class="crumb-sep">/</span>
              <button class="crumb" class:current={idx === crumbs.length - 1} onclick={() => browse(c.path)}>{c.label}</button>
            {/each}
          </div>
          <button class="tool-btn" onclick={startPathEdit} title="Enter folder path (L)">Path</button>
          <div class="filter-box">
            <Icon name="search" size={15} />
            <input
              class="filter-input"
              bind:this={filterInput}
              bind:value={filterText}
              placeholder="Filter…"
              aria-label="Filter files"
              spellcheck="false"
            />
            {#if filterText}
              <button class="filter-clear" onclick={() => (filterText = '')} aria-label="Clear filter">
                <Icon name="close" size={13} />
              </button>
            {/if}
          </div>
        {/if}
      </div>

      <!-- Recommended Portrait Size & Format Guidance -->
      <div class="spec-bar">
        <span class="spec-icon"><Icon name="info" size={14} /></span>
        <span class="spec-text">Recommended: <strong>512×512 px</strong> (1:1 square) or larger · PNG, JPG, BMP, TGA, DDS · Cropped &amp; saved at 512×512.</span>
      </div>

      <!-- Scrollable Folders & Image Grid -->
      <div class="grid-window" class:above={browserScroll && browserScroll.top > 0.001} class:below={browserScroll && browserScroll.top + browserScroll.size < 0.999}>
        <div class="grid-scroll" bind:this={browserList} onwheel={wheelBrowser}>
          {#if listLoading}
            <div class="state-center"><Spinner label="Reading folder…" /></div>
          {:else if listError}
            <div class="state-center">
              <Empty icon="warning" title="Folder unavailable" note={listError}>
                <Button label="This PC" icon="drive" kind="ghost" onpick={() => browse(DRIVES)} />
              </Empty>
            </div>
          {:else if !filteredEntries.length}
            <div class="state-center">
              <Empty
                icon="image"
                title={filterText ? 'No matching files' : 'No images in this folder'}
                note={filterText
                  ? 'Clear the filter or choose another folder.'
                  : 'Open a subfolder or use the quick places above to find PNG, JPG, BMP, TGA, or DDS portraits.'}
              >
                {#if filterText}
                  <Button label="Clear Filter" kind="ghost" onpick={() => (filterText = '')} />
                {:else if !isDrives && parentPath}
                  <Button label="Up One Folder" icon="up" kind="ghost" onpick={goUp} />
                {/if}
              </Empty>
            </div>
          {:else}
            {#if folderEntries.length}
              <div class="section-label">{isDrives ? 'Drives' : 'Folders'}</div>
              <div class="folders">
                {#each folderEntries as folder, fi (folder.path)}
                  {@const lit = zone === 'files' && fileAt === fi}
                  <button
                    class="folder-card"
                    class:selected={lit}
                    data-entry={fi}
                    onclick={() => {
                      zone = 'files';
                      fileAt = fi;
                      openEntry(folder);
                    }}
                  >
                    <span class="light"><span class="bar"></span></span>
                    <span class="folder-icon"><Icon name={folder.kind === 'drive' ? 'drive' : 'folder'} size={20} /></span>
                    <span class="folder-name">{folder.name}</span>
                    <span class="folder-arrow"><Icon name="right" size={16} /></span>
                  </button>
                {/each}
              </div>
            {/if}

            {#if imageEntries.length}
              <div class="section-label">Images</div>
              <div class="images">
                {#each imageEntries as img, ii (img.path)}
                  {@const entryIndex = folderEntries.length + ii}
                  {@const lit = zone === 'files' && fileAt === entryIndex}
                  {@const picked = selectedPath === img.path}
                  {@const t = thumbs[img.path]}
                  <button
                    class="image-card"
                    class:selected={lit}
                    class:picked
                    data-entry={entryIndex}
                    onclick={() => {
                      zone = 'files';
                      fileAt = entryIndex;
                      selectImage(img);
                    }}
                    ondblclick={() => {
                      zone = 'files';
                      fileAt = entryIndex;
                      selectImage(img);
                      if (selectedChar && !importing) doImport();
                    }}
                  >
                    <div class="thumb-stage">
                      {#if t?.ok && t.src}
                        <img class="thumb-img" src={t.src} alt="" draggable="false" />
                      {:else if t && !t.ok}
                        <div class="thumb-fallback"><Icon name="warning" size={26} /></div>
                      {:else}
                        <div class="thumb-fallback"><Icon name="image" size={28} /></div>
                      {/if}
                      <span class="ext-pill">{img.ext}</span>
                      {#if picked}
                        <span class="picked-mark"><Icon name="check" size={14} /></span>
                      {/if}
                    </div>
                    <div class="image-meta">
                      <span class="image-name" title={img.name}>{img.name}</span>
                      <span class="image-sub">
                        {#if t?.ok && t.width && t.height}{t.width}×{t.height} · {/if}{formatBytes(img.size)}
                      </span>
                    </div>
                  </button>
                {/each}
              </div>
            {/if}
            <div class="end-pad"></div>
          {/if}
        </div>
        {#if browserScroll}<Scrollbar top={browserScroll.top} size={browserScroll.size} onseek={seekBrowser} />{/if}
      </div>
    </Panel>
  </div>
</div>

<style>
  .custom-portraits {
    display: flex;
    flex: 1;
    min-width: 0;
    min-height: 0;
    height: 100%;
  }

  .rail {
    display: flex;
    flex: none;
    width: calc(var(--uf) * 440);
  }

  .browser {
    display: flex;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--uf) * 28);
  }

  .custom-portraits :global(.panel) {
    flex: 1;
  }

  /* ---- Left Rail: Character List ---- */
  .char-window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .char-list {
    flex: 1;
    min-width: 0;
    min-height: 0;
    overflow: hidden;
    padding: calc(var(--u) * 4) 0;
    box-sizing: border-box;
  }

  .above .char-list,
  .above .grid-scroll {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 24));
  }

  .below .char-list,
  .below .grid-scroll {
    -webkit-mask-image: linear-gradient(0deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 24));
  }

  .above.below .char-list,
  .above.below .grid-scroll {
    -webkit-mask-image: linear-gradient(180deg, rgba(0, 0, 0, 0), #000 calc(var(--u) * 24), #000 calc(100% - var(--u) * 24), rgba(0, 0, 0, 0));
  }

  .char-row {
    position: relative;
    display: flex;
    align-items: center;
    width: 100%;
    min-height: calc(var(--u) * 64);
    margin: 0;
    padding: calc(var(--u) * 8) var(--ls-s4);
    border: 0;
    box-sizing: border-box;
    font: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
    cursor: pointer;
  }

  .light {
    position: absolute;
    top: 0;
    right: 0;
    bottom: 0;
    left: 0;
    background:
      var(--ls-rule-lead) left top / 100% 1px no-repeat,
      var(--ls-rule-lead) left bottom / 100% 1px no-repeat,
      radial-gradient(ellipse 36% 150% at 0% 50%, rgba(var(--ls-ice-rgb), .24), rgba(var(--ls-ice-rgb), 0)),
      var(--ls-wash);
    opacity: 0;
    transition: opacity var(--ls-t2) ease;
    pointer-events: none;
  }

  .bar {
    position: absolute;
    top: 0;
    bottom: 0;
    left: 0;
    width: calc(var(--u) * 3);
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 12) var(--ls-glow-near), 0 0 calc(var(--u) * 30) var(--ls-glow-far);
  }

  .char-row:hover .light,
  .folder-card:hover .light {
    opacity: .5;
  }

  .char-row.selected .light,
  .folder-card.selected .light {
    opacity: 1;
  }

  .char-row.kept .light {
    opacity: .42;
  }

  .char-thumb {
    position: relative;
    flex: none;
    width: calc(var(--u) * 44);
    height: calc(var(--u) * 44);
    margin-right: calc(var(--u) * 12);
    border: 1px solid rgba(255, 255, 255, .24);
    box-sizing: border-box;
    overflow: hidden;
  }

  .char-thumb.locked {
    border-color: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-gold-rgb), .42);
  }

  .char-thumb.pending {
    border-color: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 10) rgba(var(--ls-ice-rgb), .45);
  }

  .char-info {
    position: relative;
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
    margin-right: calc(var(--u) * 8);
  }

  .char-name {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-body);
    color: var(--ls-ink-2);
  }

  .char-row.selected .char-name,
  .char-row.kept .char-name {
    color: var(--ls-ink);
  }

  .char-sub {
    font-size: calc(var(--u) * 13.5);
    color: var(--ls-faint);
    letter-spacing: .04em;
  }

  .char-badge {
    position: relative;
    flex: none;
  }

  .auto-label {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .char-empty {
    display: flex;
    align-items: center;
    justify-content: center;
    height: 100%;
  }

  /* ---- Left Rail: Framing & Actions Dock ---- */
  .dock {
    flex: none;
    padding: calc(var(--u) * 8) var(--ls-s4) var(--ls-s4);
    background: linear-gradient(180deg, rgba(var(--ls-canvas-rgb), .18), rgba(var(--ls-canvas-rgb), .42));
  }

  .dock-head {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    margin-top: calc(var(--u) * 10);
  }

  .dock-who {
    display: flex;
    flex-direction: column;
    min-width: 0;
  }

  .dock-name {
    font-size: var(--ls-text-subhead);
    font-weight: 600;
    color: var(--ls-ink);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .dock-status {
    font-size: calc(var(--u) * 13.5);
    color: var(--ls-mute);
  }

  .dock-dims {
    flex: none;
    margin-left: calc(var(--u) * 10);
    font-size: var(--ls-text-caption);
    letter-spacing: .08em;
    color: var(--ls-ice);
  }

  .preview-band {
    display: flex;
    align-items: center;
    margin-top: calc(var(--u) * 14);
  }

  .preview-slot {
    display: flex;
    flex-direction: column;
    align-items: center;
    flex: none;
  }

  .circle-slot {
    margin-left: calc(var(--u) * 14);
  }

  .crop-box {
    position: relative;
    width: calc(var(--u) * 114);
    height: calc(var(--u) * 114);
    overflow: hidden;
    border: 1px solid var(--ls-metal);
    box-sizing: border-box;
    background: rgba(var(--ls-canvas-rgb), .7);
  }

  .crop-box.interactive {
    border-color: var(--ls-ice);
    box-shadow: 0 0 calc(var(--u) * 14) calc(var(--u) * -4) rgba(var(--ls-ice-rgb), .55);
    cursor: grab;
  }

  .crop-box.dragging {
    cursor: grabbing;
  }

  .circle-box {
    position: relative;
    width: calc(var(--u) * 80);
    height: calc(var(--u) * 80);
    overflow: hidden;
    border-radius: 50%;
    border: 1px solid rgba(255, 255, 255, .36);
    box-sizing: border-box;
    background: rgba(var(--ls-canvas-rgb), .7);
  }

  .crop-img {
    position: absolute;
    display: block;
    max-width: none;
    max-height: none;
    user-select: none;
    pointer-events: none;
  }

  .preview-busy {
    display: flex;
    align-items: center;
    justify-content: center;
    width: 100%;
    height: 100%;
  }

  .preview-caption {
    margin-top: calc(var(--u) * 5);
    font-size: calc(var(--u) * 11.5);
    letter-spacing: .08em;
    text-transform: uppercase;
    color: var(--ls-faint);
  }

  .crop-controls {
    display: flex;
    flex-direction: column;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--u) * 14);
  }

  .zoom-row {
    display: flex;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 4);
    font-size: calc(var(--u) * 13);
    color: var(--ls-ink-2);
  }

  .zoom-val {
    color: var(--ls-ice);
  }

  .crop-controls :global(.slider) {
    width: 100%;
  }

  .crop-foot {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-top: calc(var(--u) * 8);
  }

  .reset-link {
    padding: 0;
    border: 0;
    background: none;
    font: inherit;
    font-size: calc(var(--u) * 12.5);
    letter-spacing: .04em;
    color: var(--ls-ice);
    cursor: pointer;
    white-space: nowrap;
  }

  .reset-link:hover {
    color: var(--ls-ink);
  }

  .crop-res {
    display: inline-flex;
    align-items: center;
    font-size: calc(var(--u) * 12);
    color: var(--ls-faint);
    white-space: nowrap;
  }

  .crop-res span {
    margin-left: calc(var(--u) * 4);
  }

  .crop-res.warn {
    color: var(--ls-warm);
  }

  .spec-bar {
    display: flex;
    align-items: center;
    flex: none;
    padding: calc(var(--u) * 6) var(--ls-s4);
    font-size: calc(var(--u) * 12.5);
    letter-spacing: .03em;
    color: var(--ls-mute);
    background:
      linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .07) 12%, rgba(255, 255, 255, .07) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat,
      rgba(var(--ls-canvas-rgb), .22);
  }

  .spec-icon {
    display: inline-flex;
    flex: none;
    margin-right: calc(var(--u) * 8);
    color: var(--ls-ice);
  }

  .spec-text {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .spec-text strong {
    font-weight: 600;
    color: var(--ls-ink);
  }

  .preview-tip {
    font-size: calc(var(--u) * 13.5);
    line-height: 1.35;
    color: var(--ls-mute);
  }

  .preview-error {
    font-size: calc(var(--u) * 13.5);
    line-height: 1.35;
    color: var(--ls-loss);
  }

  .dock-actions {
    display: flex;
    align-items: center;
    margin-top: calc(var(--u) * 14);
  }

  .dock-actions :global(.button) {
    min-width: calc(var(--u) * 120);
    padding: 0 calc(var(--u) * 16);
  }

  .action-gap {
    display: inline-flex;
    margin-left: calc(var(--u) * 10);
  }

  .notice {
    margin-top: calc(var(--u) * 10);
    padding: calc(var(--u) * 7) calc(var(--u) * 10);
    border: 1px solid var(--ls-hairline);
    font-size: calc(var(--u) * 13.5);
    line-height: 1.3;
    background: rgba(var(--ls-canvas-rgb), .5);
  }

  .notice.gain {
    border-color: rgba(127, 220, 192, .45);
    color: var(--ls-gain);
  }

  .notice.ice {
    border-color: rgba(var(--ls-ice-rgb), .45);
    color: var(--ls-ice);
  }

  .notice.loss {
    border-color: rgba(var(--ls-loss-rgb), .5);
    color: var(--ls-loss);
  }

  /* ---- Right Panel: File Browser ---- */
  .browser-aside {
    display: flex;
    align-items: center;
  }

  .counts {
    font-size: var(--ls-text-caption);
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-mute);
    margin-right: calc(var(--u) * 14);
  }

  .sort-btn,
  .tool-btn {
    display: inline-flex;
    align-items: center;
    height: calc(var(--u) * 32);
    padding: 0 calc(var(--u) * 11);
    border: 1px solid rgba(var(--ls-gold-rgb), .38);
    box-sizing: border-box;
    font: inherit;
    font-size: calc(var(--u) * 13.5);
    letter-spacing: .04em;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .38);
    cursor: pointer;
    transition: color var(--ls-t2) ease, border-color var(--ls-t2) ease;
  }

  .sort-btn span,
  .tool-btn span {
    margin-left: calc(var(--u) * 6);
  }

  .sort-btn:hover:enabled,
  .tool-btn:hover:enabled {
    color: var(--ls-ink);
    border-color: var(--ls-ice);
  }

  .tool-btn:disabled {
    opacity: .38;
    cursor: default;
  }

  .tool-btn.go {
    border-color: var(--ls-gold-lit);
    color: var(--ls-gold-ink);
    margin-left: calc(var(--u) * 8);
    margin-right: calc(var(--u) * 6);
  }

  /* Quick Places */
  .places {
    display: flex;
    flex-wrap: wrap;
    flex: none;
    padding: calc(var(--u) * 10) var(--ls-s4) calc(var(--u) * 6);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .08) 12%, rgba(255, 255, 255, .08) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .place-chip {
    display: inline-flex;
    align-items: center;
    height: calc(var(--u) * 30);
    margin: 0 calc(var(--u) * 8) calc(var(--u) * 6) 0;
    padding: 0 calc(var(--u) * 11);
    border: 1px solid var(--ls-hairline);
    box-sizing: border-box;
    font: inherit;
    font-size: calc(var(--u) * 13.5);
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .35);
    cursor: pointer;
    transition: color var(--ls-t2) ease, border-color var(--ls-t2) ease;
  }

  .place-chip span {
    margin-left: calc(var(--u) * 6);
  }

  .place-chip:hover {
    color: var(--ls-ink);
    border-color: var(--ls-metal);
  }

  .place-chip.active {
    color: var(--ls-ink);
    border-color: var(--ls-ice);
    background: rgba(var(--ls-ice-rgb), .16);
    box-shadow: 0 0 calc(var(--u) * 12) calc(var(--u) * -4) rgba(var(--ls-ice-rgb), .6);
  }

  /* Path Bar & Filter */
  .toolbar {
    display: flex;
    align-items: center;
    flex: none;
    padding: calc(var(--u) * 8) var(--ls-s4);
    background: linear-gradient(90deg, rgba(255, 255, 255, 0), rgba(255, 255, 255, .09) 12%, rgba(255, 255, 255, .09) 88%, rgba(255, 255, 255, 0)) left bottom / 100% 1px no-repeat;
  }

  .crumbs {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    margin: 0 calc(var(--u) * 10);
    overflow: hidden;
    white-space: nowrap;
  }

  .crumb {
    padding: calc(var(--u) * 3) calc(var(--u) * 6);
    border: 0;
    background: none;
    font: inherit;
    font-size: calc(var(--u) * 14);
    color: var(--ls-mute);
    cursor: pointer;
    overflow: hidden;
    text-overflow: ellipsis;
    max-width: calc(var(--u) * 160);
  }

  .crumb:hover {
    color: var(--ls-ink);
  }

  .crumb.current {
    color: var(--ls-ink);
    font-weight: 500;
  }

  .crumb-sep {
    color: var(--ls-faint);
    font-size: calc(var(--u) * 13);
    margin: 0 calc(var(--u) * 2);
  }

  .path-editor {
    display: flex;
    align-items: center;
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--u) * 10);
  }

  .path-editor :global(.entry) {
    font-size: var(--ls-text-small);
    padding: calc(var(--u) * 5) calc(var(--u) * 8);
    text-align: left;
  }

  .filter-box {
    display: flex;
    align-items: center;
    width: calc(var(--u) * 180);
    height: calc(var(--u) * 32);
    margin-left: calc(var(--u) * 8);
    padding: 0 calc(var(--u) * 8);
    border: 1px solid var(--ls-hairline);
    box-sizing: border-box;
    color: var(--ls-mute);
    background: rgba(var(--ls-canvas-rgb), .38);
  }

  .filter-input {
    flex: 1;
    min-width: 0;
    margin-left: calc(var(--u) * 6);
    padding: 0;
    border: 0;
    outline: 0;
    font: inherit;
    font-size: calc(var(--u) * 13.5);
    color: var(--ls-ink);
    background: transparent;
  }

  .filter-clear {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    padding: 0;
    border: 0;
    background: none;
    color: var(--ls-mute);
    cursor: pointer;
  }

  .filter-clear:hover {
    color: var(--ls-ink);
  }

  /* Grid Window */
  .grid-window {
    display: flex;
    flex: 1;
    min-height: 0;
  }

  .grid-scroll {
    flex: 1;
    min-width: 0;
    min-height: 0;
    overflow: hidden;
    padding: calc(var(--u) * 10) var(--ls-s4) 0;
    box-sizing: border-box;
  }

  .state-center {
    display: flex;
    align-items: center;
    justify-content: center;
    height: 100%;
  }

  .section-label {
    margin: calc(var(--u) * 6) 0 calc(var(--u) * 8);
    font-size: var(--ls-text-caption);
    font-weight: 600;
    letter-spacing: var(--ls-track-caps);
    text-transform: uppercase;
    color: var(--ls-gold-lit);
  }

  .folders {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    grid-gap: calc(var(--u) * 8);
    margin-bottom: calc(var(--u) * 14);
  }

  .folder-card {
    position: relative;
    display: flex;
    align-items: center;
    height: calc(var(--u) * 44);
    padding: 0 calc(var(--u) * 12);
    border: 1px solid var(--ls-hairline);
    box-sizing: border-box;
    font: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .32);
    cursor: pointer;
  }

  .folder-card.selected {
    border-color: var(--ls-ice);
    color: var(--ls-ink);
  }

  .folder-icon {
    position: relative;
    flex: none;
    margin-right: calc(var(--u) * 10);
    color: var(--ls-gold-lit);
  }

  .folder-name {
    position: relative;
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: var(--ls-text-small);
  }

  .folder-arrow {
    position: relative;
    flex: none;
    margin-left: calc(var(--u) * 8);
    color: var(--ls-faint);
  }

  .images {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(calc(var(--u) * 196), 1fr));
    grid-gap: calc(var(--u) * 12);
  }

  .image-card {
    position: relative;
    display: flex;
    flex-direction: column;
    padding: calc(var(--u) * 6);
    border: 1px solid var(--ls-hairline);
    box-sizing: border-box;
    font: inherit;
    text-align: left;
    color: var(--ls-ink-2);
    background: rgba(var(--ls-canvas-rgb), .38);
    cursor: pointer;
    transition: border-color var(--ls-t2) ease, box-shadow var(--ls-t2) ease;
  }

  .image-card:hover {
    border-color: var(--ls-metal);
    color: var(--ls-ink);
  }

  .image-card.picked {
    border-color: var(--ls-gold-lit);
    box-shadow: 0 0 calc(var(--u) * 14) calc(var(--u) * -4) rgba(var(--ls-gold-rgb), .55);
  }

  .image-card.selected {
    border-color: var(--ls-ice);
    box-shadow: var(--ls-ring);
    color: var(--ls-ink);
  }

  .thumb-stage {
    position: relative;
    width: 100%;
    height: calc(var(--u) * 176);
    overflow: hidden;
    background: radial-gradient(circle at 50% 35%, rgba(var(--ls-ink-rgb), .08), rgba(var(--ls-shadow-rgb), .85) 75%);
  }

  .thumb-img {
    display: block;
    width: 100%;
    height: 100%;
    object-fit: cover;
    object-position: 50% 25%;
  }

  .thumb-fallback {
    display: flex;
    align-items: center;
    justify-content: center;
    width: 100%;
    height: 100%;
    color: var(--ls-faint);
  }

  .ext-pill {
    position: absolute;
    top: calc(var(--u) * 6);
    right: calc(var(--u) * 6);
    padding: calc(var(--u) * 2) calc(var(--u) * 6);
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    letter-spacing: .08em;
    color: var(--ls-ink);
    background: rgba(var(--ls-canvas-rgb), .78);
    border: 1px solid var(--ls-hairline);
  }

  .picked-mark {
    position: absolute;
    top: calc(var(--u) * 6);
    left: calc(var(--u) * 6);
    display: flex;
    align-items: center;
    justify-content: center;
    width: calc(var(--u) * 22);
    height: calc(var(--u) * 22);
    color: var(--ls-gold-ink);
    background: rgba(var(--ls-canvas-rgb), .85);
    border: 1px solid var(--ls-gold-lit);
  }

  .image-meta {
    display: flex;
    flex-direction: column;
    min-width: 0;
    margin-top: calc(var(--u) * 7);
    padding: 0 calc(var(--u) * 2);
  }

  .image-name {
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
    font-size: calc(var(--u) * 14);
    color: var(--ls-ink);
  }

  .image-sub {
    margin-top: calc(var(--u) * 2);
    font-size: calc(var(--u) * 12);
    color: var(--ls-faint);
  }

  .end-pad {
    height: calc(var(--u) * 32);
  }
</style>
