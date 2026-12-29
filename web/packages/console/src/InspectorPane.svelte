<script>
  import { listWindow } from '@lodestar/ui';
  import { artBase } from '@lodestar/ui/paths';
  import Icon from '@lodestar/ui/Icon.svelte';
  import Scrollbar from '@lodestar/ui/Scrollbar.svelte';

  let {
    selected = null,
    world = null,
    stack = [],
    scriptsData = null,
    scriptsLoading = false,
    onDrillForm,
    onPopStack,
    onLoadScripts,
    onCopy,
    onRun,
    onRunRef,
    onSelectRef,
    onCollapse,
  } = $props();

  // Active form being viewed: top of drill-down stack if non-empty, otherwise selected ref.
  const form = $derived(stack.length ? stack[stack.length - 1] : selected);

  const tabs = $derived.by(() => {
    const out = [];
    if (form) {
      out.push({ id: 'overview', label: 'Overview' });
      if (form.actor) out.push({ id: 'actor', label: 'Actor' });
      if (form.isContainer || (form.inventory && form.inventory.length)) {
        out.push({ id: 'inventory', label: `Inv (${form.inventory?.length ?? 0})` });
      }
      out.push({ id: 'scripts', label: 'Scripts' });
    }
    out.push({ id: 'world', label: 'World' });
    return out;
  });

  let activeTab = $state('overview');
  let actorSub = $state('values'); // values | factions | spells | perks | effects | look
  let avGroup = $state('All');
  let filterText = $state('');
  let expandedScripts = $state({});
  let bodyEl = $state(null);
  let scrollWin = $state(null);

  // Keep activeTab valid when target changes.
  $effect(() => {
    const valid = tabs.some((t) => t.id === activeTab);
    if (!valid) activeTab = tabs[0]?.id ?? 'world';
  });

  let lastScriptsRequestId = '';

  // Trigger lazy script/alias load once per form when Scripts tab is opened.
  $effect(() => {
    if (activeTab !== 'scripts' || !form?.id) {
      lastScriptsRequestId = '';
      return;
    }
    if (scriptsData?.formId !== form.id && lastScriptsRequestId !== form.id && !scriptsLoading) {
      lastScriptsRequestId = form.id;
      onLoadScripts?.(form.id);
    }
  });

  function syncScroll() {
    scrollWin = listWindow(bodyEl);
  }

  $effect(() => {
    activeTab;
    actorSub;
    avGroup;
    filterText;
    form?.id;
    scriptsData?.formId;
    requestAnimationFrame(syncScroll);
  });

  export function stepTab(dir) {
    if (!tabs.length) return;
    const idx = tabs.findIndex((t) => t.id === activeTab);
    activeTab = tabs[(Math.max(0, idx) + tabs.length + dir) % tabs.length].id;
    filterText = '';
    if (bodyEl) bodyEl.scrollTop = 0;
  }

  export function scrollBy(delta) {
    if (!bodyEl) return;
    bodyEl.scrollTop += delta;
    syncScroll();
  }

  function onWheel(e) {
    if (!bodyEl) return;
    bodyEl.scrollTop += Math.sign(e.deltaY) * 68;
    syncScroll();
  }

  function onSeek(top) {
    if (!bodyEl) return;
    bodyEl.scrollTop = top * bodyEl.scrollHeight;
    syncScroll();
  }

  function toggleScript(idx) {
    expandedScripts = { ...expandedScripts, [idx]: !expandedScripts[idx] };
  }

  const avGroups = ['All', 'Vitals', 'Combat', 'Resistances', 'Skills', 'AI'];

  const filteredAvs = $derived.by(() => {
    const list = form?.actor?.actorValues ?? [];
    const q = filterText.trim().toLowerCase();
    return list.filter((av) => {
      if (avGroup !== 'All' && av.group !== avGroup) return false;
      return !q || av.name.toLowerCase().includes(q);
    });
  });

  const filteredInv = $derived.by(() => {
    const list = form?.inventory ?? [];
    const q = filterText.trim().toLowerCase();
    if (!q) return list;
    return list.filter(
      (it) =>
        it.name.toLowerCase().includes(q) ||
        it.id.toLowerCase().includes(q) ||
        it.type.toLowerCase().includes(q) ||
        (it.mod ?? '').toLowerCase().includes(q),
    );
  });

  const filteredKeywords = $derived.by(() => {
    const list = form?.keywords ?? [];
    const q = filterText.trim().toLowerCase();
    if (!q) return list;
    return list.filter((k) => k.editorId.toLowerCase().includes(q) || k.id.toLowerCase().includes(q));
  });

  const isGiveable = $derived(
    form &&
      !form.isRef &&
      ['WEAP', 'ARMO', 'ALCH', 'AMMO', 'BOOK', 'INGR', 'KEYM', 'MISC', 'SCRL', 'SLGM'].includes(form.formType),
  );

  function fmtHour(h) {
    if (typeof h !== 'number') return '—';
    const hrs = Math.floor(h);
    const mins = Math.floor((h - hrs) * 60);
    return `${String(hrs).padStart(2, '0')}:${String(mins).padStart(2, '0')}`;
  }
</script>

<aside class="inspector" aria-label="Reference Inspector">
  <img class="win-corner" src="{artBase()}icons/corner.png" alt="" draggable="false" />
  <img class="win-corner far" src="{artBase()}icons/corner.png" alt="" draggable="false" />
  <div class="accent-bar" aria-hidden="true"></div>
  <div class="insp-foot" aria-hidden="true"></div>
  <div class="insp-ticks-top" aria-hidden="true"></div>
  <div class="insp-ticks-bot" aria-hidden="true"></div>

  <header class="head">
    <div class="head-top">
      <span class="kicker">INSPECTOR // MIC</span>
      <div class="head-btns">
        {#if stack.length > 0}
          <button type="button" class="chip-btn accent" onclick={() => onPopStack?.()}>← Back ({stack.length})</button>
        {/if}
        <button type="button" class="chip-btn" onclick={() => onCollapse?.()} title="Collapse Inspector">Hide ▸</button>
      </div>
    </div>

    {#if form}
      <div class="form-title-row">
        <span class="type-pill">{form.formType}</span>
        <h2 class="form-name" title={form.name}>{form.name}</h2>
      </div>

      <div class="id-strip">
        <button type="button" class="id-chip" onclick={() => onCopy?.(form.id)} title="Click to copy FormID">
          <span class="id-lbl">{form.isRef ? 'REF' : 'ID'}</span>
          <span class="id-val">{form.id}</span>
        </button>
        {#if form.isRef && form.baseId}
          <button type="button" class="id-chip" onclick={() => onDrillForm?.(form.baseId)} title="Click to inspect Base Form">
            <span class="id-lbl">BASE</span>
            <span class="id-val">{form.baseId}</span>
          </button>
        {/if}
        {#if form.baseEditorId || form.editorId}
          <button
            type="button"
            class="id-chip edid"
            onclick={() => onCopy?.(form.baseEditorId || form.editorId)}
            title="Click to copy EditorID"
          >
            <span class="id-val">{form.baseEditorId || form.editorId}</span>
          </button>
        {/if}
      </div>

      <div class="mod-line">
        <span class="mod-lbl">MOD</span>
        <span class="mod-val">{form.lastModifiedBy || form.baseLastModifiedBy || 'Engine / Dynamic'}</span>
        {#if form.definedIn && form.definedIn !== form.lastModifiedBy}
          <span class="mod-orig">(from {form.definedIn})</span>
        {/if}
      </div>

      <div class="quick-actions">
        {#if form.isRef}
          {#if stack.length > 0}
            <button type="button" class="act-btn" onclick={() => onSelectRef?.(form.id)}>Select</button>
          {/if}
          {#if form.actor?.dead}
            <button type="button" class="act-btn" onclick={() => onRunRef?.(form.id, 'resurrect')}>Resurrect</button>
          {/if}
          {#if form.lock?.locked}
            <button type="button" class="act-btn" onclick={() => onRunRef?.(form.id, 'unlock')}>Unlock</button>
          {/if}
          {#if !form.isPlayer}
            <button type="button" class="act-btn" onclick={() => onRunRef?.(form.id, 'moveto player')}>Summon</button>
            <button type="button" class="act-btn" onclick={() => onRunRef?.(form.id, form.disabled ? 'enable' : 'disable')}>
              {form.disabled ? 'Enable' : 'Disable'}
            </button>
          {/if}
          <button type="button" class="act-btn" onclick={() => onCopy?.(form.id)}>Copy ID</button>
        {:else if isGiveable}
          <button type="button" class="act-btn accent" onclick={() => onRun?.(`player.additem ${form.id} 1`)}>+1 Item</button>
          <button type="button" class="act-btn" onclick={() => onRun?.(`player.additem ${form.id} 10`)}>+10</button>
          <button type="button" class="act-btn" onclick={() => onCopy?.(form.id)}>Copy ID</button>
        {:else if form.formType === 'SPEL'}
          <button type="button" class="act-btn accent" onclick={() => onRun?.(`player.addspell ${form.id}`)}>Add Spell</button>
          <button type="button" class="act-btn" onclick={() => onCopy?.(form.id)}>Copy ID</button>
        {:else}
          <button type="button" class="act-btn" onclick={() => onCopy?.(form.id)}>Copy ID</button>
        {/if}
      </div>
    {:else}
      <div class="no-ref">
        <div class="no-ref-title">No Reference Selected</div>
        <div class="no-ref-sub">Click any object in the 3D viewport, or press Nearby / Player.</div>
      </div>
    {/if}
  </header>

  <div class="tab-bar" role="tablist">
    {#each tabs as tab}
      <button
        type="button"
        class="tab"
        class:active={activeTab === tab.id}
        role="tab"
        aria-selected={activeTab === tab.id}
        onclick={() => { activeTab = tab.id; filterText = ''; if (bodyEl) bodyEl.scrollTop = 0; }}
      >
        {tab.label}
      </button>
    {/each}
  </div>

  <div class="body-wrap">
    <div class="body" bind:this={bodyEl} onwheel={onWheel}>
      <!-- ===================== OVERVIEW TAB ===================== -->
      {#if activeTab === 'overview' && form}
        <section class="card">
          <div class="card-title">Mod Provenance</div>
          <div class="kv"><span class="k">Ref Defined In</span><span class="v">{form.definedIn || '—'}</span></div>
          <div class="kv"><span class="k">Ref Last Modified</span><span class="v hi">{form.lastModifiedBy || '—'}</span></div>
          {#if form.isRef}
            <div class="kv"><span class="k">Base Defined In</span><span class="v">{form.baseDefinedIn || '—'}</span></div>
            <div class="kv"><span class="k">Base Last Modified</span><span class="v hi">{form.baseLastModifiedBy || '—'}</span></div>
          {/if}
          {#if form.modChain?.length > 1}
            <div class="chain-lbl">Ref Override Chain</div>
            <div class="chain">
              {#each form.modChain as m, idx}
                <span class="chain-item" class:winner={idx === form.modChain.length - 1}>{m}</span>
              {/each}
            </div>
          {/if}
          {#if form.baseModChain?.length > 1}
            <div class="chain-lbl">Base Override Chain</div>
            <div class="chain">
              {#each form.baseModChain as m, idx}
                <span class="chain-item" class:winner={idx === form.baseModChain.length - 1}>{m}</span>
              {/each}
            </div>
          {/if}
        </section>

        {#if form.isRef}
          <section class="card">
            <div class="card-title">Reference State &amp; Transform</div>
            <div class="kv">
              <span class="k">Position</span>
              <span class="v mono">{form.position.x}, {form.position.y}, {form.position.z}</span>
            </div>
            <div class="kv">
              <span class="k">Rotation</span>
              <span class="v mono">{form.rotation.x}°, {form.rotation.y}°, {form.rotation.z}°</span>
            </div>
            <div class="kv">
              <span class="k">Scale / Flags</span>
              <span class="v">
                {form.scale}x
                {#if form.disabled}<span class="flag warn">DISABLED</span>{/if}
                {#if form.deleted}<span class="flag err">DELETED</span>{/if}
                {#if form.dynamic}<span class="flag">DYNAMIC</span>{/if}
              </span>
            </div>
            {#if form.cell}
              <div class="kv">
                <span class="k">Cell</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(form.cell.id)}>
                  {form.cell.name} [{form.cell.id}]
                </button>
              </div>
            {/if}
            {#if form.location}
              <div class="kv">
                <span class="k">Location</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(form.location.id)}>
                  {form.location.name} [{form.location.id}]
                </button>
              </div>
            {/if}
            {#if form.worldspace}
              <div class="kv">
                <span class="k">Worldspace</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(form.worldspace.id)}>
                  {form.worldspace.name} [{form.worldspace.id}]
                </button>
              </div>
            {/if}
            {#if form.owner}
              <div class="kv">
                <span class="k">Owner</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(form.owner.id)}>
                  {form.owner.name} [{form.owner.id}]
                </button>
              </div>
            {/if}
            {#if form.lock}
              <div class="kv">
                <span class="k">Lock</span>
                <span class="v">{form.lock.locked ? `Locked (${form.lock.level})` : 'Unlocked'}</span>
              </div>
              {#if form.lock.key}
                <div class="kv">
                  <span class="k">Key</span>
                  <button type="button" class="link-val" onclick={() => onDrillForm?.(form.lock.key.id)}>
                    {form.lock.key.name} [{form.lock.key.id}]
                  </button>
                </div>
              {/if}
            {/if}
            {#if form.enableParent}
              <div class="kv">
                <span class="k">Enable Parent</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(form.enableParent.id)}>
                  {form.enableParent.name} [{form.enableParent.id}]{form.enableParent.opposite ? ' (Opposite)' : ''}
                </button>
              </div>
            {/if}
          </section>
        {/if}

        {#if form.details?.length}
          <section class="card">
            <div class="card-title">Form Details</div>
            {#each form.details as d}
              <div class="kv">
                <span class="k">{d.key}</span>
                {#if d.link}
                  <button type="button" class="link-val" onclick={() => onDrillForm?.(d.link.id)}>
                    {d.value} [{d.link.id}]
                  </button>
                {:else}
                  <span class="v">{d.value}</span>
                {/if}
              </div>
            {/each}
          </section>
        {/if}

        {#if form.model}
          <section class="card">
            <div class="card-title">Mesh &amp; Textures</div>
            <button type="button" class="path-box" onclick={() => onCopy?.(form.model.path)} title="Click to copy mesh path">
              {form.model.path}
            </button>
            {#if form.model.swaps?.length}
              {#each form.model.swaps as s}
                <div class="kv">
                  <span class="k">{s.name || `Slot ${s.index}`}</span>
                  {#if s.txst}
                    <button type="button" class="link-val" onclick={() => onDrillForm?.(s.txst.id)}>
                      {s.txst.editorId || s.txst.name} [{s.txst.id}]
                    </button>
                  {:else}
                    <span class="v">—</span>
                  {/if}
                </div>
              {/each}
            {/if}
          </section>
        {/if}

        {#if form.keywords?.length}
          <section class="card">
            <div class="card-head-row">
              <span class="card-title">Keywords ({form.keywords.length})</span>
              <input class="mini-filter" type="text" placeholder="Filter..." bind:value={filterText} />
            </div>
            <div class="kw-list">
              {#each filteredKeywords as kw}
                <button type="button" class="kw-chip" onclick={() => onCopy?.(kw.editorId || kw.id)} title="Copy {kw.editorId} ({kw.id})">
                  {kw.editorId || kw.id}
                </button>
              {/each}
            </div>
          </section>
        {/if}

      <!-- ===================== ACTOR TAB ===================== -->
      {:else if activeTab === 'actor' && form?.actor}
        {@const a = form.actor}
        <section class="card">
          <div class="card-title">Vitals &amp; Identity</div>
          <div class="vital-bars">
            <div class="vital hp">
              <span class="vl">HP</span>
              <div class="vtrack"><div class="vfill" style:width="{Math.min(100, Math.max(0, (a.vitals.health / Math.max(1, a.vitals.healthMax)) * 100))}%"></div></div>
              <span class="vn">{a.vitals.health} / {a.vitals.healthMax}</span>
            </div>
            <div class="vital mp">
              <span class="vl">MP</span>
              <div class="vtrack"><div class="vfill" style:width="{Math.min(100, Math.max(0, (a.vitals.magicka / Math.max(1, a.vitals.magickaMax)) * 100))}%"></div></div>
              <span class="vn">{a.vitals.magicka} / {a.vitals.magickaMax}</span>
            </div>
            <div class="vital sp">
              <span class="vl">SP</span>
              <div class="vtrack"><div class="vfill" style:width="{Math.min(100, Math.max(0, (a.vitals.stamina / Math.max(1, a.vitals.staminaMax)) * 100))}%"></div></div>
              <span class="vn">{a.vitals.stamina} / {a.vitals.staminaMax}</span>
            </div>
          </div>

          <div class="kv">
            <span class="k">Level</span>
            <span class="v">
              {a.level}
              {#if a.isPcLevelMult}<span class="dim">(PC Mult, {a.levelMin}–{a.levelMax || '∞'})</span>{/if}
            </span>
          </div>
          <div class="kv"><span class="k">Sex / Weight</span><span class="v">{a.sex} · Weight {a.weight} · Height {a.height}</span></div>
          <div class="kv">
            <span class="k">Flags</span>
            <span class="v">
              {#if a.essential}<span class="flag hi">ESSENTIAL</span>{/if}
              {#if a.protected}<span class="flag">PROTECTED</span>{/if}
              {#if a.follower}<span class="flag hi">FOLLOWER</span>{/if}
              {#if a.inCombat}<span class="flag warn">COMBAT</span>{/if}
              {#if a.dead}<span class="flag err">DEAD</span>{/if}
              {#if !a.essential && !a.protected && !a.follower && !a.inCombat && !a.dead}<span class="dim">Standard</span>{/if}
            </span>
          </div>
          {#if a.race}
            <div class="kv"><span class="k">Race</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.race.id)}>{a.race.name} [{a.race.id}]</button></div>
          {/if}
          {#if a.classForm}
            <div class="kv"><span class="k">Class</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.classForm.id)}>{a.classForm.name} [{a.classForm.id}]</button></div>
          {/if}
          {#if a.voiceType}
            <div class="kv"><span class="k">Voice Type</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.voiceType.id)}>{a.voiceType.editorId || a.voiceType.name} [{a.voiceType.id}]</button></div>
          {/if}
          {#if a.outfit}
            <div class="kv"><span class="k">Default Outfit</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.outfit.id)}>{a.outfit.editorId || a.outfit.name} [{a.outfit.id}]</button></div>
          {/if}
          {#if a.currentPackage}
            <div class="kv"><span class="k">Active Package</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.currentPackage.id)}>{a.currentPackage.editorId || a.currentPackage.name} [{a.currentPackage.id}]</button></div>
          {/if}
          {#if a.combatStyle}
            <div class="kv"><span class="k">Combat Style</span><button type="button" class="link-val" onclick={() => onDrillForm?.(a.combatStyle.id)}>{a.combatStyle.editorId || a.combatStyle.name}</button></div>
          {/if}
        </section>

        <div class="sub-tabs">
          <button type="button" class="sub-tab" class:active={actorSub === 'values'} onclick={() => (actorSub = 'values')}>Values</button>
          <button type="button" class="sub-tab" class:active={actorSub === 'factions'} onclick={() => (actorSub = 'factions')}>Factions ({a.factions.length})</button>
          <button type="button" class="sub-tab" class:active={actorSub === 'spells'} onclick={() => (actorSub = 'spells')}>Spells ({a.spells.length})</button>
          <button type="button" class="sub-tab" class:active={actorSub === 'perks'} onclick={() => (actorSub = 'perks')}>Perks ({a.perks.length})</button>
          <button type="button" class="sub-tab" class:active={actorSub === 'effects'} onclick={() => (actorSub = 'effects')}>Effects ({a.activeEffects.length})</button>
          <button type="button" class="sub-tab" class:active={actorSub === 'look'} onclick={() => (actorSub = 'look')}>Head ({a.headParts.length})</button>
        </div>

        {#if actorSub === 'values'}
          <section class="card">
            <div class="pill-row">
              {#each avGroups as g}
                <button type="button" class="pill" class:active={avGroup === g} onclick={() => (avGroup = g)}>{g}</button>
              {/each}
            </div>
            <input class="full-filter" type="text" placeholder="Filter actor values..." bind:value={filterText} />
            <div class="av-table">
              <div class="av-head"><span>Actor Value</span><span>Cur</span><span>Base</span><span>Max</span></div>
              {#each filteredAvs as av}
                <div class="av-row">
                  <span class="av-name">{av.name}</span>
                  <span class="av-num hi">{av.current}</span>
                  <span class="av-num">{av.base}</span>
                  <span class="av-num">{av.max}</span>
                </div>
              {/each}
            </div>
          </section>
        {:else if actorSub === 'factions'}
          <section class="card">
            {#if !a.factions.length}
              <div class="empty-msg">No factions.</div>
            {:else}
              {#each a.factions as f}
                <button type="button" class="item-row" onclick={() => onDrillForm?.(f.id)}>
                  <div class="item-top">
                    <span class="item-name">{f.name || f.editorId}</span>
                    <span class="rank-pill">Rank {f.rank}</span>
                  </div>
                  <div class="item-sub">{f.id} · {f.editorId || f.mod}</div>
                </button>
              {/each}
            {/if}
          </section>
        {:else if actorSub === 'spells'}
          <section class="card">
            {#if !a.spells.length}
              <div class="empty-msg">No spells or shouts.</div>
            {:else}
              {#each a.spells as s}
                <button type="button" class="item-row" onclick={() => onDrillForm?.(s.id)}>
                  <div class="item-top">
                    <span class="item-name">{s.name}</span>
                    <span class="item-badge">{s.type} · {s.source}</span>
                  </div>
                  <div class="item-sub">{s.id} · Cost {s.cost} · {s.mod}</div>
                </button>
              {/each}
            {/if}
          </section>
        {:else if actorSub === 'perks'}
          <section class="card">
            {#if !a.perks.length}
              <div class="empty-msg">No perks.</div>
            {:else}
              {#each a.perks as p}
                <button type="button" class="item-row" onclick={() => onDrillForm?.(p.id)}>
                  <div class="item-top">
                    <span class="item-name">{p.name || p.editorId}</span>
                    <span class="item-badge">{p.id}</span>
                  </div>
                  <div class="item-sub">{p.editorId} · {p.mod}</div>
                </button>
              {/each}
            {/if}
          </section>
        {:else if actorSub === 'effects'}
          <section class="card">
            {#if !a.activeEffects.length}
              <div class="empty-msg">No active magic effects.</div>
            {:else}
              {#each a.activeEffects as e}
                <button type="button" class="item-row" onclick={() => e.id && onDrillForm?.(e.id)}>
                  <div class="item-top">
                    <span class="item-name" class:warn={e.detrimental}>{e.name}</span>
                    <span class="item-badge">
                      Mag {e.magnitude}{e.duration > 0 ? ` · ${e.remaining}s` : ' · Perm'}
                    </span>
                  </div>
                  <div class="item-sub">{e.spellName || 'Effect'}{e.inactive ? ' (Inactive)' : ''}</div>
                </button>
              {/each}
            {/if}
          </section>
        {:else if actorSub === 'look'}
          <section class="card">
            {#if !a.headParts.length}
              <div class="empty-msg">No custom head parts reported.</div>
            {:else}
              {#each a.headParts as hp}
                <button type="button" class="item-row" onclick={() => onDrillForm?.(hp.id)}>
                  <div class="item-top">
                    <span class="item-name">{hp.name || hp.editorId}</span>
                    <span class="item-badge">{hp.partType}</span>
                  </div>
                  <div class="item-sub">{hp.id} · {hp.mod}</div>
                </button>
              {/each}
            {/if}
          </section>
        {/if}

      <!-- ===================== INVENTORY TAB ===================== -->
      {:else if activeTab === 'inventory' && form}
        <section class="card">
          <input class="full-filter" type="text" placeholder="Filter items by name, FormID, type, or mod..." bind:value={filterText} />
          {#if !filteredInv.length}
            <div class="empty-msg">Inventory is empty.</div>
          {:else}
            {#each filteredInv as item}
              <div class="inv-row" class:equipped={item.equipped}>
                <button type="button" class="inv-main" onclick={() => onDrillForm?.(item.id)}>
                  <div class="item-top">
                    <span class="item-name" class:enchanted={item.enchanted} class:read={item.read}>
                      {#if item.equipped}<span class="eq-dot">◆</span>{/if}
                      <span class="item-label">{item.name}</span>
                      {#if item.read}<span class="read-eye" data-part="read" title="Read" aria-label="Read"><Icon name="eye" size={14} /></span>{/if}
                      {#if item.count > 1}<span class="dim">×{item.count}</span>{/if}
                    </span>
                    <span class="item-badge">{item.type}</span>
                  </div>
                  <div class="item-sub">{item.id} · {item.value}g · {item.weight}w · {item.mod}</div>
                </button>
                <button
                  type="button"
                  class="give-btn"
                  title="Give 1 to player"
                  onclick={() => onRun?.(`player.additem ${item.id} 1`)}
                >
                  +1
                </button>
              </div>
            {/each}
          {/if}
        </section>

      <!-- ===================== SCRIPTS & ALIASES TAB ===================== -->
      {:else if activeTab === 'scripts' && form}
        <section class="card">
          <div class="card-head-row">
            <span class="card-title">Papyrus Scripts ({scriptsData?.scripts?.length ?? 0})</span>
            <button type="button" class="chip-btn" onclick={() => onLoadScripts?.(form.id)}>Refresh</button>
          </div>
          {#if scriptsLoading}
            <div class="empty-msg">Querying Papyrus VM...</div>
          {:else if !scriptsData?.scripts?.length}
            <div class="empty-msg">No attached Papyrus scripts.</div>
          {:else}
            {#each scriptsData.scripts as s, idx}
              <div class="script-block">
                <button type="button" class="script-head" onclick={() => toggleScript(idx)}>
                  <span class="script-caret">{expandedScripts[idx] ? '▾' : '▸'}</span>
                  <span class="script-name">{s.name}</span>
                  <span class="script-meta">
                    {#if s.state}state:{s.state} · {/if}{s.source} ({s.vars?.length ?? 0})
                  </span>
                </button>
                {#if expandedScripts[idx]}
                  <div class="script-vars">
                    {#if !s.vars?.length}
                      <div class="dim">No variables or properties.</div>
                    {:else}
                      {#each s.vars as v}
                        <div class="var-row">
                          <span class="var-name">{v.name}</span>
                          <span class="var-type">{v.type}</span>
                          {#if v.formId}
                            <button type="button" class="link-val" onclick={() => onDrillForm?.(v.formId)}>{v.value}</button>
                          {:else}
                            <span class="var-val">{v.value}</span>
                          {/if}
                        </div>
                      {/each}
                    {/if}
                  </div>
                {/if}
              </div>
            {/each}
          {/if}
        </section>

        <section class="card">
          <div class="card-title">Quest Reference Aliases ({scriptsData?.aliases?.length ?? 0})</div>
          {#if scriptsLoading}
            <div class="empty-msg">Scanning running quests...</div>
          {:else if !scriptsData?.aliases?.length}
            <div class="empty-msg">Not held by any running Quest alias.</div>
          {:else}
            {#each scriptsData.aliases as al}
              <button type="button" class="item-row" onclick={() => onDrillForm?.(al.questId)}>
                <div class="item-top">
                  <span class="item-name">{al.questName || al.questEditorId}</span>
                  <span class="item-badge">Stage {al.questStage}</span>
                </div>
                <div class="item-sub">Alias: {al.aliasName} (#{al.aliasId}) · {al.questId} · {al.mod}</div>
              </button>
            {/each}
          {/if}
        </section>

      <!-- ===================== WORLD / CELL TAB ===================== -->
      {:else if activeTab === 'world'}
        {#if !world}
          <div class="empty-msg">World data unavailable (Main Menu).</div>
        {:else}
          <section class="card">
            <div class="card-title">Current Cell &amp; Location</div>
            {#if world.cell}
              <div class="kv">
                <span class="k">Cell</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(world.cell.id)}>
                  {world.cell.name} [{world.cell.id}]
                </button>
              </div>
              <div class="kv"><span class="k">EditorID</span><span class="v mono">{world.cell.editorId || '—'}</span></div>
              <div class="kv">
                <span class="k">Kind / Grid</span>
                <span class="v">{world.cell.interior ? 'Interior' : `Exterior (${world.cell.gridX}, ${world.cell.gridY})`}</span>
              </div>
              <div class="kv"><span class="k">Last Modified</span><span class="v hi">{world.cell.lastModifiedBy || '—'}</span></div>
              {#if world.cell.lightingTemplate}
                <div class="kv"><span class="k">Lighting</span><button type="button" class="link-val" onclick={() => onDrillForm?.(world.cell.lightingTemplate.id)}>{world.cell.lightingTemplate.editorId || world.cell.lightingTemplate.id}</button></div>
              {/if}
              {#if world.cell.acousticSpace}
                <div class="kv"><span class="k">Acoustic Space</span><button type="button" class="link-val" onclick={() => onDrillForm?.(world.cell.acousticSpace.id)}>{world.cell.acousticSpace.editorId || world.cell.acousticSpace.id}</button></div>
              {/if}
              {#if world.cell.musicType}
                <div class="kv"><span class="k">Music</span><button type="button" class="link-val" onclick={() => onDrillForm?.(world.cell.musicType.id)}>{world.cell.musicType.editorId || world.cell.musicType.id}</button></div>
              {/if}
              {#if world.cell.imageSpace}
                <div class="kv"><span class="k">ImageSpace</span><button type="button" class="link-val" onclick={() => onDrillForm?.(world.cell.imageSpace.id)}>{world.cell.imageSpace.editorId || world.cell.imageSpace.id}</button></div>
              {/if}
            {/if}
            {#if world.worldspace}
              <div class="kv">
                <span class="k">Worldspace</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(world.worldspace.id)}>
                  {world.worldspace.name} [{world.worldspace.id}]
                </button>
              </div>
            {/if}
            {#if world.location}
              <div class="kv">
                <span class="k">Location</span>
                <button type="button" class="link-val" onclick={() => onDrillForm?.(world.location.id)}>
                  {world.location.name}{world.location.cleared ? ' (Cleared)' : ''}
                </button>
              </div>
            {/if}
            {#if world.playerPos}
              <div class="kv">
                <span class="k">Player Pos</span>
                <span class="v mono">{world.playerPos.x}, {world.playerPos.y}, {world.playerPos.z} ({world.playerPos.yaw}°)</span>
              </div>
            {/if}
          </section>

          {#if world.weather}
            <section class="card">
              <div class="card-title">Sky &amp; Weather</div>
              {#if world.weather.current}
                <div class="kv">
                  <span class="k">Current Weather</span>
                  <button type="button" class="link-val" onclick={() => onDrillForm?.(world.weather.current.id)}>
                    {world.weather.current.editorId || world.weather.current.name} [{world.weather.current.id}]
                  </button>
                </div>
              {/if}
              {#if world.weather.last}
                <div class="kv">
                  <span class="k">Previous Weather</span>
                  <button type="button" class="link-val" onclick={() => onDrillForm?.(world.weather.last.id)}>
                    {world.weather.last.editorId || world.weather.last.name}
                  </button>
                </div>
              {/if}
              <div class="kv"><span class="k">Transition</span><span class="v mono">{Math.round((world.weather.transition ?? 0) * 100)}%</span></div>
              {#if world.weather.climate}
                <div class="kv"><span class="k">Climate</span><span class="v">{world.weather.climate.editorId || world.weather.climate.id}</span></div>
              {/if}
            </section>
          {/if}

          {#if world.time}
            <section class="card">
              <div class="card-title">Calendar &amp; Time</div>
              <div class="kv"><span class="k">Clock</span><span class="v mono hi">{fmtHour(world.time.hour)}</span></div>
              <div class="kv"><span class="k">Date</span><span class="v">{world.time.day} {world.time.month}, 4E {world.time.year}</span></div>
              <div class="kv"><span class="k">Timescale / Days</span><span class="v mono">{world.time.timescale}x · Day {world.time.daysPassed}</span></div>
            </section>
          {/if}
        {/if}
      {/if}
    </div>
    {#if scrollWin}
      <Scrollbar top={scrollWin.top} size={scrollWin.size} onseek={onSeek} />
    {/if}
  </div>
</aside>

<style>
  .inspector {
    position: relative;
    display: flex;
    flex-direction: column;
    height: 100%;
    background: var(--ls-term-plate);
    border: 0;
    border-radius: var(--ls-radius);
    box-shadow: var(--ls-elevation-high);
    overflow: visible;
  }

  .win-corner {
    position: absolute;
    top: calc(var(--uf) * -7);
    left: calc(var(--uf) * -7);
    width: calc(var(--uf) * 48);
    height: calc(var(--uf) * 48);
    pointer-events: none;
    z-index: 4;
  }

  .win-corner.far {
    top: auto;
    left: auto;
    right: calc(var(--uf) * -7);
    bottom: calc(var(--uf) * -7);
    transform: rotate(180deg);
  }

  :global(html[data-theme="regal"]) .win-corner,
  :global(html[data-theme="obsidian"]) .win-corner,
  :global(html[data-theme="frost"]) .win-corner,
  :global(html[data-theme="ostim"]) .win-corner {
    display: none;
  }

  .accent-bar {
    position: absolute;
    top: 0;
    left: 0;
    right: 0;
    z-index: 3;
    height: 1px;
    background: linear-gradient(90deg, rgba(255, 255, 255, .56), rgba(169, 212, 245, .28) 55%, rgba(255, 255, 255, .08));
    pointer-events: none;
  }

  .insp-foot {
    display: none;
    position: absolute;
    bottom: 0;
    left: 0;
    right: 0;
    z-index: 3;
    height: 1px;
    pointer-events: none;
  }

  .insp-ticks-top,
  .insp-ticks-bot {
    display: none;
    position: absolute;
    left: calc(var(--uf) * 5);
    right: calc(var(--uf) * 5);
    height: calc(var(--uf) * 16);
    pointer-events: none;
    z-index: 3;
  }

  :global(html[data-theme="regal"]) .accent-bar {
    height: calc(var(--u) * 6 + 1px);
    background:
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .22) 20%, rgba(var(--ls-ink-rgb), .95) 50%, rgba(var(--ls-ink-rgb), .22) 80%, rgba(var(--ls-ink-rgb), 0)) left top / 100% 1px no-repeat,
      linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0) 34%, rgba(var(--ls-ink-rgb), .3) 34%, rgba(var(--ls-ink-rgb), .42) 50%, rgba(var(--ls-ink-rgb), .3) 66%, rgba(var(--ls-ink-rgb), 0) 66%) left bottom / 100% 1px no-repeat;
  }

  :global(html[data-theme="regal"]) .insp-foot {
    display: block;
    background: linear-gradient(90deg, rgba(var(--ls-ink-rgb), 0), rgba(var(--ls-ink-rgb), .09) 25%, rgba(var(--ls-ink-rgb), .22) 50%, rgba(var(--ls-ink-rgb), .09) 75%, rgba(var(--ls-ink-rgb), 0));
  }

  :global(html[data-theme="regal"]) .inspector::before,
  :global(html[data-theme="regal"]) .inspector::after {
    content: '';
    position: absolute;
    top: calc(var(--u) * 6 - 2px);
    left: 34%;
    width: 5px;
    height: 5px;
    margin-left: -2px;
    border-radius: 50%;
    background: var(--ls-ink);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--lsreg-silver-rgb), .9);
    pointer-events: none;
    z-index: 4;
  }

  :global(html[data-theme="regal"]) .inspector::after {
    left: 66%;
    margin-left: -3px;
  }

  :global(html[data-theme="obsidian"]) .accent-bar {
    display: none;
  }

  :global(html[data-theme="obsidian"]) .insp-ticks-top {
    display: block;
    top: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left top / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right top / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right top / 1px 100% no-repeat;
  }

  :global(html[data-theme="obsidian"]) .insp-ticks-bot {
    display: block;
    bottom: calc(var(--uf) * 5);
    background:
      linear-gradient(#fff, #fff) left bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) left bottom / 1px 100% no-repeat,
      linear-gradient(#fff, #fff) right bottom / calc(var(--uf) * 16) 1px no-repeat,
      linear-gradient(#fff, #fff) right bottom / 1px 100% no-repeat;
  }

  :global(html[data-theme="frost"]) .accent-bar {
    height: 1px;
    background: var(--lsfr-edge-top);
  }

  :global(html[data-theme="frost"]) .inspector::before {
    content: '';
    position: absolute;
    top: 0;
    left: 0;
    bottom: 0;
    width: 1px;
    background: var(--lsfr-edge-side);
    pointer-events: none;
    z-index: 3;
  }

  :global(html[data-theme="ostim"]) .accent-bar,
  :global(html[data-theme="ostim"]) .insp-foot {
    display: block;
    height: calc(var(--uf) * 26);
  }

  :global(html[data-theme="ostim"]) .accent-bar {
    background: var(--lsos-clasp-top);
  }

  :global(html[data-theme="ostim"]) .insp-foot {
    background: var(--lsos-clasp-bot);
  }

  :global(html[data-theme="ostim"]) .accent-bar::before,
  :global(html[data-theme="ostim"]) .accent-bar::after,
  :global(html[data-theme="ostim"]) .insp-foot::before,
  :global(html[data-theme="ostim"]) .insp-foot::after {
    content: '';
    position: absolute;
    width: 4px;
    height: 4px;
    background: var(--lsos-pink);
    transform: rotate(45deg);
    box-shadow: 0 0 calc(var(--u) * 8) rgba(var(--lsos-pink-rgb), .9);
    pointer-events: none;
  }

  :global(html[data-theme="ostim"]) .accent-bar::before { top: calc(var(--uf) * 7); left: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .accent-bar::after { top: calc(var(--uf) * 7); right: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .insp-foot::before { bottom: calc(var(--uf) * 7); left: calc(var(--uf) * 7); }
  :global(html[data-theme="ostim"]) .insp-foot::after { bottom: calc(var(--uf) * 7); right: calc(var(--uf) * 7); }

  .head {
    flex: none;
    padding: calc(var(--u) * 16) calc(var(--u) * 20) calc(var(--u) * 11);
    background: var(--ls-term-bg-head);
    border-bottom: 1px solid var(--ls-term-border-soft);
  }

  :global(html[data-theme="regal"]) .head {
    padding-top: calc(var(--u) * 18);
  }

  :global(html[data-theme="ostim"]) .head {
    padding: calc(var(--u) * 20) calc(var(--u) * 24) calc(var(--u) * 12);
  }

  .head-top {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 6);
  }

  .kicker {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    letter-spacing: .2em;
    color: var(--ls-term-accent);
  }

  .head-btns {
    display: flex;
    align-items: center;
  }

  .chip-btn {
    margin-left: calc(var(--u) * 6);
    padding: calc(var(--u) * 3) calc(var(--u) * 8);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .chip-btn:hover,
  .chip-btn.accent {
    color: var(--ls-term-accent);
    border-color: var(--ls-term-border);
  }

  .form-title-row {
    display: flex;
    align-items: center;
  }

  .type-pill {
    flex: none;
    margin-right: calc(var(--u) * 8);
    padding: calc(var(--u) * 2) calc(var(--u) * 6);
    border: 1px solid var(--ls-term-border);
    border-radius: var(--ls-radius);
    background: rgba(var(--ls-term-accent-rgb), .12);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    font-weight: 600;
    color: var(--ls-term-accent);
  }

  .form-name {
    margin: 0;
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 20);
    font-weight: var(--ls-heading-weight);
    color: var(--ls-ink);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  :global(html[data-theme="regal"]) .form-name {
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--lsreg-silver-rgb), .42), 0 1px 2px rgba(0, 0, 0, .8);
  }

  :global(html[data-theme="ostim"]) .form-name {
    font-size: calc(var(--u) * 24);
    text-shadow: 0 0 calc(var(--u) * 16) rgba(var(--lsos-pink-rgb), .42), 0 1px 2px rgba(0, 0, 0, .85);
  }

  .id-strip {
    display: flex;
    flex-wrap: wrap;
    margin-top: calc(var(--u) * 7);
  }

  .id-chip {
    display: inline-flex;
    align-items: center;
    margin: 0 calc(var(--u) * 6) calc(var(--u) * 4) 0;
    padding: calc(var(--u) * 2) calc(var(--u) * 7);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    cursor: pointer;
  }

  .id-chip:hover {
    border-color: var(--ls-term-accent);
  }

  .id-lbl {
    color: var(--ls-term-dim);
    margin-right: calc(var(--u) * 5);
    font-size: calc(var(--u) * 10.5);
  }

  .id-val {
    color: var(--ls-term-formid);
  }

  .id-chip.edid .id-val {
    color: var(--ls-term-fg);
    max-width: calc(var(--u) * 220);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .mod-line {
    margin-top: calc(var(--u) * 4);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .mod-lbl {
    color: var(--ls-term-dim);
    margin-right: calc(var(--u) * 6);
  }

  .mod-val {
    color: var(--ls-term-accent);
  }

  .mod-orig {
    color: var(--ls-term-dim);
    margin-left: calc(var(--u) * 5);
  }

  .quick-actions {
    display: flex;
    flex-wrap: wrap;
    margin-top: calc(var(--u) * 8);
  }

  .act-btn {
    margin: 0 calc(var(--u) * 5) calc(var(--u) * 4) 0;
    padding: calc(var(--u) * 4) calc(var(--u) * 9);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-raised);
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .act-btn:hover {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  .act-btn.accent {
    border-color: var(--ls-term-border);
    color: var(--ls-term-accent);
    background: rgba(var(--ls-term-accent-rgb), .12);
  }

  .no-ref {
    padding: calc(var(--u) * 8) 0 calc(var(--u) * 4);
  }

  .no-ref-title {
    font-family: var(--ls-font-display);
    font-size: calc(var(--u) * 18);
    color: var(--ls-ink-2);
  }

  .no-ref-sub {
    margin-top: calc(var(--u) * 3);
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-dim);
  }

  .tab-bar {
    flex: none;
    display: flex;
    background: var(--ls-term-bg-deep);
    border-bottom: 1px solid var(--ls-term-border-soft);
    padding: 0 calc(var(--u) * 6);
  }

  .tab {
    flex: 1;
    padding: calc(var(--u) * 9) calc(var(--u) * 4);
    border: 0;
    border-bottom: 2px solid transparent;
    background: transparent;
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    letter-spacing: .06em;
    text-transform: uppercase;
    cursor: pointer;
    white-space: nowrap;
  }

  .tab:hover {
    color: var(--ls-term-fg);
  }

  .tab.active {
    color: var(--ls-ink);
    border-bottom-color: var(--ls-term-accent);
    background: var(--ls-wash-soft);
  }

  .body-wrap {
    flex: 1;
    min-height: 0;
    display: flex;
    padding: calc(var(--u) * 8) calc(var(--u) * 4) calc(var(--u) * 8) calc(var(--u) * 10);
  }

  .body {
    flex: 1;
    min-height: 0;
    overflow: hidden;
    padding-right: calc(var(--u) * 6);
  }

  .card {
    margin-bottom: calc(var(--u) * 10);
    padding: calc(var(--u) * 10) calc(var(--u) * 11);
    background: var(--ls-term-bg-raised);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
  }

  .card-title {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    font-weight: 600;
    letter-spacing: .16em;
    text-transform: uppercase;
    color: var(--ls-term-accent);
    margin-bottom: calc(var(--u) * 7);
  }

  .card-head-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: calc(var(--u) * 7);
  }

  .card-head-row .card-title {
    margin-bottom: 0;
  }

  .kv {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    padding: calc(var(--u) * 3) 0;
    border-bottom: 1px solid rgba(255, 255, 255, .04);
    font-size: calc(var(--u) * 13);
  }

  .kv:last-child {
    border-bottom: 0;
  }

  .k {
    flex: none;
    margin-right: calc(var(--u) * 10);
    color: var(--ls-term-dim);
    font-family: var(--ls-font);
  }

  .v {
    text-align: right;
    color: var(--ls-term-fg);
    font-family: var(--ls-font);
    word-break: break-word;
  }

  .v.mono {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
  }

  .v.hi,
  .hi {
    color: var(--ls-term-accent);
  }

  .dim {
    color: var(--ls-term-dim);
  }

  .link-val {
    border: 0;
    background: transparent;
    padding: 0;
    text-align: right;
    color: var(--ls-term-formid);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    text-decoration: underline;
    cursor: pointer;
    word-break: break-word;
  }

  .link-val:hover {
    color: var(--ls-term-accent);
  }

  .chain-lbl {
    margin-top: calc(var(--u) * 7);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    color: var(--ls-term-dim);
  }

  .chain {
    display: flex;
    flex-wrap: wrap;
    margin-top: calc(var(--u) * 4);
  }

  .chain-item {
    margin: 0 calc(var(--u) * 4) calc(var(--u) * 4) 0;
    padding: calc(var(--u) * 2) calc(var(--u) * 6);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    color: var(--ls-term-dim);
  }

  .chain-item.winner {
    border-color: var(--ls-term-border);
    color: var(--ls-term-accent);
  }

  .flag {
    display: inline-block;
    margin-left: calc(var(--u) * 4);
    padding: 0 calc(var(--u) * 5);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 10.5);
    color: var(--ls-term-fg);
  }

  .flag.hi {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  .flag.warn {
    border-color: var(--ls-term-warn);
    color: var(--ls-term-warn);
  }

  .flag.err {
    border-color: var(--ls-term-error);
    color: var(--ls-term-error);
  }

  .path-box {
    display: block;
    width: 100%;
    text-align: left;
    padding: calc(var(--u) * 6) calc(var(--u) * 8);
    margin-bottom: calc(var(--u) * 6);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    word-break: break-all;
    cursor: pointer;
  }

  .path-box:hover {
    border-color: var(--ls-term-accent);
  }

  .kw-list {
    display: flex;
    flex-wrap: wrap;
  }

  .kw-chip {
    margin: 0 calc(var(--u) * 5) calc(var(--u) * 5) 0;
    padding: calc(var(--u) * 2) calc(var(--u) * 7);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    cursor: pointer;
  }

  .kw-chip:hover {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
  }

  .vital-bars {
    margin-bottom: calc(var(--u) * 8);
  }

  .vital {
    display: flex;
    align-items: center;
    margin-bottom: calc(var(--u) * 5);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
  }

  .vl {
    width: calc(var(--u) * 28);
    color: var(--ls-term-dim);
  }

  .vtrack {
    flex: 1;
    height: calc(var(--u) * 8);
    background: var(--ls-term-bg-deep);
    border: 1px solid var(--ls-term-border-soft);
    margin: 0 calc(var(--u) * 8);
  }

  .vfill {
    height: 100%;
  }

  .vital.hp .vfill { background: var(--ls-health); }
  .vital.mp .vfill { background: var(--ls-magicka); }
  .vital.sp .vfill { background: var(--ls-stamina); }

  .vn {
    min-width: calc(var(--u) * 78);
    text-align: right;
    color: var(--ls-term-fg);
  }

  .sub-tabs {
    display: flex;
    flex-wrap: wrap;
    margin-bottom: calc(var(--u) * 8);
  }

  .sub-tab {
    margin: 0 calc(var(--u) * 4) calc(var(--u) * 4) 0;
    padding: calc(var(--u) * 4) calc(var(--u) * 8);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    cursor: pointer;
  }

  .sub-tab.active {
    border-color: var(--ls-term-accent);
    color: var(--ls-term-accent);
    background: rgba(var(--ls-term-accent-rgb), .12);
  }

  .pill-row {
    display: flex;
    flex-wrap: wrap;
    margin-bottom: calc(var(--u) * 6);
  }

  .pill {
    margin: 0 calc(var(--u) * 4) calc(var(--u) * 4) 0;
    padding: calc(var(--u) * 2) calc(var(--u) * 7);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-dim);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    cursor: pointer;
  }

  .pill.active {
    background: var(--ls-term-accent);
    color: var(--ls-term-btn-ink);
    border-color: var(--ls-term-accent);
    font-weight: 600;
  }

  .mini-filter,
  .full-filter {
    padding: calc(var(--u) * 5) calc(var(--u) * 8);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    color: var(--ls-term-fg);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    outline: none;
  }

  .mini-filter {
    width: calc(var(--u) * 120);
  }

  .full-filter {
    display: block;
    width: 100%;
    box-sizing: border-box;
    margin-bottom: calc(var(--u) * 8);
  }

  .mini-filter:focus,
  .full-filter:focus {
    border-color: var(--ls-term-accent);
  }

  .av-head,
  .av-row {
    display: grid;
    grid-template-columns: 1fr calc(var(--u) * 52) calc(var(--u) * 52) calc(var(--u) * 52);
    padding: calc(var(--u) * 3) 0;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
  }

  .av-head {
    color: var(--ls-term-dim);
    border-bottom: 1px solid var(--ls-term-border-soft);
    margin-bottom: calc(var(--u) * 3);
  }

  .av-head span:not(:first-child),
  .av-num {
    text-align: right;
  }

  .av-row {
    border-bottom: 1px solid rgba(255, 255, 255, .03);
    color: var(--ls-term-fg);
  }

  .av-name {
    font-family: var(--ls-font);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .item-row {
    display: block;
    width: 100%;
    text-align: left;
    padding: calc(var(--u) * 6) calc(var(--u) * 8);
    margin-bottom: calc(var(--u) * 4);
    border: 1px solid rgba(255, 255, 255, .05);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
    cursor: pointer;
  }

  .item-row:hover {
    border-color: var(--ls-term-accent);
  }

  .item-top {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
  }

  .item-name {
    display: inline-flex;
    align-items: center;
    min-width: 0;
    font-family: var(--ls-font);
    font-size: calc(var(--u) * 14);
    color: var(--ls-ink);
    white-space: nowrap;
    margin-right: calc(var(--u) * 8);
  }

  .item-label {
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
  }

  .item-name.read .item-label {
    opacity: .62;
  }

  .read-eye {
    display: inline-flex;
    align-items: center;
    flex: none;
    margin-left: calc(var(--u) * 6);
    color: var(--ls-mute);
    opacity: .85;
  }

  .item-name.enchanted { color: var(--ls-enchanted); }
  .item-name.warn { color: var(--ls-term-warn); }

  .item-badge,
  .rank-pill {
    flex: none;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    color: var(--ls-term-accent);
  }

  .item-sub {
    margin-top: calc(var(--u) * 2);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
    color: var(--ls-term-dim);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .inv-row {
    display: flex;
    align-items: stretch;
    margin-bottom: calc(var(--u) * 4);
    border: 1px solid rgba(255, 255, 255, .05);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
  }

  .inv-row.equipped {
    border-left: 2px solid var(--ls-term-accent);
  }

  .inv-main {
    flex: 1;
    min-width: 0;
    text-align: left;
    padding: calc(var(--u) * 6) calc(var(--u) * 8);
    border: 0;
    background: transparent;
    cursor: pointer;
  }

  .inv-main:hover .item-name {
    color: var(--ls-term-accent);
  }

  .eq-dot {
    color: var(--ls-term-accent);
    margin-right: calc(var(--u) * 4);
    font-size: calc(var(--u) * 11);
  }

  .give-btn {
    flex: none;
    padding: 0 calc(var(--u) * 10);
    border: 0;
    border-left: 1px solid var(--ls-term-border-soft);
    background: rgba(var(--ls-term-accent-rgb), .08);
    color: var(--ls-term-accent);
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12);
    font-weight: 600;
    cursor: pointer;
  }

  .give-btn:hover {
    background: rgba(var(--ls-term-accent-rgb), .22);
  }

  .script-block {
    margin-bottom: calc(var(--u) * 6);
    border: 1px solid var(--ls-term-border-soft);
    border-radius: var(--ls-radius);
    background: var(--ls-term-bg-deep);
  }

  .script-head {
    display: flex;
    align-items: center;
    width: 100%;
    text-align: left;
    padding: calc(var(--u) * 7) calc(var(--u) * 9);
    border: 0;
    background: transparent;
    color: var(--ls-ink);
    cursor: pointer;
  }

  .script-caret {
    color: var(--ls-term-accent);
    margin-right: calc(var(--u) * 6);
    font-family: var(--ls-font-mono);
  }

  .script-name {
    flex: 1;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 13);
    color: var(--ls-term-accent-2);
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .script-meta {
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11);
    color: var(--ls-term-dim);
  }

  .script-vars {
    padding: calc(var(--u) * 6) calc(var(--u) * 10) calc(var(--u) * 8);
    border-top: 1px solid var(--ls-term-border-soft);
  }

  .var-row {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    padding: calc(var(--u) * 2) 0;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 11.5);
  }

  .var-name {
    color: var(--ls-term-fg);
    margin-right: calc(var(--u) * 6);
  }

  .var-type {
    color: var(--ls-term-dim);
    font-size: calc(var(--u) * 10.5);
    margin-right: auto;
  }

  .var-val {
    color: var(--ls-term-accent);
    text-align: right;
    word-break: break-all;
  }

  .empty-msg {
    padding: calc(var(--u) * 14) calc(var(--u) * 6);
    text-align: center;
    font-family: var(--ls-font-mono);
    font-size: calc(var(--u) * 12.5);
    color: var(--ls-term-dim);
  }
</style>
