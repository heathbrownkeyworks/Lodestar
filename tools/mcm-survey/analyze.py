"""Counts what each Mod Configuration menu in build/mcm-survey uses of SkyUI's MCM API.

Reads the decompiled scripts (build/mcm-survey/psc/*.psc, from Champollion) and the MCM Helper configs
(build/mcm-survey/helper/<name>/config.json), and writes:
  build/mcm-survey/menus.json   one entry per menu: its script, the class chain, what it calls and how often
  build/mcm-survey/totals.json  across all menus: how many menus use each call, and how often in all

  py -3 tools/mcm-survey/analyze.py
"""
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / 'build' / 'mcm-survey'

# Everything of SKI_ConfigBase's (SkyUI 5.x) and MCM_ConfigBase's (MCM Helper) API worth counting.
CALLS = """
AddHeaderOption AddTextOption AddToggleOption AddSliderOption AddMenuOption AddColorOption AddKeyMapOption
AddInputOption AddEmptyOption
AddTextOptionST AddToggleOptionST AddSliderOptionST AddMenuOptionST AddColorOptionST AddKeyMapOptionST
AddInputOptionST
SetCursorFillMode SetCursorPosition SetTitleText SetInfoText ForcePageReset ShowMessage
LoadCustomContent UnloadCustomContent
SetOptionFlags SetOptionFlagsST
SetTextOptionValue SetToggleOptionValue SetSliderOptionValue SetMenuOptionValue SetColorOptionValue
SetKeyMapOptionValue SetInputOptionValue
SetTextOptionValueST SetToggleOptionValueST SetSliderOptionValueST SetMenuOptionValueST
SetColorOptionValueST SetKeyMapOptionValueST SetInputOptionValueST
SetSliderDialogStartValue SetSliderDialogDefaultValue SetSliderDialogRange SetSliderDialogInterval
SetMenuDialogOptions SetMenuDialogStartIndex SetMenuDialogDefaultIndex
SetColorDialogStartColor SetColorDialogDefaultColor
SetInputDialogStartText
GetCustomControl
RefreshMenu GetModSettingBool GetModSettingInt GetModSettingFloat GetModSettingString
SetModSettingBool SetModSettingInt SetModSettingFloat SetModSettingString SetMenuOptions
""".split()

EVENTS = """
OnConfigInit OnConfigRegister OnConfigOpen OnConfigClose OnVersionUpdate OnGameReload OnPageReset
OnOptionSelect OnOptionDefault OnOptionHighlight OnOptionSliderOpen OnOptionSliderAccept
OnOptionMenuOpen OnOptionMenuAccept OnOptionColorOpen OnOptionColorAccept OnOptionKeyMapChange
OnOptionInputOpen OnOptionInputAccept
OnSelectST OnDefaultST OnHighlightST OnSliderOpenST OnSliderAcceptST OnMenuOpenST OnMenuAcceptST
OnColorOpenST OnColorAcceptST OnKeyMapChangeST OnInputOpenST OnInputAcceptST
OnSettingChange OnPageSelect
""".split()

FLAGS = ['OPTION_FLAG_NONE', 'OPTION_FLAG_DISABLED', 'OPTION_FLAG_HIDDEN', 'OPTION_FLAG_WITH_UNMAP', 'TOP_TO_BOTTOM', 'LEFT_TO_RIGHT']

ADDS = [c for c in CALLS if c.startswith('Add') and c.endswith(('Option', 'OptionST'))]


def read(path):
    return path.read_text(encoding='utf-8', errors='replace')


def header(text):
    m = re.search(r'^\s*scriptname\s+(\w+)(?:\s+extends\s+(\w+))?', text, re.I | re.M)
    return (m.group(1), m.group(2) or '') if m else ('', '')


def body_of(text, name):
    """The text of an event or function named name, or ''."""
    m = re.search(rf'^\s*(?:\w+\s+)?(?:event|function)\s+{name}\s*\(.*?^\s*end(?:event|function)', text, re.I | re.M | re.S)
    return m.group(0) if m else ''


def main():
    sources = {p.stem.lower(): read(p) for p in (ROOT / 'psc').glob('*.psc')}
    parents = {}
    names = {}
    for key, text in sources.items():
        name, parent = header(text)
        names[key] = name or key
        parents[key] = parent.lower()

    def chain(key):
        seen = [key]
        while parents.get(seen[-1]) and parents[seen[-1]] not in seen:
            seen.append(parents[seen[-1]])
        return seen

    bases = {'ski_configbase', 'mcm_configbase'}
    collected = json.loads(read(ROOT / 'collected.json'))
    by_lower = {k.lower(): v for k, v in collected['scripts'].items()}
    menus = []
    for key, text in sorted(sources.items()):
        links = chain(key)
        if key in bases or 'ski_configbase' not in links[1:] + [parents.get(links[-1], '')]:
            continue
        # The whole class chain below SkyUI's base: a menu may inherit its pages from a base of its mod's.
        own = [k for k in links if k not in bases and k in sources]
        whole = '\n'.join(sources[k] for k in own)
        code = re.sub(r';.*', '', whole)
        calls = {c: n for c in CALLS if (n := len(re.findall(rf'\b{c}\s*\(', code, re.I)))}
        events = [e for e in EVENTS if re.search(rf'^\s*(?:event|function)\s+{e}\s*\(', code, re.I | re.M)]
        flags = {f: n for f in FLAGS if (n := len(re.findall(rf'\b{f}\b', code, re.I)))}
        reset = '\n'.join(body_of(sources[k], 'OnPageReset') for k in own)
        states = len(re.findall(r'^\s*(?:auto\s+)?state\s+\w+', code, re.I | re.M))
        content = re.findall(r'LoadCustomContent\s*\(\s*"([^"]*)"', code, re.I)
        pages = re.findall(r'Pages\s*\[\s*\d+\s*\]\s*=\s*"([^"]*)"', code, re.I)
        menus.append({
            'script': names[key],
            'mod': by_lower.get(key, {}).get('mod', '?'),
            'from': by_lower.get(key, {}).get('from', '?'),
            'chain': [names.get(k, k) for k in links],
            'lines': len(code.splitlines()),
            'pages': pages,
            'addsInPageReset': sum(len(re.findall(rf'\b{c}\s*\(', reset, re.I)) for c in ADDS),
            'loopsInPageReset': len(re.findall(r'\bwhile\b', reset, re.I)),
            'states': states,
            'helper': 'mcm_configbase' in links,
            'customContent': content,
            'calls': calls,
            'events': events,
            'flags': flags,
            'translated': bool(re.search(r'"\$\w', code)),
        })

    helpers = []
    for folder in sorted((ROOT / 'helper').iterdir()):
        config = folder / 'config.json'
        if not config.exists():
            continue
        try:
            data = json.loads(read(config).lstrip('﻿'))
        except json.JSONDecodeError as error:
            helpers.append({'name': folder.name, 'error': str(error)})
            continue
        types = Counter()
        sources_used = Counter()
        actions = Counter()
        extras = Counter()

        def walk(node):
            if isinstance(node, dict):
                if 'type' in node and isinstance(node['type'], str) and ('id' in node or 'text' in node or 'valueOptions' in node):
                    types[node['type']] += 1
                    vo = node.get('valueOptions') or {}
                    if isinstance(vo, dict) and vo.get('sourceType'):
                        sources_used[vo['sourceType']] += 1
                    for key in ('groupControl', 'groupCondition', 'help', 'action', 'formatString', 'ignoreConflicts'):
                        if key in node:
                            extras[key] += 1
                    action = node.get('action')
                    if isinstance(action, dict) and action.get('type'):
                        actions[action['type']] += 1
                for key in ('customContent', 'cursorFillMode', 'content'):
                    if key in node and key != 'content':
                        extras[key] += 1
                for value in node.values():
                    walk(value)
            elif isinstance(node, list):
                for value in node:
                    walk(value)

        walk(data)
        helpers.append({
            'name': folder.name,
            'mod': collected['helper'].get(folder.name, {}).get('mod', '?'),
            'modName': data.get('modName'),
            'displayName': data.get('displayName'),
            'minMcmVersion': data.get('minMcmVersion'),
            'pages': [p.get('pageDisplayName') for p in data.get('pages', [])],
            'topLevelContent': 'content' in data and not data.get('pages'),
            'pluginRequirements': data.get('pluginRequirements', []),
            'types': dict(types),
            'sourceTypes': dict(sources_used),
            'actions': dict(actions),
            'extras': dict(extras),
            'keybinds': (folder / 'keybinds.json').exists(),
        })

    totals = {'menus': len(menus), 'helperConfigs': len(helpers), 'calls': {}, 'events': {}, 'flags': {}, 'helperTypes': {}, 'helperSources': {}, 'helperActions': {}, 'helperExtras': {}}
    for group, field in (('calls', 'calls'), ('flags', 'flags')):
        menus_using = defaultdict(int)
        total = Counter()
        for m in menus:
            for k, n in m[field].items():
                menus_using[k] += 1
                total[k] += n
        totals[group] = {k: {'menus': menus_using[k], 'uses': total[k]} for k in sorted(total, key=lambda k: -menus_using[k])}
    events = Counter(e for m in menus for e in m['events'])
    totals['events'] = dict(events.most_common())
    for group, field in (('helperTypes', 'types'), ('helperSources', 'sourceTypes'), ('helperActions', 'actions'), ('helperExtras', 'extras')):
        using = Counter()
        for h in helpers:
            for k in h.get(field, {}):
                using[k] += 1
        totals[group] = dict(using.most_common())
    totals['customContent'] = sum(1 for m in menus if m['customContent'])
    totals['stateBased'] = sum(1 for m in menus if any(c.endswith('ST') for c in m['calls']))
    totals['loopsInPageReset'] = sum(1 for m in menus if m['loopsInPageReset'])

    (ROOT / 'menus.json').write_text(json.dumps({'scripts': menus, 'helper': helpers}, indent=2), encoding='utf-8')
    (ROOT / 'totals.json').write_text(json.dumps(totals, indent=2), encoding='utf-8')
    print(f'{len(menus)} script menus, {len(helpers)} MCM Helper configs')


if __name__ == '__main__':
    main()
