# Referencia técnica del Show Composer

Lo que el código hace hoy. Cada afirmación cita archivo, función o prueba. Los documentos `FASE*.md` de la
carpeta superior son historia: cuentan por qué se hizo así, no el estado actual.

| Si tocas o preguntas por… | Lee |
|---|---|
| qué usa el Composer del motor de xLights | `ENGINE_OVERVIEW.md` |
| etapas, módulos, dónde está cada cosa | `COMPOSER_ARCHITECTURE.md` |
| tempo, secciones, energía, voces | `AUDIO_ANALYSIS.md` |
| letra, sincronización, bocas, reparto de caras | `LYRICS_AND_FACES.md` |
| plan → efectos → `.xsq`, rutas de medios | `SEQUENCING_AND_XSQ.md` |
| perfiles, plantillas, recetas, caché, sidecar | `RESOURCE_SYSTEM.md` |
| una opción de línea de comandos | `CLI_REFERENCE.md` (generado) |
| compilar, baterías, regresión | `BUILD_AND_TEST.md` |
| qué plataforma está probada | `COMPATIBILITY.md` |
| qué se puede escribir y qué no | `FILE_SAFETY.md` |
| límites conocidos | `KNOWN_LIMITATIONS.md` |

**Estados:** ✅ implementado y probado · 🟡 parcial · 🧪 experimental · 📋 planificado · ❌ no implementado.

`python .claude/skills/baterias-composer/scripts/check_docs.py` comprueba que existen los archivos y símbolos citados.
