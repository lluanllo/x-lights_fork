"""escanear.py [base]: what fork/main...HEAD would publish: secrets, private files, personal paths, private words."""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
base = sys.argv[1] if len(sys.argv) > 1 else 'fork/main'
git = lambda *a: subprocess.run(['git', '-C', str(ROOT), *a], capture_output=True, text=True, encoding='utf-8', errors='replace', check=True).stdout
patterns = {
    'secret': r'gsk_[A-Za-z0-9]{20,}|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_\w{30,}|sk-[A-Za-z0-9_-]{24,}|AIza[\w-]{30,}|PRIVATE KEY-----',
    'personal path': r'[A-Za-z]:[\\/]+Users[\\/]+\w+|/c/Users/\w+|[\w.+-]+@(?:gmail|hotmail|outlook)\.\w+',
}
try:
    words = json.loads((ROOT / '.claude/protegidos.local.json').read_text(encoding='utf-8')).get('palabras', [])
    if words:
        patterns['private word'] = '|'.join(re.escape(w) for w in words)
except (OSError, ValueError):
    pass
bad = 0
for f in git('diff', '--name-only', '--diff-filter=AMR', base + '...HEAD').splitlines():
    if re.search(r'\.(?:xsq|fseq|xbkp|mp3|wav|mp4|avi|zip|lrc|srt)$|xlights_(?:rgbeffects|networks)\.xml$|\.local\.json$|\.composer\.json$', f, re.I):
        bad += 1
        print('private file: ' + f)
name, number = '', 0
for line in git('diff', '-U0', base + '...HEAD').splitlines():
    if line.startswith('+++ '):
        name = line[6:]
    elif line.startswith('@@'):
        number = int(re.search(r'\+(\d+)', line).group(1)) - 1
    elif line.startswith('+'):
        number += 1
        for kind, p in patterns.items():
            if re.search(p, line, re.I if kind != 'secret' else 0):
                bad += 1
                print('%s: %s:%d' % (kind, name, number))
for m in git('log', '--format=%h %s %b', base + '..HEAD').splitlines():
    for kind, p in patterns.items():
        if re.search(p, m, re.I if kind != 'secret' else 0):
            bad += 1
            print('%s in a commit message' % kind)
print('%d findings' % bad)
sys.exit(1 if bad else 0)
