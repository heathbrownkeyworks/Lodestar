"""Writes the survey's table of menus (build/mcm-survey/table.md) from menus.json, for docs/design/02-mcm-survey.md.

  py -3 tools/mcm-survey/table.py
"""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / 'build' / 'mcm-survey'

menus = json.loads((ROOT / 'menus.json').read_text(encoding='utf-8'))
rows = []
for m in menus['scripts']:
    adds = sum(v for k, v in m['calls'].items() if k.startswith('Add'))
    src = (ROOT / 'psc' / f"{m['script']}.psc").read_text(encoding='utf-8', errors='replace')
    found = re.search(r'Pages = new String\[(\d+)\]', src, re.I)
    pages = int(found.group(1)) if found else (1 if adds else 0)
    notes = []
    if m['helper']:
        notes.append('MCM Helper')
    if any(c.endswith('ST') for c in m['calls']):
        notes.append('states')
    if m['loopsInPageReset']:
        notes.append('lists built at run time')
    if m['customContent']:
        notes.append('logo ' + re.split(r'[/\\]', m['customContent'][0])[-1])
    if 'ShowMessage' in m['calls']:
        notes.append('asks yes/no')
    if {'AddKeyMapOption', 'AddKeyMapOptionST'} & set(m['calls']):
        notes.append('keys')
    if {'AddInputOption', 'AddInputOptionST'} & set(m['calls']):
        notes.append('typed text')
    if re.search('<font', src, re.I):
        notes.append('coloured text')
    written = 'from JSON' if m['helper'] and not adds else str(adds)
    rows.append((m['mod'], m['script'], pages or '–', written, m['lines'], ', '.join(notes)))

rows.sort(key=lambda r: r[0].lower())
lines = ['| Mod | Script | Pages | Options written | Lines | What stands out |', '|---|---|---:|---:|---:|---|']
lines += [f'| {r[0]} | `{r[1]}` | {r[2]} | {r[3]} | {r[4]} | {r[5]} |' for r in rows]
(ROOT / 'table.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print(f'{len(rows)} rows')
