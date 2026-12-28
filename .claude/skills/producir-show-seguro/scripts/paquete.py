"""paquete.py --show SHOW --destino DIR --carpeta NAME seq.xsq ...: sequences with everything they name, in one folder.

xLights resolves a relative path against the show folder and the media folders, never next to the sequence,
so every path becomes '<NAME>/<file>': it works with the folder at the top of any show folder, or anywhere
once it is added as a media folder. Nothing is overwritten and the originals are only read."""
import argparse
import hashlib
import re
import shutil
import sys
from pathlib import Path
from xml.sax.saxutils import escape, unescape

MEDIA = re.compile(r'((?:FILEPICKERCTRL|TEXTCTRL|FILEPICKER)_[A-Za-z0-9_]*(?:Filename|FilePicker|File|Picture)[A-Za-z0-9_]*=)([^,"<|]+\.[A-Za-z0-9]{2,5})')


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


ap = argparse.ArgumentParser()
ap.add_argument('--show', required=True)
ap.add_argument('--destino', required=True)
ap.add_argument('--carpeta', required=True)
ap.add_argument('secuencias', nargs='+')
a = ap.parse_args()
show, out = Path(a.show), Path(a.destino) / a.carpeta
if out.exists():
    sys.exit('already there, nothing done: %s' % out)
flat, missing, texts = {}, [], {}


def take(ref):
    src = Path(ref) if re.match(r'^(?:[A-Za-z]:|[\\/])', ref) else show / ref
    if not src.is_file():
        missing.append(ref)
        return ref
    if src not in flat:
        name = src.name
        if any(v.lower() == name.lower() and sha(k) != sha(src) for k, v in flat.items()):
            name = '%s-%s%s' % (src.stem, sha(src)[:8], src.suffix)
        flat[src] = name
    return a.carpeta + '/' + flat[src]


for q in map(Path, a.secuencias):
    t = q.read_text(encoding='utf-8')
    t = MEDIA.sub(lambda m: m.group(1) + escape(take(unescape(m.group(2).strip(), {'&quot;': '"'}))), t)
    t = re.sub(r'(<mediaFile>)([^<]+)(</mediaFile>)', lambda m: m.group(1) + escape(take(unescape(m.group(2)))) + m.group(3), t)
    texts[q] = t
if missing:
    sys.exit('missing files, nothing done:\n  ' + '\n  '.join(sorted(set(missing))))
out.mkdir(parents=True)
for src, name in flat.items():
    shutil.copy2(src, out / name)
for q, t in texts.items():
    (out / q.name).write_text(t, encoding='utf-8', newline='')
    if q.with_suffix('.fseq').exists():
        shutil.copy2(q.with_suffix('.fseq'), out)
print('%d sequences, %d files, %.0f MB in %s' % (len(texts), len(flat), sum(p.stat().st_size for p in out.iterdir()) / 1e6, out))
