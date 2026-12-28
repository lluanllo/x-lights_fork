"""check_docs.py: every file, option and symbol the reference and the Claude setup name must exist."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
docs = list((ROOT / 'plans/show-composer/referencia').glob('*.md')) + [p for p in (ROOT / '.claude').rglob('*.md')]
code = subprocess.run(['git', '-C', str(ROOT), 'ls-files'], capture_output=True, text=True, encoding='utf-8').stdout.splitlines()
names = {Path(f).name for f in code} | {Path(f).stem for f in code}
text = '\n'.join(p.read_text(encoding='utf-8', errors='replace') for d in ('src-core/composer', 'src-core/utils', 'src-core/render', 'src-core/lyrics', 'src-ui-wx/composer') for p in (ROOT / d).glob('*.*') if p.suffix in ('.h', '.cpp'))
app = (ROOT / 'src-ui-wx/xLightsApp.cpp').read_text(encoding='utf-8')
words = set(re.findall(r'\w+', text + app))
bad = []
for d in docs:
    body = re.sub(r'```.*?```', '', d.read_text(encoding='utf-8'), flags=re.S)
    for t in re.findall(r'`([^`\n]+)`', body):
        if re.match(r'^(?:src-|resources/|plans/|ci_scripts/|xLights/|\.claude/)[^\s<*{]+$', t):
            if not (ROOT / t).exists():
                bad.append((d, 'file', t))
        elif re.match(r'^--(?:composer-)?[a-z-]+$', t):
            if '"%s"' % t[2:] not in app and t not in ('--force', '--show'):
                bad.append((d, 'option', t))
        elif re.match(r'^[A-Z][a-z]+(?:[A-Z][a-z0-9]*)+$', t):
            if t not in words and t not in names:
                bad.append((d, 'symbol', t))
for d, kind, t in bad:
    print('%s: no such %s: %s' % (d.relative_to(ROOT), kind, t))
print('%d documents, %d broken references' % (len(docs), len(bad)))
sys.exit(1 if bad else 0)
