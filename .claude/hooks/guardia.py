"""Guardia: a PreToolUse hook that stops what is never right in this repository.

Reads the tool call on stdin. Exit 0 with no output: no opinion. Exit 2: blocked, with the reason on
stderr. It only judges what a command says literally; it is a seat belt, not a sandbox.
Private paths live in .claude/protegidos.local.json ({"rutas": [...]}), which git ignores.
"""
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PRIVATE_EXT = r'\.(?:xsq|fseq|eseq|xbkp|jbkp|mp3|wav|flac|m4a|ogg|mp4|avi|mov|mkv|lrc|srt|zip)'
PRIVATE_NAME = r'xlights_(?:rgbeffects|networks)\.xml|\.composer\.json|\.edits\.json|recipes\.json|protegidos\.local\.json'
PRIVATE = re.compile(r'(?:' + PRIVATE_EXT + r'|' + PRIVATE_NAME + r')$', re.I)
SECRET = re.compile(r'gsk_[A-Za-z0-9]{20,}|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|sk-[A-Za-z0-9_-]{24,}|AIza[A-Za-z0-9_-]{30,}|-----BEGIN [A-Z ]*PRIVATE KEY')


def block(reason):
    print('BLOQUEADO: ' + reason, file=sys.stderr)
    sys.exit(2)


def norm(p):
    p = str(p).strip('"\'').replace('\\', '/')
    m = re.match(r'^/([a-zA-Z])(/|$)', p)
    if m:
        p = m.group(1) + ':/' + p[3:]
    return p.rstrip('/').lower()


def protected():
    try:
        data = json.loads((ROOT / '.claude' / 'protegidos.local.json').read_text(encoding='utf-8'))
        return [norm(p) for p in data.get('rutas', [])]
    except (OSError, ValueError):
        return []


def git(*args):
    r = subprocess.run(['git', '-C', str(ROOT), *args], capture_output=True, text=True, encoding='utf-8', errors='replace')
    return r.stdout if r.returncode == 0 else ''


def check_git(part):
    m = re.search(r'(?:^|[\s(&])git(?:\.exe)?\s+((?:-[Cc]\s+\S+\s+|--?\S+\s+)*)([a-z-]+)(.*)$', part, re.S)
    if not m:
        return
    verb, rest = m.group(2), ' ' + m.group(3).strip() + ' '
    words = rest.split()
    if verb == 'push':
        if re.search(r'\s(?:--force\S*|-[a-zA-Z]*f[a-zA-Z]*|--mirror|--delete|-d)\s', rest) or re.search(r'\s["\']?[+:]\S', rest):
            block('push forzado o que borra. La historia publicada no se reescribe.')
        target = next((w for w in words if not w.startswith('-') and not re.match(r'\d?>', w)), None)
        if target != 'fork':
            block('solo se sube a "fork", y hay que nombrarlo: git push fork <rama>.')
        check_push()
    elif verb == 'reset' and '--hard' in words:
        block('git reset --hard descarta trabajo. Pide permiso a la persona.')
    elif verb == 'clean' and re.search(r'\s-[a-zA-Z]*f|--force', rest):
        block('git clean -f borra archivos sin seguimiento. Pide permiso a la persona.')
    elif verb == 'branch' and re.search(r'\s-D\s|--delete\s+--force', rest):
        block('git branch -D puede perder commits. Usa -d o pide permiso.')
    elif verb in ('checkout', 'restore') and re.search(r'\s(?:--\s+)?\.\s', rest) and '--staged' not in words:
        block('descartaria todos los cambios sin confirmar. Nombra los archivos.')
    elif verb in ('filter-branch', 'filter-repo'):
        block('reescribe la historia.')
    elif verb == 'add':
        if re.search(r'\s(?:-A|--all|-u|\.|\./|\*|plans/?|plans/show-composer/?)\s', rest):
            block('anade archivos concretos: un "add" general mete .idea y plans/show-composer.zip.')
        for w in words:
            if PRIVATE.search(w.strip('"\'')):
                block('archivo privado: ' + w)
    elif verb == 'commit':
        if re.search(r'\s-[a-zA-Z]*a[a-zA-Z]*\s|--all\s', re.split(r'\s-m|\s--message|\s-F|<<', rest)[0] + ' '):
            block('git commit -a: anade antes los archivos concretos.')
        bad = [f for f in git('diff', '--cached', '--name-only', '--diff-filter=AMR').splitlines() if PRIVATE.search(f)]
        if bad:
            block('hay archivos privados preparados: ' + ', '.join(bad[:5]))
        check_secrets(git('diff', '--cached', '-U0'))


def check_secrets(diff):
    name = ''
    for line in diff.splitlines():
        if line.startswith('+++ '):
            name = line[6:]
        elif line.startswith('+') and SECRET.search(line):
            block('parece que hay una clave en ' + name + '. No se muestra.')


def check_push():
    if not git('rev-parse', '--verify', '-q', 'fork/main'):
        return
    bad = [f for f in git('diff', '--name-only', '--diff-filter=AMR', 'fork/main...HEAD').splitlines() if PRIVATE.search(f)]
    if bad:
        block('los commits llevan archivos privados: ' + ', '.join(bad[:5]))
    check_secrets(git('diff', '-U0', 'fork/main...HEAD'))


def check_xlights(part):
    if not re.search(r'xlights[^\s"\']*(?:\.exe)?["\']?\s', part, re.I) or '-s' not in part:
        return
    for m in re.finditer(r'\s-s\s+(?:"([^"]+)"|\'([^\']+)\'|(\S+))', part):
        path = next(g for g in m.groups() if g)
        w = re.match(r'^\$\(\s*(?:w|cygpath\s+-w)\s+(.+?)\s*\)$', path)
        path = norm(w.group(1) if w else path)
        if '$' in path:
            continue  # a variable: nothing can be read from here
        try:
            xml = Path(path, 'xlights_networks.xml').read_text(encoding='utf-8', errors='replace')
        except OSError:
            continue
        if re.search(r'ActiveState="Active"', xml):
            block('esa carpeta de show tiene un controlador activo y xLights le hablaria por la red. Usa una copia con ActiveState="Inactive".')


def check_shell(command):
    guarded = protected()
    body = re.sub(r"<<-?\s*'?\"?(\w+)'?\"?.*?^\1\s*$", ' ', command, flags=re.S | re.M)  # not what a here-document says
    for part in re.split(r'&&|\|\||;|\n|\|', body):
        check_git(part)
        check_xlights(part)
        low = part.replace('\\', '/').lower()
        low = re.sub(r'(^|[\s"\'=])/([a-z])/', r'\1\2:/', low)
        if re.search(r'(?:^|\s)(?:rm|rmdir|del|erase|move-item|mv|remove-item|clear-content|set-content|out-file|truncate)\s', low) or re.search(r'>\s*["\']?[a-z]:/', low):
            for p in guarded:
                if p in low:
                    block('toca una ruta protegida (' + p + '). Los originales no se cambian ni se borran.')


def main():
    try:
        call = json.load(sys.stdin)
    except ValueError:
        return
    tool, data = call.get('tool_name', ''), call.get('tool_input') or {}
    if tool in ('Bash', 'PowerShell'):
        check_shell(data.get('command', ''))
        return
    path = data.get('file_path') or data.get('notebook_path')
    if not path:
        return
    p = norm(path)
    for g in protected():
        if p == g or p.startswith(g + '/'):
            block('ruta protegida: ' + g)
    name = os.path.basename(p)
    if name != 'protegidos.local.json' and re.search(r'(?:' + PRIVATE_EXT + r'|xlights_(?:rgbeffects|networks)\.xml)$', name) and not name.endswith(('.lrc', '.srt')):
        if os.path.exists(path):
            block('no se edita a mano una secuencia, un audio, un layout ni una red que ya existe.')


main()
