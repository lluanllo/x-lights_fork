"""baterias.py [--exe X] [--show COPY] [--out DIR] [name ...]: the Composer's internal test batteries."""
import argparse
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
ALONE = ['analyzer', 'lyrics', 'plan', 'choreography', 'recipe', 'stage', 'color', 'media', 'visual', 'assist', 'learning', 'understanding', 'validator', 'pipeline', 'phrases', 'hand']
WITH_SHOW = ['faces', 'writer', 'ui']

ap = argparse.ArgumentParser()
ap.add_argument('--exe', default=str(ROOT / 'bin' / 'xLights.exe'))
ap.add_argument('--show')
ap.add_argument('--out')
ap.add_argument('--jobs', type=int, default=7)
ap.add_argument('names', nargs='*')
a = ap.parse_args()
names = a.names or ALONE
unknown = [n for n in names if n not in ALONE + WITH_SHOW]
if unknown:
    sys.exit('no such battery: %s (there are: %s)' % (', '.join(unknown), ', '.join(ALONE + WITH_SHOW)))
out = Path(a.out or tempfile.mkdtemp(prefix='baterias-'))
for p in [out, *out.parents]:
    if (p / 'xlights_networks.xml').exists():
        sys.exit('the output is inside a show folder: ' + str(p))
if a.show:
    net = Path(a.show, 'xlights_networks.xml')
    if not net.exists() or 'ActiveState="Active"' in net.read_text(encoding='utf-8', errors='replace'):
        sys.exit('--show needs a copy of a show with every controller inactive')
out.mkdir(parents=True, exist_ok=True)


def battery(n):
    if n in WITH_SHOW and not a.show:
        return False, '%-14s skipped: needs --show' % n
    target = 'prueba-%s.xsq' % n if n in ('faces', 'writer') else str(out / n)
    cmd = [a.exe] + (['-s', a.show] if a.show else []) + ['--composer-%s-test' % n, '--out', target]
    log = out / (n + '.log')
    with open(log, 'wb') as f:
        code = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT).returncode
    text = log.read_text(encoding='utf-8', errors='replace')
    counts = re.findall(r'(\d+) checks passed, (\d+) failed', text)
    bad = code != 0 or any(int(x[1]) for x in counts)
    said = '%-14s %s  %s' % (n, 'FAILED' if bad else 'ok    ', ', '.join('%s passed / %s failed' % c for c in counts) or 'exit %d' % code)
    if bad:
        said += ''.join('\n    ' + l.strip()[:220] for l in [l for l in text.splitlines() if re.match(r'\s*FAIL', l)][:15])
    return bad, said


# On a show each battery writes in its folder, so those go one at a time.
failed = 0
with ThreadPoolExecutor(1 if a.show else a.jobs) as pool:
    for bad, said in pool.map(battery, names):
        failed += bad
        print(said, flush=True)
print('logs: %s' % out)
sys.exit(1 if failed else 0)
