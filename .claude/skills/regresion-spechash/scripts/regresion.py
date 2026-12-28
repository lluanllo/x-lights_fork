"""regresion.py guardar|comparar <cases.json> [--exe X]: generates each case and keeps or compares its specHash."""
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
mode, cases_path = sys.argv[1], Path(sys.argv[2])
exe = sys.argv[sys.argv.index('--exe') + 1] if '--exe' in sys.argv else str(ROOT / 'bin' / 'xLights.exe')
assert mode in ('guardar', 'comparar'), mode
data = json.loads(cases_path.read_text(encoding='utf-8'))
show = Path(data['show'])
if 'ActiveState="Active"' in (show / 'xlights_networks.xml').read_text(encoding='utf-8', errors='replace'):
    sys.exit('the show has an active controller: use a copy with every controller inactive')
kept = cases_path.with_suffix('.hashes.json')
before = json.loads(kept.read_text(encoding='utf-8')) if kept.exists() else {}
now, bad = {}, 0
for c in data['casos']:
    name = 'regresion-' + re.sub(r'\W+', '-', c['nombre'])
    out = Path(tempfile.mkdtemp(prefix='regresion-')) / 'informe'
    made = [show / (name + e) for e in ('.xsq', '.composer.json', '.fseq', '.xbkp')]
    if any(p.exists() for p in made):
        sys.exit('%s is already in the show; remove it first' % name)
    try:
        r = subprocess.run([exe, '-s', str(show), '--composer-generate', c['audio'], '--name', name + '.xsq', '--out', str(out), *data.get('base', []), *c.get('args', [])],
                           stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding='utf-8', errors='replace')
        summary = out / 'summary.json'
        h = json.loads(summary.read_text(encoding='utf-8')).get('specHash') if summary.exists() else None
    finally:
        for p in made:  # only what this run made: none was there before
            p.unlink(missing_ok=True)
        shutil.rmtree(out.parent, ignore_errors=True)
    now[c['nombre']] = h
    old = before.get(c['nombre'])
    state = 'no hash (exit %d)' % r.returncode if not h else 'kept' if mode == 'guardar' else 'same' if h == old else 'DIFFERENT, was %s' % old
    bad += not h or (mode == 'comparar' and h != old)
    print('%-28s %s %s' % (c['nombre'], h, state))
if mode == 'guardar':
    kept.write_text(json.dumps(now, indent=1), encoding='utf-8')
sys.exit(1 if bad else 0)
