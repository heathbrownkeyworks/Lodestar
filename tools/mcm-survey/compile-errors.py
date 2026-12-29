"""Sorts the errors of compiling the mods' decompiled menu scripts against Lodestar's SKI_ scripts
(build/compile-check/log.txt): which are about SkyUI's API, and which are about anything else (a script of
another mod or SKSE plugin that is not on the import path, or what Champollion wrote that the compiler rejects).

  py -3 tools/mcm-survey/compile-errors.py
"""
import collections
import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[2] / 'build'
log = (BUILD / 'compile-check' / 'log.txt').read_text(encoding='utf-8', errors='replace')
errors = re.findall(r'([^\\/\n]+\.psc)\((\d+),\d+\): (.+)', log)
print(len(errors), 'errors in', len({e[0] for e in errors}), 'scripts')

api = set()
for line in (BUILD / 'lodestar-psc' / 'SKI_ConfigBase.psc').read_text(encoding='utf-8', errors='replace').splitlines():
    m = re.match(r'^\s*(?:\w+(?:\[\])?\s+)?function\s+(\w+)', line, re.I)
    if m:
        api.add(m.group(1).lower())
api -= {'get', 'set'}

kinds = collections.Counter()
about = []
for script, line, message in errors:
    words = {w.lower() for w in re.findall(r'\w+', message)}
    if words & api or 'ski_' in message.lower():
        about.append((script, line, message))
    kinds[re.sub(r'"[^"]*"', '"..."', message)[:100]] += 1
for kind, n in kinds.most_common(25):
    print(f'{n:5}  {kind}')
print(f'--- {len(about)} errors name SkyUI\'s API:')
for e in about[:40]:
    print('  ', e)
