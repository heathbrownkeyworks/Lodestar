// Writes fixtures/mcm.json: the mod configuration menu's scenarios. The typical list is the mods with a Mod
// Configuration menu in Heath's own setup (D:\Nordic Souls\mods, read on 2026-11-24: MCM Helper configs and
// scripts that extend SKI_ConfigBase), with their names and pages as the game shows them once it has
// translated the "$" keys. The stress list is made from a fixed seed, so every run writes the same file.
//
// Each mod also carries a `menu`: what its script builds on each page and what choosing an option does, for the
// harness to stand in for the script (src/menus/mcm.js reads it). Where it comes from:
//   - MCM Helper mods: their config.json, values from the defaults in their settings.ini (and the player's
//     MCM\Settings\<name>.ini over them), every "$" key translated through the mod's _english.txt.
//   - Thieves Guild Requirements, A Horse's Life, DynDOLOD and QuickLoot IE: written here by hand from their
//     decompiled scripts (build/mcm-survey/psc), with the texts the scripts add; values marked "invented" are.
//   - Every other mod: a small menu made up here from a seed.
// The logos are PNGs made by tools/mcm-survey/logos.py into ../mcm-art/ (not committed); their sizes are read
// from the PNGs. Without the mods folder (another machine) the menus of the real mods are taken from the last
// mcm.json, so the file comes out the same.
//   node fixtures/build/mcm.mjs
import { existsSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const MODS = 'D:/Nordic Souls/mods';
const out = fileURLToPath(new URL('../mcm.json', import.meta.url));
const art = fileURLToPath(new URL('../../mcm-art/', import.meta.url));
const offline = !existsSync(MODS);
const previous = existsSync(out) ? JSON.parse(readFileSync(out, 'utf8')) : null;
const previousMods = previous?.scenarios?.typical?.data?.state?.mods ?? [];

// ---------------------------------------------------------------------------------------------------------------
// Reading the mods' files

// A path under a folder, whatever the case of its letters (mods write MCM\config, interface\translations...).
function find(base, inner) {
  let here = base;
  for (const part of inner.split('/')) {
    if (!existsSync(here)) return null;
    const match = readdirSync(here).find((name) => name.toLowerCase() === part.toLowerCase());
    if (!match) return null;
    here = join(here, match);
  }
  return here;
}

// A translation file: UTF-16 with a byte order mark, or UTF-8. Lines are "$KEY<tab>Text"; keys match in any case.
function translations(...files) {
  const map = new Map();
  for (const file of files.filter(Boolean)) {
    const bytes = readFileSync(file);
    const text = bytes[0] === 0xff && bytes[1] === 0xfe ? bytes.toString('utf16le').slice(1) : bytes.toString('utf8').replace(/^\uFEFF/, '');
    for (const line of text.split(/\r?\n/)) {
      const tab = line.indexOf('\t');
      if (!line.startsWith('$') || tab < 0) continue;
      map.set(line.slice(0, tab).trim().toLowerCase(), line.slice(tab + 1).replace(/\\n/g, '\n'));
    }
  }
  return map;
}

// The mod's English translation files in its Interface\Translations.
function englishOf(folder) {
  const dir = find(folder, 'Interface/Translations');
  if (!dir) return [];
  return readdirSync(dir).filter((f) => /_english\.txt$/i.test(f)).sort().map((f) => join(dir, f));
}

// SkyUI's translation of a text: "$KEY" is looked up; "$KEY{arg}" looks up "$KEY{}" and puts arg in the braces.
// A key with no translation stays as it is, as the game shows it.
const translator = (map) => (text) => {
  if (typeof text !== 'string' || !text.startsWith('$')) return text;
  const withArg = /^(\$[^{]*)\{(.*)\}$/s.exec(text);
  if (withArg) {
    const found = map.get(`${withArg[1]}{}`.toLowerCase());
    if (found !== undefined) return found.replace('{}', withArg[2]);
  }
  return map.get(text.toLowerCase()) ?? text;
};

// An MCM Helper settings file: "[Section] key=value", read as "key:section" (lower case) to the raw value.
function ini(file) {
  const values = new Map();
  if (!file || !existsSync(file)) return values;
  let section = '';
  for (const raw of readFileSync(file, 'utf8').replace(/^\uFEFF/, '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith(';') || line.startsWith('#')) continue;
    const head = /^\[(.*)\]$/.exec(line);
    if (head) section = head[1].trim();
    else if (line.includes('=')) {
      const at = line.indexOf('=');
      values.set(`${line.slice(0, at).trim()}:${section}`.toLowerCase(), line.slice(at + 1).trim());
    }
  }
  return values;
}

// A PNG's size, from its header.
function pngSize(file) {
  const head = readFileSync(file).subarray(16, 24);
  return { width: head.readUInt32BE(0), height: head.readUInt32BE(4) };
}

// The logos, by the path the script gives LoadCustomContent (lower case, forward slashes), to the PNG
// tools/mcm-survey/logos.py makes of each.
const pngs = {
  'thievesguildreq/tgrtitle.dds': 'TGRTitle.png',
  'ahl/ahlsplash.dds': 'AHLSplash.png',
  'dyndolod/dyndolod.dds': 'DynDOLOD.png',
  'heelsfix/logo446.dds': 'HeelsFixLogo.png',
  'fertilitymode/logo.dds': 'FertilityModeLogo.png',
};

// A logo as the fixture gives it. A .swf has no picture the browser can show: no url.
function logo(source) {
  const key = source.replace(/\\/g, '/').toLowerCase();
  const png = pngs[key];
  if (!png) return { url: null, width: 0, height: 0, source };
  const url = `/mcm-art/${png}`;
  if (existsSync(join(art, png))) return { url, ...pngSize(join(art, png)), source };
  const known = previousMods.flatMap((m) => Object.values(m.menu?.pages ?? {})).find((p) => p.logo?.url === url);
  if (known) return known.logo;
  throw new Error(`${url} is missing: run py -3 tools/mcm-survey/logos.py`);
}

// ---------------------------------------------------------------------------------------------------------------
// MCM Helper menus, from config.json

// Plausible values for options whose value lives in a script or a global rather than a settings file
// (invented): Hotkey Reminder's six preset colours, and the rest by type.
const inventedColors = [0xd4af37, 0xc0392b, 0x2e86c1, 0x27ae60, 0x8e44ad, 0xecf0f1];

function helperMod(folder) {
  const base = join(MODS, folder);
  const configDir = find(base, 'MCM/Config');
  const name = readdirSync(configDir).find((d) => find(join(configDir, d), 'config.json'));
  const config = JSON.parse(readFileSync(find(join(configDir, name), 'config.json'), 'utf8').replace(/^\uFEFF/, ''));
  const tr = translator(translations(...englishOf(base)));
  const defaults = ini(find(join(configDir, name), 'settings.ini'));
  const player = ini(find(base, `MCM/Settings/${config.modName}.ini`));
  let colors = 0;

  // A control's value and default: from the settings files for a mod setting ("iName:Section", its first
  // letter its type), else the config's defaultValue, else invented.
  function valueOf(c) {
    const vo = c.valueOptions ?? {};
    const id = (c.id ?? '').toLowerCase();
    const parse = (raw) => {
      if (raw === undefined) return undefined;
      const kind = id.split(':')[0][0];
      if (kind === 'b') return raw === '1' || raw.toLowerCase() === 'true';
      if (kind === 'i') return parseInt(raw, 10);
      if (kind === 'f') return parseFloat(raw);
      return raw;
    };
    if (vo.sourceType?.startsWith('ModSetting') && id) {
      const def = parse(defaults.get(id)) ?? vo.defaultValue;
      const now = parse(player.get(id)) ?? def;
      if (now !== undefined) return { value: now, def: def ?? now };
    }
    if (vo.defaultValue !== undefined) return { value: vo.defaultValue, def: vo.defaultValue };
    const made = c.type === 'color' ? inventedColors[colors++ % inventedColors.length] : { toggle: true, hiddenToggle: true, slider: vo.min ?? 0, keymap: 18, enum: 0, stepper: 0, menu: 0, input: '' }[c.type];
    return { value: made ?? vo.value ?? '', def: made ?? '' };
  }

  // groupControl: a toggle (shown or hidden) that other controls hang on; groupCondition: which must be on.
  // MCM Helper disables a control whose condition fails (or hides it, or leaves it out, by groupBehavior).
  const groups = new Map();
  const pagesOf = config.pages ?? [];
  for (const c of [...(config.content ?? []), ...pagesOf.flatMap((p) => p.content ?? [])]) {
    if ((c.type === 'toggle' || c.type === 'hiddenToggle') && c.groupControl !== undefined) groups.set(c.groupControl, !!valueOf(c).value);
  }
  const holds = (cond) => {
    if (typeof cond === 'number') return groups.get(cond) ?? true;
    if (Array.isArray(cond)) return cond.every(holds);
    if (cond?.AND) return [].concat(cond.AND).every(holds);
    if (cond?.OR) return [].concat(cond.OR).some(holds);
    if (cond && 'NOT' in cond) return !holds(cond.NOT);
    return true;
  };

  function items(content) {
    const list = [];
    for (const c of content ?? []) {
      if (c.type === 'hiddenToggle' || c.type === 'image') continue;
      let flags = 0;
      if (c.groupCondition !== undefined && !holds(c.groupCondition)) {
        const how = c.groupBehavior ?? 'disable';
        if (how === 'skip') continue;
        flags = how === 'hide' ? 2 : 1;
      }
      if (c.position !== undefined) list.push({ at: c.position });
      const vo = c.valueOptions ?? {};
      const text = tr(c.text ?? '');
      let item;
      if (c.type === 'empty') item = { type: 'empty' };
      else if (c.type === 'header') item = { type: 'header', text };
      else if (c.type === 'text') item = { type: 'text', text, value: tr(String(vo.value ?? valueOf(c).value ?? '')) };
      else if (c.type === 'toggle') item = { type: 'toggle', text, value: !!valueOf(c).value };
      else if (c.type === 'slider') {
        const { value, def } = valueOf(c);
        item = { type: 'slider', text, value: Number(value), format: tr(vo.formatString ?? '{0}'), min: vo.min ?? 0, max: vo.max ?? 100, interval: vo.step ?? 1, default: Number(def) };
      } else if (c.type === 'enum' || c.type === 'stepper' || c.type === 'menu') {
        const options = (vo.options ?? []).map(tr);
        const shown = (vo.shortNames ?? vo.options ?? []).map(tr);
        const { value, def } = valueOf(c);
        const index = (v) => (typeof v === 'number' ? v : Math.max(0, (vo.options ?? []).indexOf(v)));
        item = { type: 'menu', text, value: shown[index(value)] ?? '', options, default: index(def) };
      } else if (c.type === 'keymap') item = { type: 'keymap', text, value: Number(valueOf(c).value), unmap: true };
      else if (c.type === 'color') {
        const { value, def } = valueOf(c);
        item = { type: 'color', text, value: Number(value), default: Number(def) };
      } else if (c.type === 'input') item = { type: 'input', text, value: String(valueOf(c).value ?? '') };
      else continue;
      if (c.help && item.type !== 'header' && item.type !== 'empty') item.info = tr(c.help);
      if (flags) item.flags = flags;
      list.push(item);
    }
    return list;
  }

  const fill = (mode) => (mode === 'topToBottom' ? 'top' : 'left');
  const pages = {};
  const opening = { fill: fill(config.cursorFillMode) };
  if (config.customContent?.source) opening.logo = logo(config.customContent.source);
  opening.options = items(config.content);
  pages[''] = opening;
  const names = [];
  for (const page of pagesOf) {
    const pageName = tr(page.pageDisplayName);
    names.push(pageName);
    pages[pageName] = { fill: fill(page.cursorFillMode ?? config.cursorFillMode), options: items(page.content) };
  }
  return { name: tr(config.displayName ?? config.modName), pages: names, menu: { pages } };
}

// ---------------------------------------------------------------------------------------------------------------
// Menus written by hand from their scripts

// Thieves Guild Requirements SE (tgr_mcmscript.psc). Values from its Settings Loader's settings.ini; the ranges
// from its OnOptionSliderOpen.
function thievesGuild() {
  const loader = join(MODS, 'Thieves Guild Requirements SE - Settings Loader');
  const tr = translator(translations(...englishOf(loader)));
  const set = ini(find(loader, 'MCM/Config/Thieves Guild Requirements/settings.ini'));
  const num = (key) => Number(set.get(key.toLowerCase()));
  const yes = (key) => set.get(key.toLowerCase()) === '1';
  const slider = (text, key, min, max, interval, info, format = '{0}') => ({ type: 'slider', text: tr(text), value: num(key), format, min, max, interval, default: num(key), info: tr(info) });
  const toggle = (text, key, info) => ({ type: 'toggle', text: tr(text), value: yes(key), info: tr(info) });
  const header = (text) => ({ type: 'header', text: tr(text) });
  const empty = { type: 'empty' };
  const trophies = [5, 15, 25, 35, 45, 55, 75, 125];
  const trophy = (n) => slider(`$TGREQ_Trophy0${n}`, `iTGRTrophy0${n}GV:TrophyRequirements`, n === 1 ? 1 : trophies[n - 2] + 1, n === 8 ? 500 : trophies[n] - 1, 1, `$TGREQ_DescTrophy0${n}`);
  const locations = ['$TGREQ_Vanilla', '$TGREQ_AlternateA', '$TGREQ_AlternateB', '$TGREQ_Random'].map(tr);
  const pages = {
    '': { fill: 'left', logo: logo('ThievesGuildReq/TGRTitle.dds'), options: [] },
    [tr('$TGREQ_Main')]: {
      fill: 'top',
      options: [
        header('$TGREQ_ReqBeginMainQuest'),
        slider('$TGREQ_SneakSkill', 'iSneakVal:ReqBeginMainQuest', 0, 100, 1, '$TGREQ_DescSneakSkill01'),
        slider('$TGREQ_PocketsPicked', 'iPocketsVal:ReqBeginMainQuest', 0, 200, 5, '$TGREQ_DescPocketsPicked01'),
        slider('$TGREQ_ItemsStolen', 'iItemsStolenVal:ReqBeginMainQuest', 0, 2000, 25, '$TGREQ_DescItemsStolen01'),
        empty,
        header('$TGREQ_ReqBeginThirdQuest'),
        slider('$TGREQ_RadiantJobs', 'iRadiant03Val:ReqBeginThirdQuest', 0, 100, 1, '$TGREQ_DescRadiantJobs03'),
        toggle('$TGREQ_Randomize', 'bRadiant03RandGV:ReqBeginThirdQuest', '$TGREQ_DescRadiantJobsRandom'),
        slider('$TGREQ_SneakSkill', 'iSneakSkill03Val:ReqBeginThirdQuest', 0, 100, 1, '$TGREQ_DescSneakSkill03'),
        slider('$TGREQ_PickpocketSkill', 'iPickSkill03Val:ReqBeginThirdQuest', 0, 100, 1, '$TGREQ_DescPickpocketSkill03'),
        slider('$TGREQ_LockpickingSkill', 'iLockSkill03Val:ReqBeginThirdQuest', 0, 100, 1, '$TGREQ_DescLockpickingSkill03'),
        { at: 1 },
        { type: 'text', text: tr('$TGREQ_RadiantJobs:'), value: '7' }, // TGRMasterTotal: invented
        empty, empty, empty, empty,
        header('$TGREQ_ReqBeginFourthQuest'),
        slider('$TGREQ_RadiantJobs', 'iRadiant04Val:ReqBeginFourthQuest', 0, 100, 1, '$TGREQ_DescRadiantJobs04'),
        toggle('$TGREQ_Randomize', 'bRadiant04RandGV:ReqBeginFourthQuest', '$TGREQ_DescRadiantJobsRandom'),
        slider('$TGREQ_SneakSkill', 'iSneakSkill04Val:ReqBeginFourthQuest', 0, 100, 1, '$TGREQ_DescSneakSkill04'),
        slider('$TGREQ_PickpocketSkill', 'iPickSkill04Val:ReqBeginFourthQuest', 0, 100, 1, '$TGREQ_DescPickpocketSkill04'),
        slider('$TGREQ_LockpickingSkill', 'iLockSkill04Val:ReqBeginFourthQuest', 0, 100, 1, '$TGREQ_DescLockpickingSkill04'),
      ],
    },
    [tr('$TGREQ_Radiant')]: {
      fill: 'top',
      options: [
        { at: 0 },
        header('$TGREQ_RadiantJobOptions'),
        // Shown when Taking Care of Business is installed (assumed here).
        toggle('$TGREQ_FocusRadiantDialogue', 'bFocusRadiantsDialogue:RadiantJobOptions', '$TGREQ_DescFocusRadiantsDialogue'),
        toggle('$TGREQ_RadiantJobsConcurrent', 'bAllRadiantsConcurrent:RadiantJobOptions', '$TGREQ_DescAllRadiantsConcurrent'),
        slider('$TGREQ_BedlamJob', 'iBedlamVal:RadiantJobOptions', 50, 5000, 50, '$TGREQ_DescBedlamAmount'),
        empty,
        header('$TGREQ_CityInfluenceQuests'),
        slider('$TGREQ_Markarth', 'iMarkarthVal:CityInfluenceQuests', 1, 30, 1, '$TGREQ_DescRadiantJobsMarkarth'),
        slider('$TGREQ_Solitude', 'iSolitudeVal:CityInfluenceQuests', 1, 30, 1, '$TGREQ_DescRadiantJobsSolitude'),
        slider('$TGREQ_Whiterun', 'iWhiterunVal:CityInfluenceQuests', 1, 30, 1, '$TGREQ_DescRadiantJobsWhiterun'),
        slider('$TGREQ_Windhelm', 'iWindhelmVal:CityInfluenceQuests', 1, 30, 1, '$TGREQ_DescRadiantJobsWindhelm'),
        toggle('$TGREQ_Randomize', 'bCityRandGV:CityInfluenceQuests', '$TGREQ_DescRadiantJobsCityRandom'),
        { at: 1 },
        header('$TGREQ_TrophyRequirements'),
        ...[1, 2, 3, 4, 5, 6, 7, 8].map(trophy),
      ],
    },
    [tr('$TGREQ_Misc')]: {
      fill: 'top',
      options: [
        { at: 0 },
        header('$TGREQ_UnusualGems'),
        slider('$TGREQ_GemsSellPrice', 'iGemCostVal:StonesofBarenziah', 50, 500, 50, '$TGREQ_DescCrownGemsCost'),
        slider('$TGREQ_GemsBuyMultiple', 'iGemCostMult:StonesofBarenziah', 5, 20, 1, '$TGREQ_DescCrownGemsMult', 'x {0}'),
        toggle('$TGREQ_QuestUnlocked', 'bTGRCrownGemsQuestUnlocked:StonesofBarenziah', '$TGREQ_DescGemsQuestUnlock'),
        { type: 'menu', text: tr('$TGREQ_Locations'), value: locations[num('iGemLocSelection:StonesofBarenziah')], options: locations, default: 0, info: tr('$TGREQ_DescGemsLocation') },
        toggle('$TGREQ_QuestMarkers', 'bTGRCrownGemMarkers:StonesofBarenziah', '$TGREQ_DescGemsQuestMarkers'),
        toggle('$TGREQ_MarkAsStealing', 'bTGRCrownGemIsStealing:StonesofBarenziah', '$TGREQ_DescGemsStealing'),
        empty,
        header('$TGREQ_Shadowmarks'),
        toggle('$TGREQ_RequireCityQuest', 'bRequireCityGV:Shadowmarks', '$TGREQ_DescRequireCityQuest'),
        toggle('$TGREQ_UseLootMark', 'bUseLootMarkGV:Shadowmarks', '$TGREQ_DescUseLootMark'),
        { at: 1 },
        header('$TGREQ_OtherOptions'),
        { type: 'text', text: tr('$TGREQ_ResetMjoll'), value: '', info: tr('$TGREQ_DescResetMjoll'), cycle: ['', tr('$TGREQ_ResetDone')] },
      ],
    },
    [tr('$Maintenance_Page')]: {
      fill: 'top',
      options: [
        header('$AutoloadSettings_Header'),
        { ...toggle('$Enabled', 'bEnabled:Maintenance', '$EnabledMaintenance_Help'), state: 'AutoloadST' },
        { ...slider('$LoadingDelay', 'iLoadingDelay:Maintenance', 0, 30, 1, '$LoadingDelayMaintenance_Help'), state: 'LoadingDelayST' },
        // The script asks with ShowMessage (its own question is a warning on a radiant-jobs toggle); here loading
        // asks the mod's own "Are you sure?" first, then rebuilds the page.
        { type: 'text', text: tr('$LoadSettings'), value: '', info: tr('$LoadSettingsMaintenance_Help'), state: 'LoadSettingsST', ask: tr('$TGREQ_FISSConfirmLoad'), reset: true },
        { type: 'text', text: tr('$ResetSettings'), value: '', info: tr('$ResetSettingsMaintenance_Help'), state: 'ResetSettingsST', reset: true },
        { ...toggle('$LoadSettingsonReload', 'bLoadSettingsonReload:Maintenance', '$LoadSettingsonReloadMaintenance_Help'), state: 'LoadSettingsonReloadST' },
        { ...toggle('$Verbose', 'bVerbose:Maintenance', '$VerboseMaintenance_Help'), state: 'VerboseST' },
      ],
    },
  };
  return { name: tr('$TGREQ_ThievesGuildRequirements'), pages: Object.keys(pages).slice(1), menu: { pages } };
}

// A Horse's Life (ahlcontrollermcm.psc). No translation file: the script writes its texts, coloured headings
// included, straight into the options. The pages, the recall modes, the coats and the trait categories are the
// properties its plugin sets; the values are invented (one horse owned, needs on).
function horsesLife() {
  const gold = (s) => `<font color='#b9a132'>${s}</font>`;
  const heading = (s) => ({ type: 'text', text: gold(s), value: '' });
  const empty = { type: 'empty' };
  const toggle = (text, value) => ({ type: 'toggle', text, value });
  const text = (t, value, flags) => ({ type: 'text', text: t, value, ...(flags ? { flags } : {}) });
  const slider = (t, value, format, min, max, interval) => ({ type: 'slider', text: t, value, format, min, max, interval, default: value });
  const keymap = (t, value) => ({ type: 'keymap', text: t, value, unmap: true });
  const stat = (base, now) => `${base}<font color='#D1BD3B'> (${now})</font>`;
  const recall = ['Disabled', 'Manual', 'Automatic', 'Hyrbid'];
  const coats = ['Black ', 'Black & White', 'Black Spotted', 'Blue Roan', 'Chestnut Sabino', 'Chestnut Sabino (White)', 'Dapple', 'Dun', 'Dun (White)', 'Grey', 'Pangare', 'Pangare (White)', 'Piebald', 'Piebald (White)', 'White '];
  const traits = ['Stats', 'Emotional', 'Needs', 'Special'];
  const pages = {
    '': { fill: 'left', logo: logo('AHL/AHLSplash.dds'), options: [] },
    Features: {
      fill: 'left',
      options: [
        heading('Interface'), heading('Management'),
        toggle('Tutorials', true), toggle('Commands', true),
        toggle('Notifications', true), toggle('Names', true),
        toggle('Inventory', true), toggle('Teleport', false),
        empty, empty,
        heading('Behaviour'), heading('Needs'),
        toggle('Animations', true), toggle('Diseases', false),
        { type: 'menu', text: 'Recall', value: 'Hyrbid', options: recall, default: 1 },
        toggle('Happiness', true),
        toggle('Wild Horses', true), toggle('Hunger', true),
        empty, toggle("Hooves Maint'", true),
      ],
    },
    Configuration: {
      fill: 'left',
      options: [
        heading('Hotkeys'), heading('Management'),
        keymap('Commands Key', 0x2f), slider('Inventory Capacity', 150, '{0} lbs', 0, 500, 10),
        keymap('Horse Ride Key', -1), slider('Horse Cost Modifier', 100, '{0} Septims', 0, 500, 10),
        keymap('Horse Recall Key', 0x13), slider('Steal Bounty', 50, '{0} Septims', 0, 1000, 10),
        keymap('Horse Claim Key', -1), empty,
        empty, empty,
        heading('Behaviour'), heading('Needs'),
        slider('Affinity Chance', 20, '{0}%', 0, 100, 1), slider('Happiness Rate', 5, '{0} Points', 1, 20, 1),
        slider('Patience (Wait Time)', 24, '{0} hours', 1, 72, 1), slider('Hunger Rate', 5, '{0} Points', 1, 20, 1),
        slider('Runaway Chance', 10, '{0}%', 0, 100, 1), slider("Hooves Maint' Rate", 3, '{0} Points', 1, 20, 1),
        empty,
        // Diseases are off on the Features page, so the script puts a disabled stand-in here.
        text('Disease Chance', 'Disease Chance', 1),
        empty, slider('Needs Check Interval', 6, '{0} hours', 1, 24, 1),
      ],
    },
    Horses: {
      fill: 'left',
      options: [
        heading('Horse Select'), heading('Information'),
        { type: 'menu', text: 'Horse', value: 'Shadowmere', options: ['Shadowmere', 'Frost', 'Arvak'], default: 0 },
        text('Current Level', '24'),
        { type: 'menu', text: 'Horse Coat', value: 'Unique Skin', options: coats, default: 0, flags: 1 },
        text('Current State', 'Following'),
        toggle('Active Tracking', true),
        text('Diseases', 'Healthy'),
        text('Current Owner', 'Prisoner'),
        text('Assigned Home', "<font color='#232323'>Homeless</font>"),
        empty, empty,
        heading('Attributes'), empty,
        { type: 'input', text: 'Health', value: stat(436, 436) },
        { type: 'input', text: 'Stamina ', value: stat(250, 188) },
        text('Speed ', stat(100, 120)),
        text('Carry Capacity', stat(150, 150)),
        empty, empty,
        heading('Needs'), heading('Tools'),
        text('Happiness', "<font color='#68d13b'>Content</font>"),
        text('Forced Recall', ''),
        text('Hunger', "<font color='#c7b130'>Hungry</font>"),
        empty,
        text("Hoove Maint'", "<font color='#68d13b'>Sore</font>"),
      ],
    },
    Traits: {
      fill: 'left',
      options: [
        heading('Horse Select'), heading('Trait Category'),
        { type: 'menu', text: 'Horse', value: 'Shadowmere', options: ['Shadowmere', 'Frost', 'Arvak'], default: 0 },
        { type: 'menu', text: 'Category', value: 'Stats', options: traits, default: 0 },
        empty, empty,
        heading('Trait Selection'), empty,
        ...['Tough Hide', 'Steel Hooves', 'Strong Hide', 'Swift Mover', 'Weak Hide', 'Slow Poke', 'Tireless', 'Hauler', 'Runner', 'Pack Mule', 'Lazy', 'Weak Knees'].map((t, i) => toggle(t, i === 1 || i === 6)),
      ],
    },
    Guide: {
      fill: 'left',
      options: [
        heading('Gameplay'), heading('Interactions'),
        ...['Hostlers', 'Taming', 'Equipment', 'Inventory', 'Homes', 'Names', 'Traits', 'Petting', 'Commands', 'Recall', 'Needs', 'Happiness', 'Hooves Maintenance', 'Hunger', 'Diseases', 'Abandonment', 'Animations', 'Runaways'].map((t) => text(t, '')),
      ],
    },
    Maintenance: {
      fill: 'left',
      options: [
        heading('Batch Commands'), heading('Troubleshooting'),
        text('Dismiss Horses', ''), toggle('Debug Notifications', false),
        empty, toggle('Papyrus Logs', false),
        empty, toggle('Tools', true),
        empty, empty,
        heading('Uninstallation'), heading('Mod Details'),
        { type: 'text', text: "<font color='#a00000'>Stop Mod</font>", value: 'RUNNING', cycle: ['RUNNING', 'STOPPED'] },
        text('Mod Version', '2.1'),
        empty,
        text('Website', 'www.darkfox127.co.uk'),
      ],
    },
  };
  return { name: "A Horse's Life", pages: Object.keys(pages).slice(1), menu: { pages } };
}

// DynDOLOD DLL NG (SHESON_DynDOLOD_MCM.psc). Plain English texts. The "You Are Here" page is built at run time
// from where the player stands: here a fixed spot in Tamriel (invented), the file names worked out as the
// script does.
function dyndolod() {
  const at = (n) => ({ at: n });
  const header = (text) => ({ type: 'header', text });
  const line = (text) => ({ type: 'text', text, value: '' });
  const info = 'DynDOLOD activated\nDynDOLOD active world Tamriel.';
  const slider = (text, value, format, min, max, interval) => ({ type: 'slider', text, value, format, min, max, interval, default: value, info });
  const grids = Array.from({ length: 29 }, (_, i) => String(7 + 2 * i)); // uGridsToLoad 5: 7, 9 ... 63
  // Where the player is (invented): outside Whiterun.
  const [x, y, z] = [21734.52, -6912.375, -3284.81];
  const [ox, oy] = [-57, -43]; // Tamriel's LOD origin
  const cell = (p) => Math.floor(p / 4096);
  const sub = (p) => Math.floor(cell(p) / 8);
  const block = (p) => Math.floor(sub(p) / 4);
  const quad = (p, level, origin) => {
    const offset = p - (origin % 4) * 4096;
    let n = Math.trunc(offset / (level * 16384));
    if (offset < 0) n -= 1;
    return n * level * 4 + (origin % 4);
  };
  const file = (level, ext) => `Tamriel.${level}.${quad(x, level / 4, ox)}.${quad(y, level / 4, oy)}.${ext}`;
  const here = [
    at(0), header('Player'),
    at(2), line(`X ${x}, Y ${y}`),
    at(4), line(`Z ${z}`),
    at(6), line(`Cell ${cell(x)},${cell(y)}    Block ${block(x)},${block(y)}    SubBlock ${sub(x)},${sub(y)}`),
    at(10), header('Meshes\\Terrain\\Tamriel\\Objects'),
    at(12), line(file(4, 'bto')), at(14), line(file(8, 'bto')), at(16), line(file(16, 'bto')),
    at(20), header('Meshes\\Terrain\\Tamriel\\Trees'),
    at(22), line(file(4, 'btt')),
    at(1), header('Meshes\\Terrain\\Tamriel'),
    at(3), line(file(4, 'btr')), at(5), line(file(8, 'btr')), at(7), line(file(16, 'btr')), at(9), line(file(32, 'btr')),
    at(13), header('Textures\\Terrain\\Tamriel'),
    at(15), line(file(4, 'dds')), at(17), line(file(8, 'dds')), at(19), line(file(16, 'dds')), at(21), line(file(32, 'dds')),
  ];
  const pages = {
    '': { fill: 'left', logo: logo('DynDOLOD\\DynDOLOD.dds'), options: [] },
    Main: {
      fill: 'left',
      options: [
        at(0), header('Options'),
        at(2), { type: 'toggle', text: 'DynDOLOD is active', value: true, info },
        at(4), { type: 'toggle', text: 'Large References Child Worlds', value: false, info },
        at(10), header('Last Message'),
        at(12), line('DynDOLOD activated'),
        at(16), header('Important'),
        at(18), line('While DynDOLOD can be turned off here,'),
        at(20), line('it is imperative to be in an interior space'),
        at(22), line('before updating DynDOLOD plugins'),
        at(1), header('Updating DynDOLOD'),
        at(3), line('Before updating deactivate old DynDOLOD here.'),
        at(5), line('Close menu and wait for deactivated message.'),
        at(9), line('Go inside a house and check here'),
        at(11), line('that old DynDOLOD is still not active.'),
        at(15), line('Save.'),
        at(17), line('Start without old DynDOLOD plugins, load last save.'),
        at(21), line('Save again.'),
        at(23), line('Start with new DynDOLOD plugins, load last save.'),
      ],
    },
    'You Are Here': { fill: 'left', options: here },
    Settings: {
      fill: 'left',
      options: [
        at(0), header('Dynamic LOD'),
        at(2), { type: 'menu', text: 'NearGrid', value: '11', options: grids, default: 2, info },
        at(4), { type: 'menu', text: 'FarGrid', value: '21', options: grids, default: 7, info },
        at(8), header('Neverfade Maximum'),
        at(10), slider('fSkyCellRefFadeDistance', 600000, '{0}', 0, 1000000, 10000),
        at(14), header('Window Glow Multiplier'),
        at(16), slider('Window Glow Multiplier', 1, '{2}', 0, 5, 0.05),
        at(20), header('Dragon Distance'),
        at(22), slider('fSkyCellRefProcessDistanceMult', 4, '{0}', 1, 10, 1),
        at(1), header('Static Object LOD'),
        at(3), slider('fBlockLevel0Distance', 60000, '{0}', 0, 200000, 1000),
        at(5), slider('fBlockLevel1Distance', 90000, '{0}', 0, 400000, 1000),
        at(7), slider('fBlockMaximumDistance', 250000, '{0}', 0, 1000000, 10000),
        at(11), header('Terrain LOD Multiplier'),
        at(13), slider('fSplitDistanceMult', 1.5, '{2}', 0.1, 4, 0.05),
        at(17), header('Tree LOD'),
        at(19), slider('fTreeLoadDistance', 40000, '{0}', 0, 250000, 1000),
      ],
    },
    Information: {
      fill: 'left',
      options: [
        at(0), header('Grid Diameters'),
        at(2), line('Grid: 5'), at(4), line('Large Grid: 11'), at(6), line('Near Grid: 11'), at(8), line('Far Grid: 21'),
        at(1), header('DynDOLOD Plugins'),
        at(3), line('ESM Version: 3.00, ESP Version: 3.00'),
        at(5), line('ESM: DynDOLOD 3.00 2026-10-02 Tamriel'),
        at(7), line('ESP: DynDOLOD 3.00 2026-10-02 Tamriel'),
        at(9), header('DynDOLOD.DLL'),
        at(11), line('DLL Version: 3.07, Scripts Version: 3.07'),
        at(13), header('DynDOLOD_NG_Worlds.txt'),
        at(15), line('Tamriel, DLC2SolstheimWorld, BSHeartland, Falskaar'),
        at(17), header('DynDOLOD_NG_Tamriel.txt'),
        at(19), line('2 large reference child worlds'),
      ],
    },
  };
  return { name: 'DynDOLOD', pages: Object.keys(pages).slice(1), menu: { pages } };
}

// QuickLoot IE (QuickLootIEMCM.psc). Its opening page is a .swf: no picture here. Values are the script's
// property defaults; texts through QuickLootIE_english.txt, info lines from each option's "_info" key.
function quickLoot() {
  const folder = join(MODS, 'QuickLoot IE - A QuickLoot EE Fork');
  const map = translations(...englishOf(folder));
  const tr = translator(map);
  const infoOf = (key) => (map.has(key.replace(/_text$/, '_info').toLowerCase()) ? tr(key.replace(/_text$/, '_info')) : undefined);
  const header = (key) => ({ type: 'header', text: tr(key) });
  const empty = { type: 'empty' };
  const on = [tr('$qlie_Enabled'), tr('$qlie_Disabled')];
  const status = (name, enabled, installed = true) => ({
    type: 'text', text: tr(`$qlie_${name}_text`), value: installed ? on[enabled ? 0 : 1] : tr('$qlie_NotInstalled'),
    info: infoOf(`$qlie_${name}_text`), state: `state_${name}`, ...(installed ? { cycle: on } : { flags: 1 }),
  });
  const slider = (name, value, format, min, max, interval) => ({ type: 'slider', text: tr(`$qlie_${name}_text`), value, format, min, max, interval, default: value, info: infoOf(`$qlie_${name}_text`), state: `state_${name}` });
  const button = (state, key, extra = {}) => ({ type: 'text', text: '', value: tr(key), info: infoOf(key), state, ...extra });
  const modifiers = ['$qlie_ModifierKey_ignore', '$qlie_ModifierKey_none', '$qlie_ModifierKey_shift', '$qlie_ModifierKey_control', '$qlie_ModifierKey_alt'].map(tr);
  const anchors = Array.from({ length: 9 }, (_, i) => tr(`$qlie_WindowAnchor_name${i}`));
  const presets = ['$qlie_InfoColumnPreset_v_w_vpw', '$qlie_InfoColumnPreset_v_vpw_w', '$qlie_InfoColumnPreset_v_w', '$qlie_InfoColumnPreset_none'].map(tr);
  const key = (name, value) => ({ type: 'keymap', text: tr(`$qlie_Controls${name}_text`), value, unmap: true, info: infoOf(`$qlie_Controls${name}_text`), state: `state_Controls${name}` });
  const modifier = (name) => ({ type: 'menu', text: tr('$qlie_ControlsModifier_text'), value: modifiers[0], options: modifiers, default: 0, info: infoOf('$qlie_ControlsModifier_text'), state: `state_Controls${name}Modifier` });
  const pages = {
    '': { fill: 'left', logo: logo('QuickLootIE_splash.swf'), options: [] },
    [tr('$qlie_GeneralPage')]: {
      fill: 'top',
      options: [
        { at: 0 },
        header('$qlie_BehaviorSettingsHeader'),
        status('ShowInCombat', true), status('ShowWhenEmpty', false), status('ShowWhenUnlocked', true),
        status('ShowInThirdPerson', true), status('ShowWhenMounted', false), status('EnableForCorpses', true),
        status('EnableForAnimals', true), status('EnableForDragons', true), status('BreakInvisibility', true),
        status('PlayScrollSound', true),
        { at: 1 },
        header('$qlie_ModInformationHeader'),
        { type: 'text', text: '', value: tr('$qlie_ModName') },
        { type: 'text', text: '', value: tr('$qlie_ModVersion{3.1.2}') }, // versions invented
        { type: 'text', text: '', value: tr('$qlie_DllVersion{3.1.2.0}') },
        { type: 'text', text: '', value: tr('$qlie_SwfVersion{3.1.0}') },
        empty,
        header('$qlie_ProfileActionsHeader'),
        button('state_ProfileReset', '$qlie_ProfileReset_text', { reset: true }),
        button('state_ProfileSave', '$qlie_ProfileSave_text'),
        button('state_ProfileLoad', '$qlie_ProfileLoad_text', { reset: true }),
      ],
    },
    [tr('$qlie_DisplayPage')]: {
      fill: 'top',
      options: [
        { at: 0 },
        header('$qlie_WindowSettingsHeader'),
        { type: 'menu', text: tr('$qlie_WindowAnchor_text'), value: anchors[0], options: anchors, default: 0, info: infoOf('$qlie_WindowAnchor_text'), state: 'state_WindowAnchor' },
        slider('WindowOffsetX', 100, '{0}', -960, 960, 1),
        slider('WindowOffsetY', -200, '{0}', -540, 540, 1),
        slider('WindowScale', 1, '{1}', 0.1, 3, 0.1),
        slider('WindowOpacityNormal', 1, '{1}', 0.1, 1, 0.1),
        slider('WindowOpacityEmpty', 0.3, '{1}', 0.1, 1, 0.1),
        slider('WindowMinLines', 0, '{0}', 0, 25, 1),
        slider('WindowMaxLines', 7, '{0}', 1, 25, 1),
        { at: 1 },
        header('$qlie_IconSettingsHeader'),
        status('ShowIconItem', true), status('ShowIconRead', true), status('ShowIconStolen', true),
        status('ShowIconEnchanted', true), status('ShowIconEnchantedKnown', true), status('ShowIconEnchantedSpecial', true),
        empty,
        header('$qlie_InfoColumnLayoutHeader'),
        { type: 'menu', text: tr('$qlie_InfoColumnPreset_text'), value: presets[0], options: presets, default: 0, info: infoOf('$qlie_InfoColumnPreset_text'), state: 'state_InfoColumnPreset' },
        { type: 'input', text: tr('$qlie_InfoColumnString_text'), value: tr('$qlie_InfoColumnString_button'), info: infoOf('$qlie_InfoColumnString_text'), state: 'state_InfoColumnString' },
      ],
    },
    [tr('$qlie_ControlsPage')]: {
      fill: 'left',
      options: [
        { at: 0 },
        header('$qlie_KeybindingsHeader'),
        { type: 'header', text: '' },
        key('Take', 18), modifier('Take'),
        key('TakeAll', 19), modifier('TakeAll'),
        key('Transfer', 16), modifier('Transfer'),
        key('Disable', -1), modifier('Disable'),
        key('Enable', -1), modifier('Enable'),
        // Then the script turns to top-to-bottom at 15: one place in two, given here one by one.
        { at: 15 }, header('$qlie_ControlPresetsHeader'),
        { at: 17 }, button('state_ControlReset', '$qlie_ControlReset_text', { reset: true }),
        { at: 19 }, { type: 'input', text: '', value: tr('$qlie_ControlPresetSave_text'), info: infoOf('$qlie_ControlPresetSave_text'), state: 'state_ControlPresetSave' },
        { at: 21 }, { type: 'menu', text: '', value: tr('$qlie_ControlPresetLoad_text'), options: ['Default', 'Gamepad', 'Left-handed'], default: 0, state: 'state_ControlPresetLoad' }, // presets invented
      ],
    },
    [tr('$qlie_CompatibilityPage')]: {
      fill: 'top',
      options: [
        { at: 0 },
        header('$qlie_ArtifactIconsHeader'),
        status('ShowIconArtifactNew', true, false), status('ShowIconArtifactCarried', true, false), status('ShowIconArtifactDisplayed', true, false),
        { at: 1 },
        header('$qlie_CompletionistIconsHeader'),
        status('ShowIconCompletionistNeeded', true), status('ShowIconCompletionistCollected', false),
      ],
    },
  };
  return { name: 'QuickLoot IE', pages: Object.keys(pages).slice(1), menu: { pages } };
}

// Fertility Mode+ (Fertility Mode v3 Fixes and Tweaks, _JSW_SUB_ConfigQuestScript.psc). Its tracking pages lay a
// table out in the two columns: a woman's day in her cycle at the left, the father and her counts at the right, under
// two headers that name the columns, the right one far longer than its column ("Curr.father]SpermCount[Concept.%]
// Ttl.Births", as the script writes it). The tracked characters and their numbers are invented.
function fertilityMode() {
  const header = (text) => ({ type: 'header', text });
  const line = (text, value = '') => ({ type: 'text', text, value });
  const tracking = (who, rows) => ({
    fill: 'left',
    options: [
      { type: 'menu', text: 'Filter', value: 'All (unfiltered)', options: ['All (unfiltered)', 'Pregnant', 'Fertile', 'Recovering'], default: 0, info: 'The list is unfiltered, showing all currently-tracked characters.' },
      line(`Tracked Characters: ${rows.length}`, 'Page: 1'),
      { type: 'empty' },
      { type: 'empty' },
      { type: 'empty' },
      { type: 'empty' },
      header(`Tracked ${who} (most recent location)`),
      header(who === 'Women' ? 'Curr.father]SpermCount[Concept.%]Ttl.Births' : 'Children]Last partner'),
      ...rows.flatMap(([left, father, value]) => [line(left), line(father, value)]),
    ],
  });
  const pages = {
    '': { fill: 'left', logo: logo('FertilityMode/Logo.dds'), options: [] },
    'Settings Page 1': { fill: 'top', options: [header('The Widget'), { type: 'toggle', text: 'Show Cycle Widget', value: true }, { type: 'slider', text: 'Widget Top', value: 900, format: '{0}px', min: 0, max: 1080, interval: 10, default: 900 }, { type: 'slider', text: 'Widget Left', value: 100, format: '{0}px', min: 0, max: 1920, interval: 10, default: 100 }] },
    'Settings Page 2': { fill: 'top', options: [header('Conception'), { type: 'slider', text: 'Conception Chance', value: 30, format: '{0}%', min: 0, max: 100, interval: 1, default: 30 }] },
    'Tracking (Females)': tracking('Women', [
      ['Cycle Day 01:^Halja Wolf-Sister(Breezehome)', '', ''],
      ['Cycle Day 28:Kelsa Iceheart(Breezehome)', '', ''],
      ['Pregnant Day 12:Ysolda(Whiterun)', 'Mikael', '3[0%] 1'],
      ['Recovery Day 04:Carlotta Valentia(Whiterun)', 'Olfrid Battle-Born', '2'],
    ]),
    'Tracking (Males)': tracking('Men', [['Mikael(Whiterun)', '1', ''], ['Olfrid Battle-Born(Whiterun)', '2', '']]),
    "Player's Children": { fill: 'top', options: [header('Child NPCs'), line('No children yet')] },
    Info: { fill: 'top', options: [header('Global'), line('Version', '3.4')] },
    Debug: { fill: 'top', options: [header('Debug'), line('Reset tracking', ''), { type: 'toggle', text: 'Debug messages', value: false }] },
  };
  return { name: 'Fertility Mode+', pages: Object.keys(pages).slice(1), menu: { pages } };
}

// ---------------------------------------------------------------------------------------------------------------
// The typical list

// [name, plugin, pages] or [name, plugin, source], in no order: the game registers them as their scripts start.
// A source names where the real menu comes from; the name and pages then come from it too.
const helper = (folder) => ({ helper: folder });
const yours = [
  ['SkyUI', 'SkyUI_SE.esp', ['General', 'Controls', 'Advanced']],
  ["Nether's Follower Framework", 'nwsFollowerFramework.esp', ['Followers', 'Settings', 'Outfits', 'Combat', 'Teleport', 'Utilities', 'Debug']],
  ['SkyrimNet', 'SkyrimNet.esp', ['General', 'Voice', 'Memory', 'Actions', 'Hotkeys', 'Debug']],
  ['SmoothCam', 'SmoothCam.esp', ['Presets', 'Following', 'Third Person', 'Combat', 'Distance', 'Interpolation', 'Crosshair', 'Compatibility', 'Info']],
  ['TrueHUD', 'TrueHUD.esl', helper('TrueHUD - HUD Additions')],
  ['True Directional Movement', 'TrueDirectionalMovement.esp', helper('True Directional Movement - Modernized Third Person Gameplay')],
  ['Precision', 'Precision.esp', helper('Precision')],
  ['TK Dodge', 'TKDodgeAddon.esp', helper('TK Dodge RE Addon')],
  ['Photo Mode', 'PhotoMode.esp', helper('PhotoMode')],
  ['LoreBox', 'LoreBox.esp', helper('LoreBox - Item and Spell Tooltips')],
  ['Heels Fix', 'HeelsFix.esp', helper('Heels Fix - Settings Loader')],
  ['CBBE 3BA', '3BBB.esp', helper('CBBE 3BA (3BBB) - Settings Loader')],
  ['Biggie Traits', 'BiggieTraits.esp', helper('Biggie Traits')],
  ['Hotkey Reminder', 'HotkeyReminder.esp', helper('Hotkey Reminder')],
  ['RAE - Quest Requirements', 'RAE_QuestRequirements.esp', helper('Rebalancing Anniversary Edition - Quest Requirements')],
  ['Sil Gahrot', 'SilGahrot.esp', helper('Sil Gahrot - Improved Shouts Learning')],
  ['Footprints', 'Footprints.esp', helper('Ultimate fix - SPID for Footprints (and kids addon)')],
  ['Atlas Map Markers', 'Atlas Map Markers.esp', ['Markers', 'Settings']],
  ['Bathing Beauties Luxury Suite', 'BathingBeautiesLuxurySuite.esp', ['Settings', 'Spells', 'Animations']],
  ['Faster HDT-SMP', 'FSMPM.esp', ['General', 'Physics']],
  ['Alternate Conversation Camera', 'AlternateConversationCamera.esp', ['Camera', 'Dialogue']],
  ['Leveling Freedom', 'LevelingFreedom.esp', ['XP Curve', 'Presets']],
  ['MCM Recorder', 'MCMRecorder.esp', ['Recordings', 'Settings']],
  ["A Horse's Life", 'AHorsesLife.esp', { made: horsesLife }],
  ['Obsidian Weathers and Seasons', 'Obsidian Weathers.esp', ['Weathers', 'Seasons', 'Clouds']],
  ['Phenderix Weather Changer', 'PhenderixWeatherChanger.esp', ['Weather', 'Presets', 'Favorites']],
  ['Poser Hotkeys Plus', 'PoserHotkeysPlus.esp', ['Hotkeys', 'Poses', 'Settings']],
  ['QuickLoot IE', 'QuickLootIE.esp', { made: quickLoot }],
  ['Better Third Person Selection', 'BetterThirdPersonSelection.esp', helper('Better Third Person Selection - BTPS')],
  ['Thieves Guild Requirements', 'ThievesGuildRequirements.esp', { made: thievesGuild }],
  ['VioLens', 'VioLens.esp', ['Killmoves', 'Settings', 'Profiles']],
  ['YASTM', 'YASTM.esp', ['General', 'Soul Gems']],
  ['DynDOLOD', 'DynDOLOD.esp', { made: dyndolod }],
  ['Ambellina', 'CSV_Ambellina.esp', ['Romance', 'Combat', 'Outfits', 'SkyrimNet']],
  ['Inalion', 'CSV_Inalion.esp', ['Combat', 'Outfits', 'Horde']],
  ['Fertility Mode+', 'Fertility Mode 3 Fixes and Updates.esp', { made: fertilityMode }],
];

// A fixed sequence in place of Math.random, from a seed.
const rng = (start) => {
  let seed = start;
  return () => (seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648;
};
const hash = (text) => [...text].reduce((h, c) => (h * 31 + c.charCodeAt(0)) % 2147483647, 7);

// The words the made-up menus are made of.
const words = {
  toggle: ['Enabled', 'Show notifications', 'Debug logging', 'Hide in combat', 'Only in third person', 'Play sounds', 'Affect followers', 'Pause in menus', 'Show on HUD', 'Require line of sight'],
  slider: [['Update interval', '{1} sec', 0.5, 30, 0.5], ['Chance', '{0} %', 0, 100, 1], ['Distance', '{0}', 0, 4096, 64], ['Scale', '{2}', 0.1, 3, 0.05], ['Delay', '{1} s', 0, 10, 0.1], ['Volume', '{0}%', 0, 100, 5], ['Maximum count', '{0}', 1, 50, 1]],
  menu: [['Preset', ['Default', 'Vanilla', 'Immersive', 'Custom']], ['Mode', ['Off', 'Simple', 'Full']], ['Difficulty', ['Novice', 'Apprentice', 'Adept', 'Expert', 'Master', 'Legendary']], ['Position', ['Top left', 'Top right', 'Bottom left', 'Bottom right', 'Centre']]],
  keymap: ['Hotkey', 'Toggle key', 'Modifier key', 'Menu key'],
  text: [['Version', '1.4.2'], ['Status', 'Running'], ['Reset settings', ''], ['Author', 'ColdSun'], ['Save profile', '']],
  color: ['Text colour', 'Highlight colour', 'Marker colour'],
  input: [['Profile name', 'Default'], ['Display name', '']],
};
const kinds = ['toggle', 'slider', 'menu', 'keymap', 'text', 'color', 'input', 'toggle', 'slider'];

// One made-up option of a kind; `next` picks.
function madeOption(kind, next, n) {
  const pick = (list) => list[Math.floor(next() * list.length)];
  const info = n % 3 ? undefined : 'What the option changes, in a line or two.';
  if (kind === 'toggle') return { type: 'toggle', text: pick(words.toggle), value: next() < 0.6, info };
  if (kind === 'slider') {
    const [text, format, min, max, interval] = pick(words.slider);
    const steps = Math.round((max - min) / interval);
    const value = Math.round((min + Math.floor(next() * (steps + 1)) * interval) * 100) / 100;
    return { type: 'slider', text, value, format, min, max, interval, default: value, info };
  }
  if (kind === 'menu') {
    const [text, options] = pick(words.menu);
    const at = Math.floor(next() * options.length);
    return { type: 'menu', text, value: options[at], options, default: 0, info };
  }
  if (kind === 'keymap') return { type: 'keymap', text: pick(words.keymap), value: next() < 0.3 ? -1 : 0x10 + Math.floor(next() * 0x2a), unmap: next() < 0.5, info };
  if (kind === 'text') {
    const [text, value] = pick(words.text);
    return value ? { type: 'text', text, value } : { type: 'text', text, value, ask: `${text}?`, reset: true };
  }
  if (kind === 'color') {
    const value = Math.floor(next() * 0x1000000);
    return { type: 'color', text: pick(words.color), value, default: 0xffffff, info };
  }
  const [text, value] = pick(words.input);
  return { type: 'input', text, value, info };
}

// A made-up menu: the opening page has a header and 4 to 10 options; every page has a header and a few.
function madeMenu(name, pages, { min = 4, max = 10, fewest = 3, most = 8 } = {}) {
  const next = rng(hash(name));
  const page = (title, count) => ({
    fill: next() < 0.6 ? 'left' : 'top',
    options: [{ type: 'header', text: title }, ...Array.from({ length: count }, (_, i) => madeOption(kinds[Math.floor(next() * kinds.length)], next, i))],
  });
  const menu = { pages: { '': page(name, min + Math.floor(next() * (max - min + 1))) } };
  for (const p of pages) menu.pages[p] = page(p, fewest + Math.floor(next() * (most - fewest + 1)));
  return menu;
}

// Every mod of the typical list, its menu made once.
const real = new Set();
const typical = yours.map(([name, file, source]) => {
  if (Array.isArray(source)) return { name, file, pages: source, menu: madeMenu(name, source) };
  real.add(file);
  if (offline) {
    const known = previousMods.find((m) => m.file === file);
    if (!known) throw new Error(`${MODS} is missing and the last mcm.json has no ${name}`);
    return { name: known.name, file, pages: known.pages, menu: known.menu };
  }
  const built = source.helper ? helperMod(source.helper) : source.made();
  return { name: built.name, file, pages: built.pages, menu: built.menu };
});

// A mod as the plugin sends it: its slot in the game's list of menus, its name and plugin, its pages and menu.
const mod = ({ name, file, pages, menu }, id) => ({ id, name, file, pages, menu });

// ---------------------------------------------------------------------------------------------------------------
// The stress list

const starts = ['Immersive', 'Simple', 'Ultimate', 'Dynamic', 'Better', 'Enhanced', 'Realistic', 'Complete', 'Unofficial', 'Lore-Friendly', 'Hardcore', 'Modern', 'Classic', 'Advanced', 'Smart'];
const middles = ['Follower', 'Combat', 'Magic', 'Hunting', 'Camping', 'Crafting', 'Dragon', 'Vampire', 'Werewolf', 'Horse', 'Weather', 'Lighting', 'Dialogue', 'Economy', 'Survival', 'Housing', 'Archery', 'Stealth', 'Shout', 'Necromancy'];
const ends = ['Overhaul', 'Framework', 'Tweaks', 'Expansion', 'Fixes', 'System', 'Redone', 'Manager', 'Addon', 'Patch Hub', 'Settings', 'Reborn'];
const pageWords = ['General', 'Settings', 'Hotkeys', 'Compatibility', 'Debug', 'Presets', 'Followers', 'Combat', 'Spells', 'Difficulty', 'Visuals', 'Sounds', 'Maintenance', 'Credits'];

// The stress list's names come from this sequence, as they always have.
const next = rng(1187);
const pick = (list) => list[Math.floor(next() * list.length)];

// A stress mod's menu: every kind of option on its opening page, in an order its seed decides; disabled and
// hidden ones among them.
function stressMenu(name, pages) {
  const menu = madeMenu(name || 'Unnamed', pages, { min: 2, max: 5, fewest: 1, most: 3 });
  const all = ['toggle', 'slider', 'menu', 'keymap', 'text', 'color', 'input'].map((kind, i) => madeOption(kind, rng(hash(name) + i), i));
  all[1].flags = 1;
  all[4].flags = 2;
  menu.pages[''].options.push({ type: 'empty' }, { type: 'header', text: 'Every kind' }, ...all);
  return menu;
}

// The longest texts a page may meet.
const longText = 'Distance at which followers who are not currently in combat will teleport back to the player when they fall too far behind while travelling';
const longValue = 'Enabled for every follower, every summon and every mount the player owns, except in interiors marked as no-teleport';
function longMenu(name, pages) {
  const menu = stressMenu(name, pages);
  menu.pages[''].options.push(
    { type: 'text', text: longText, value: longValue, info: `${longText}. ${longValue}.` },
    { type: 'menu', text: longText, value: longValue, options: [longValue, 'Off'], default: 1 },
    { type: 'input', text: longText, value: longValue },
    { type: 'header', text: longText },
  );
  return menu;
}

// The cap: a page of 128 options, every kind in turn, and one more past it that SkyUI drops.
function fullPage() {
  const next128 = rng(128);
  const options = Array.from({ length: 128 }, (_, i) => {
    const option = madeOption(kinds[i % kinds.length], next128, i);
    return { ...option, text: `${String(i + 1).padStart(3, '0')} ${option.text}` };
  });
  return { fill: 'left', options: [...options, { type: 'text', text: 'Past the cap: never shown', value: '' }] };
}

function stress() {
  const mods = typical.map(mod);
  // The unkind ones: very long, markup that must show as text, a "$" key the game left untranslated,
  // letters past A to Z, a name that starts with a digit or a bracket, no name at all, no plugin, and a mod
  // that is in the list twice.
  const odd = [
    ['The Absolutely Gigantic and Thoroughly Over-Engineered Immersive Survival, Camping, Hunting and Cooking Overhaul Framework', 'TheAbsolutelyGiganticAndThoroughlyOverEngineeredSurvivalFramework.esp', ['General']],
    ['<font color="#ff4040">Red Text Mod</font>', 'RedText.esp', ['Settings']],
    ['Rock & Roll <b>Bards</b>', 'Bards.esp', ['Songs', 'Taverns']],
    ['$MYMOD_TITLE_UNTRANSLATED', 'Untranslated.esp', ['$PAGE_ONE', '$PAGE_TWO']],
    ['Ærøskøbing Café Überhaul', 'Cafe.esp', ['Menü', 'Größen']],
    ['3D Trees and Plants', '3DTrees.esp', ['Trees']],
    ['[SE] Bandolier Bags', 'Bandolier.esp', ['Bags']],
    ['', 'NoName.esp', ['Settings']],
    ['No Plugin Known', '', ['Settings']],
    ['SkyUI', 'SkyUI_SE.esp', ['General', 'Controls', 'Advanced']],
    ['Thirty Pages', 'ThirtyPages.esp', Array.from({ length: 30 }, (_, i) => `Page ${i + 1}`)],
  ];
  for (const [name, file, pages] of odd) {
    const long = name.startsWith('The Absolutely') || name.startsWith('Rock');
    const menu = (long ? longMenu : stressMenu)(name || file, pages);
    if (name === 'Thirty Pages') menu.pages['Page 1'] = fullPage();
    mods.push(mod({ name, file, pages, menu }, mods.length));
  }
  while (mods.length < 420) {
    const name = `${pick(starts)} ${pick(middles)} ${pick(ends)}${next() < 0.25 ? ` ${Math.floor(next() * 9) + 2}` : ''}`;
    const pages = Array.from({ length: Math.floor(next() * 8) }, () => pick(pageWords)).filter((p, i, all) => all.indexOf(p) === i);
    mods.push(mod({ name, file: `${name.replace(/[^A-Za-z0-9]/g, '')}.esp`, pages, menu: stressMenu(`${name} ${mods.length}`, pages) }, mods.length));
  }
  return mods;
}

// ---------------------------------------------------------------------------------------------------------------
// The memory: what Lodestar remembers of the options the player changed, in profiles (docs/contracts/mcm.md,
// "The memory"). Invented. The plugin's store as the harness keeps it (src/menus/mcm.js works out the page's
// `memory` from it):
//   { profile, profiles: { "<name>": { mods: { "<id>": count }, elsewhere, failing: { "<id>": count } } },
//     last, restore?, pace }
//   elsewhere  options remembered of mods that have no menu in this game
//   failing    of a mod's options, how many a restore cannot put back (gone from its page, disabled)
//   restore    a restore is under way as the scenario starts: a new game, restored by itself
//   failedBefore  the scenario starts after a restore of every mod: the settings `failing` names are marked as not
//              put back, each with why
//   pace       how long each mod of a restore takes, in milliseconds

// A profile's counts by the mods' names, to the ids the typical list gives them.
const idsOf = (counts) => Object.fromEntries(Object.entries(counts).map(([name, n]) => [String(typical.findIndex((m) => m.name === name)), n]));

function memory({ last = null, restore = false, failedBefore = false } = {}) {
  return {
    profile: 'Default',
    profiles: {
      Default: {
        mods: idsOf({ TrueHUD: 6, Precision: 4, SmoothCam: 5, 'Hotkey Reminder': 3, "A Horse's Life": 2, Ambellina: 5, SkyrimNet: 2, 'QuickLoot IE': 1, "Nether's Follower Framework": 3 }),
        elsewhere: 3,
        failing: idsOf({ Precision: 1, "Nether's Follower Framework": 2 }),
      },
      Survival: { mods: idsOf({ Inalion: 4, Ambellina: 7, Footprints: 2 }), elsewhere: 0, failing: {} },
    },
    last,
    ...(restore ? { restore: true } : {}),
    ...(failedBefore ? { failedBefore: true } : {}),
    pace: 450,
  };
}
const restoredBefore = { restored: 26, failed: 0, mods: 8 };
// A restore of every mod the Default profile holds that could not put 3 back (Precision's 1, Nether's 2).
const failedRestore = { restored: 28, failed: 3, mods: 9 };

// ---------------------------------------------------------------------------------------------------------------

const fixture = {
  menu: 'mcm',
  invented: true,
  note: 'The typical list is the mods with a Mod Configuration menu in Heath\'s own setup, read from their files on 2026-11-24; their order and slots are invented. The menus of the MCM Helper mods are their configs; four are written by hand from their scripts; the rest are made up. The memory (profiles and their counts) is invented. Not captured from the game. Written by fixtures/build/mcm.mjs.',
  scenarios: {
    typical: {
      label: `Your mods (${typical.length})`,
      data: { state: { mods: typical.map(mod), registering: 0 }, memory: memory({ last: restoredBefore }) },
    },
    failures: {
      label: 'After a restore: 3 settings could not be put back',
      data: { state: { mods: typical.map(mod), registering: 0 }, memory: memory({ last: failedRestore, failedBefore: true }) },
    },
    newgame: {
      label: 'A new game: your settings being restored',
      data: { state: { mods: typical.map(mod), registering: 0 }, memory: memory({ restore: true }) },
    },
    registering: {
      label: `Just loaded: 9 in, ${typical.length - 9} still registering`,
      data: { state: { mods: typical.slice(0, 9).map(mod), registering: typical.length - 9 }, later: typical.slice(9).map((m, i) => mod(m, 9 + i)), memory: memory() },
    },
    empty: {
      label: 'No mod has a menu',
      data: { state: { mods: [], registering: 0 }, memory: { profile: 'Default', profiles: { Default: { mods: {}, elsewhere: 0, failing: {} } }, last: null, pace: 450 } },
    },
    stress: {
      label: '420 mods, long names, markup, no names',
      data: { state: { mods: stress(), registering: 0 }, memory: memory({ last: restoredBefore }) },
    },
    pages: {
      label: 'Option pages: every kind',
      data: { state: { mods: typical.map(mod), registering: 0 }, memory: memory() },
    },
  },
};

// JSON, with every object or list that fits on a line on one line, and every option on one line however long.
const leaf = (value) => Object.values(value).every((v) => v === null || typeof v !== 'object' || (Array.isArray(v) && v.every((x) => typeof x !== 'object')));
function pretty(value, indent = '') {
  const flat = JSON.stringify(value);
  if (value === null || typeof value !== 'object' || flat.length + indent.length <= 120 || (!Array.isArray(value) && leaf(value))) return flat;
  const inner = `${indent}  `;
  if (Array.isArray(value)) return `[\n${value.map((v) => inner + pretty(v, inner)).join(',\n')}\n${indent}]`;
  const entries = Object.entries(value).filter(([, v]) => v !== undefined);
  return `{\n${entries.map(([k, v]) => `${inner}${JSON.stringify(k)}: ${pretty(v, inner)}`).join(',\n')}\n${indent}}`;
}

writeFileSync(out, `${pretty(fixture)}\n`);
console.log(`wrote ${out}${offline ? ` (${MODS} not found: the real menus are the last file's)` : ''}`);
