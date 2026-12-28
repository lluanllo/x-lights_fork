"""cli_reference.py: writes plans/show-composer/referencia/CLI_REFERENCE.md from the option table in xLightsApp.cpp."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
src = (ROOT / 'src-ui-wx' / 'xLightsApp.cpp').read_text(encoding='utf-8')
rows = re.findall(r'\{ wxCMD_LINE_(SWITCH|OPTION), "([^"]*)", "([^"]+)", "((?:[^"\\]|\\.)*)"', src)
main = [r for r in rows if r[2].startswith('composer-') and not r[2].endswith('-test')]
tests = [r for r in rows if r[2].startswith('composer-') and r[2].endswith('-test')]
own = {r[2] for r in main + tests}
extra = [r for r in rows if r[2] not in own and '--composer' in r[3]]
line = lambda r: '| `--%s`%s | %s |' % (r[2], '' if r[0] == 'SWITCH' else ' <v>', r[3].replace('\\"', '"').replace('|', '\\|'))
out = ['# Referencia de la CLI', '', 'Generado por `.claude/skills/baterias-composer/scripts/cli_reference.py` desde `src-ui-wx/xLightsApp.cpp`. No lo edites a mano.', '',
       'Con `-s <carpeta>` la carpeta tiene que ser una **copia con los controladores inactivos**. Códigos de salida habituales: 0 bien, 1 fallo, 2 rechazado, 3 cancelado.', '']
for title, group in (('Acciones', main), ('Baterías de pruebas', tests), ('Opciones de las acciones', extra)):
    out += ['## %s (%d)' % (title, len(group)), '', '| Opción | Qué hace |', '|---|---|'] + [line(r) for r in group] + ['']
(ROOT / 'plans/show-composer/referencia/CLI_REFERENCE.md').write_text('\n'.join(out), encoding='utf-8', newline='\n')
print('%d actions, %d batteries, %d options' % (len(main), len(tests), len(extra)))
