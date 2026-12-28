"""probar_guardia.py: every rule of the guard with a case it must stop and one it must let through."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

HOOK = Path(__file__).with_name('guardia.py')
tmp = Path(tempfile.mkdtemp())
for name, state in (('activo', 'Active'), ('inactivo', 'Inactive')):
    (tmp / name).mkdir()
    (tmp / name / 'xlights_networks.xml').write_text('<Networks><Controller ActiveState="%s"/></Networks>' % state)
(tmp / 'show.xsq').write_text('x')
local = HOOK.parents[1] / 'protegidos.local.json'
guarded = json.loads(local.read_text(encoding='utf-8'))['rutas'][0] if local.exists() else None

B = lambda c: ('Bash', {'command': c})
P = lambda c: ('PowerShell', {'command': c})
W = lambda p: ('Write', {'file_path': str(p), 'content': ''})
cases = [
    (2, B('git push origin main')), (2, B('git push')), (2, B('git push --force fork x')), (2, B('git push fork +x')), (2, P('git push -f fork x')),
    (2, B('cd x && git reset --hard HEAD~1')), (0, B('git reset HEAD a.cpp')), (2, B('git clean -fd')), (2, B('git branch -D x')), (0, B('git branch -d x')),
    (2, B('git add .')), (2, B('git add -A')), (2, B('git add plans')), (0, B('git add plans/show-composer/referencia/README.md')), (2, B('git add a/b.fseq')), (2, B('git add -f x/xlights_networks.xml')),
    (2, B('git checkout -- .')), (0, B('git checkout -b rama')), (2, B('git commit -am x')), (0, B('git log --oneline -3')),
    (0, B("cat > n.md <<'E'\ngit push origin main\ngit add .\nE")),
    (2, B('bin/xLights.exe --headless -s "%s" a.xsq' % (tmp / 'activo'))), (0, B('bin/xLights.exe --headless -s "%s" a.xsq' % (tmp / 'inactivo'))),
    (2, W(tmp / 'show.xsq')), (0, W(tmp / 'nuevo.md')),
]
if guarded:
    cases += [(2, W(guarded + '/a.txt')), (2, B('rm -rf "%s/x"' % guarded)), (0, B('ls "%s"' % guarded)), (0, B('cp "%s/a" /tmp/b' % guarded))]
bad = 0
for expected, (tool, data) in cases:
    r = subprocess.run([sys.executable, '-I', str(HOOK)], input=json.dumps({'tool_name': tool, 'tool_input': data}), capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode != expected:
        bad += 1
        print('FALLA: esperado %d, salio %d: %s %s' % (expected, r.returncode, data, r.stderr.strip()[-200:]))
print('%d casos, %d fallos' % (len(cases), bad))
sys.exit(1 if bad else 0)
