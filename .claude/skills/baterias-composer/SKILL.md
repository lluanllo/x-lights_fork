---
name: baterias-composer
description: Pasar las baterías de pruebas internas del Show Composer y comprobar la documentación. Úsala después de cambiar código del Composer o recursos.
---
```bash
python .claude/skills/baterias-composer/scripts/baterias.py                       # todas las que no piden show
python .claude/skills/baterias-composer/scripts/baterias.py stage plan            # solo esas
python .claude/skills/baterias-composer/scripts/baterias.py --show <copia> faces ui plan choreography
```
Escribe en una carpeta temporal y deja un registro por batería. Sale 1 si algo falla.

| Cambias | Pasa como mínimo |
|---|---|
| `SongAnalysis`, `MusicStructure` | analyzer |
| `Lyric*`, `SpanishPhonemizer` | lyrics |
| `CompositionPlan`, `ModelCapabilities` | plan |
| `Choreography`, `TemplateLibrary` | choreography |
| `Recipe*`, `SongVisualPlan` | recipe |
| `Stage*`, `CompositionSelector` | stage |
| `ShowPhrases`, `PhraseExtraction` | phrases |
| `Chromatic*`, `Color*` | color |
| `Media*`, `Visual*` | media, visual |
| `MusicAssist` | assist |
| `*Understanding`, `Figure*`, `Performance*` | understanding |
| `SequenceWriter`, `GenerationValidator` | validator, pipeline |
| el pipeline o varios módulos | todas |

- La salida **nunca** va dentro de una carpeta de show: `validator` falla 4 comprobaciones si su `--out` cuelga de una (detecta que la secuencia «pertenece» a otro show).
- `writer`, `faces` y `ui` necesitan `--show` con una copia de controladores inactivos.
- Compara el número de comprobaciones con el de la última vez: menos pruebas también es un fallo.

**Documentación:** `check_docs.py` comprueba que existen los archivos y símbolos citados en `plans/show-composer/referencia/`; `cli_reference.py` regenera `CLI_REFERENCE.md`.
