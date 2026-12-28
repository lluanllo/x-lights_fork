---
name: regresion-spechash
description: Comprobar que un cambio de código no altera los shows que ya se generaban (specHash) y comparar renders. Úsala cuando toques planificación, coreografía, escena, color, medios o recursos.
---
El `specHash` resume toda la secuencia. Mismas entradas y semilla, mismo hash. Si cambia sin querer, hay una regresión.

```bash
python .claude/skills/regresion-spechash/scripts/regresion.py guardar  casos.json   # con el ejecutable de antes
python .claude/skills/regresion-spechash/scripts/regresion.py comparar casos.json   # con el de ahora
```
`casos.json` es **privado**: vive fuera del repositorio y nombra canciones y carpetas de la persona.
```json
{"show": "<copia con controladores inactivos>", "base": ["--profile", "<perfil>"],
 "casos": [{"nombre": "equilibrado", "audio": "<mp3>", "args": ["--seed", "7", "--art-direction", "calibrated"]}]}
```
Las ediciones de `ShowComposer/stage` y `ShowComposer/color` de esa canción también son entradas: que no cambien entre las dos pasadas.

- Hash distinto a propósito: dilo en la PR y en la nota de versión.
- Hash distinto sin querer: compara `composition-plan.json`, `choreography.json` y `stage-score.json`; el primero que difiera señala el módulo.
- Dos renders: `bin/xLights.exe --fseqcmp [-s <show>] a.fseq b.fseq`. Los *shaders* y la física pueden variar; el resto, no.
