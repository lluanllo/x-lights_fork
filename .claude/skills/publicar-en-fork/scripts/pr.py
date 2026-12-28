"""pr.py abrir "<title>" <body.md> | ci | estado | fusionar <n>: the fork's pull requests through GitHub's API (there is no gh here)."""
import json
import re
import subprocess
import sys
import urllib.request

run = lambda *a, **k: subprocess.run(a, capture_output=True, text=True, encoding='utf-8', **k).stdout.strip()
repo = re.search(r'github\.com[:/]([^/]+/[^/.]+)', run('git', 'remote', 'get-url', 'fork')).group(1)
branch = run('git', 'branch', '--show-current')
cred = run('git', 'credential', 'fill', input='protocol=https\nhost=github.com\n\n')
token = dict(l.split('=', 1) for l in cred.splitlines() if '=' in l)['password']


def call(method, path, data=None):
    req = urllib.request.Request('https://api.github.com/repos/%s/%s' % (repo, path), method=method, data=json.dumps(data).encode() if data is not None else None,
                                 headers={'Authorization': 'token ' + token, 'Accept': 'application/vnd.github+json', 'User-Agent': 'composer-pr'})
    with urllib.request.urlopen(req) as r:
        text = r.read()
        return json.loads(text) if text else {}


what = sys.argv[1]
if what == 'abrir':
    r = call('POST', 'pulls', {'title': sys.argv[2], 'head': branch, 'base': 'main', 'body': open(sys.argv[3], encoding='utf-8').read()})
    print(r['number'], r['html_url'])
elif what == 'ci':
    call('POST', 'actions/workflows/include_policy.yml/dispatches', {'ref': branch})
    print('started on ' + branch)
elif what == 'estado':
    for r in call('GET', 'actions/runs?branch=%s&per_page=5' % branch)['workflow_runs']:
        print(r['name'], r['status'], r['conclusion'], r['head_sha'][:9])
elif what == 'fusionar':
    r = call('PUT', 'pulls/%s/merge' % sys.argv[2], {'merge_method': 'merge'})
    print(r.get('merged'), r.get('sha'), r.get('message'))
