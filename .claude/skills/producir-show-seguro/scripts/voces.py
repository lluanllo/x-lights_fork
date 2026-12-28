"""voces.py <lyrics-alignment.json> <out corrections.json> --principal "Face" --coro "Face;Face": who sings what.

The lead face sings every phrase; the choir joins, all together, on the lines sung more than once. The
alignment comes from the report of a first generation with the same lyrics. An existing <out> keeps the rest
of its corrections."""
import argparse
import collections
import json
import os
import re

ap = argparse.ArgumentParser()
ap.add_argument('alignment')
ap.add_argument('out')
ap.add_argument('--principal', required=True)
ap.add_argument('--coro', default='')
a = ap.parse_args()
phrases = [p for p in json.load(open(a.alignment, encoding='utf-8'))['phrases'] if p['startMS'] >= 0 and not p.get('instrumental')]
key = lambda p: re.sub(r'[^\w ]', '', p['text'].lower()).strip()
times = collections.Counter(map(key, phrases))
choir = [f.strip() for f in a.coro.split(';') if f.strip()]
data = json.load(open(a.out, encoding='utf-8')) if os.path.exists(a.out) else {'schemaVersion': 5}
voice = lambda i, name, role, faces: {'id': i, 'name': name, 'role': role, 'delivery': 'sung', 'faces': faces, 'facesOff': False, 'source': 'manual', 'reviewed': False}
data['voices'] = [voice('v:voz-principal', 'Voz principal', 'lead', [a.principal])] + ([voice('v:coros', 'Coros', 'chorus', choir)] if choir else [])
repeated = {k for k, n in times.items() if n > 1}
if sum(times[k] for k in repeated) > 0.6 * len(phrases):
    # Nearly everything comes back: the choir keeps to the lines sung most, up to four in ten.
    kept, total = set(), 0
    for k, n in times.most_common():
        if n > 1 and total + n <= 0.4 * len(phrases):
            kept.add(k)
            total += n
    repeated = kept or {times.most_common(1)[0][0]}
joined = 0
data['lyrics'] = []
for p in phrases:
    both = bool(choir) and key(p) in repeated
    joined += both
    data['lyrics'].append({'level': 'voice', 'targetId': p['id'], 'state': 'confirmed', 'voices': ['v:voz-principal'] + (['v:coros'] if both else []), 'delivery': ''})
json.dump(data, open(a.out, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
print('%d phrases, the choir joins %d' % (len(phrases), joined))
