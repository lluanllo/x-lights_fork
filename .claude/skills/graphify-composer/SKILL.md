---
name: graphify-composer
description: Consultar o actualizar el grafo de código del Composer (quién llama a quién, camino entre dos símbolos). Úsala para orientarte antes de leer archivos grandes.
---
Grafo local en `graphify-out/` (fuera de git), solo de código, sin LLM. El alcance está en `.graphifyignore`.

```bash
graphify query "quién decide que una figura descanse" --budget 1200
graphify path "DirectStage" "PublishNewFile"
graphify explain "StagePresence"
graphify update .            # tras cambiar código: segundos y sin coste
```
- Pregunta con nombres de símbolos en inglés: encuentra mejor.
- **Es un índice, no una prueba.** Una arista `INFERRED` puede ser falsa. Confirma en el código y cita `archivo:línea`.
- Si dice menos que Grep, usa Grep.
