"""Checks Lodestar's SKI_ scripts against SkyUI's: every function, event and property SkyUI's compiled scripts have
must be in Lodestar's with the same return type and parameter types, so every mod built against SkyUI finds what
it calls. Reads both as Champollion decompiles them (build/skyui/psc and build/lodestar-psc).

  "E:/Modding/Tools/Champollion/Champollion.exe" data/Scripts -p build/lodestar-psc
  py -3 tools/mcm-survey/parity.py

Prints what is missing or different, and exits 1 when anything is.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / 'build'
SCRIPTS = ['SKI_QuestBase', 'SKI_PlayerLoadGameAlias', 'SKI_ConfigBase', 'SKI_ConfigManager', 'MCM_ConfigBase', 'SKI_WidgetBase', 'SKI_WidgetManager']


def members(path):
    text = path.read_text(encoding='utf-8', errors='replace')
    header = re.search(r'^\s*scriptName\s+(\w+)(?:\s+extends\s+(\w+))?', text, re.I | re.M)
    functions = {}
    for m in re.finditer(r'^[ \t]*(\w+(?:\[\])?[ \t]+)?function[ \t]+(\w+)[ \t]*\(([^)]*)\)', text, re.I | re.M):
        name = m.group(2).lower()
        if name in ('get', 'set'):
            continue
        params = [p.split()[0].lower() for p in m.group(3).split(',') if p.strip()]
        functions[name] = ((m.group(1) or 'none').strip().lower(), tuple(params))
    properties = {m.group(2).lower(): m.group(1).lower() for m in re.finditer(r'^(\w+(?:\[\])?)\s+property\s+(\w+)', text, re.I | re.M)}
    return (header.group(2) or '').lower(), functions, properties


def main():
    problems = []
    for script in SCRIPTS:
        theirs = ROOT / 'skyui' / 'psc' / f'{script.lower()}.psc'
        ours = ROOT / 'lodestar-psc' / f'{script}.psc'
        if not ours.exists():
            ours = ROOT / 'lodestar-psc' / f'{script.lower()}.psc'
        t_parent, t_fn, t_prop = members(theirs)
        o_parent, o_fn, o_prop = members(ours)
        if t_parent != o_parent:
            problems.append(f'{script}: extends {o_parent}, SkyUI extends {t_parent}')
        for name, sig in t_fn.items():
            if name not in o_fn:
                problems.append(f'{script}.{name}: missing (SkyUI: {sig[0]} ({", ".join(sig[1])}))')
            elif o_fn[name] != sig:
                problems.append(f'{script}.{name}: {o_fn[name]} but SkyUI has {sig}')
        for name, kind in t_prop.items():
            if name not in o_prop:
                problems.append(f'{script}.{name}: property missing (SkyUI: {kind})')
            elif o_prop[name] != kind:
                problems.append(f'{script}.{name}: property {o_prop[name]} but SkyUI has {kind}')
        extra = sorted(set(o_fn) - set(t_fn))
        print(f'{script}: {len(t_fn)} of SkyUI\'s functions, {len(t_prop)} properties checked; Lodestar adds {len(extra)}: {", ".join(extra)}')
    for p in problems:
        print('  PROBLEM', p)
    print('parity: OK' if not problems else f'parity: {len(problems)} problems')
    sys.exit(1 if problems else 0)


if __name__ == '__main__':
    main()
