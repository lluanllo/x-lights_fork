# Recursos, caché y sidecar

## En el repositorio: `resources/composer/`

| Recurso | Lector | Qué es |
|---|---|---|
| `templates/*.json` | `LoadTemplateLibrary` | cómo usar un efecto en un tipo de figura |
| `profiles/*.json`, `neutral-starter-profile.json` | `StyleProfile` (`CompositionPlan.h`) | estilo: densidades, preferencias, pesos de plantillas, conjunto |
| `palettes.json` | `TemplateLibrary.cpp` | paletas |
| `themes.json` | `LoadThemeCatalog` | temas |
| `visual-concepts.json` | `MediaAnalysis.cpp` | conceptos para clasificar imágenes |

Cada parámetro se contrasta con `resources/effectmetadata/`. **Cambiar un recurso cambia el `specHash` de los shows que lo usan.** Los recursos se copian a `bin/` al enlazar.

## En la carpeta del show: `ShowComposer/`

`media-library.json`, `media-cache/`, `media-derived/`, `understanding/<audio>/`, `stage/`, `color/`, `recipes/`, `preferences/`, `corrections/`, `cache/`, `figures/`, `roles/`.

`media-derived/` **no es una caché desechable**: la secuencia apunta a esos archivos.

`stage/<audio>.edits.json` y `color/<audio>.edits.json` son decisiones de una persona y se aplican solas al generar esa canción. Para una base limpia hay que apartarlas.

## Junto a la secuencia

`<nombre>.composer.json` (`GenerationSidecar.cpp`, `SIDECAR_SCHEMA_VERSION`): cómo se hizo y todas las correcciones. La secuencia funciona sin él.

## Aprender de shows terminados

| Herramienta | Produce | Uso |
|---|---|---|
| `--composer-reference-study` (`RunReferenceStudy`) | `stats.json`, `timeline.csv`, imágenes | medir un show |
| `--composer-reference-profile` (`BuildReferenceProfile`) | perfil de estilo | `--profile` |
| `--composer-recipe-extract` (`RunRecipeExtraction`) | recetas: qué efectos van juntos, en qué familias y capas | `--recipes` |
| `--composer-phrases-extract` (`RunPhraseExtraction`) | frases: trozos enteros de shows terminados | `--phrases` (trozos) o `--hand` (gestos), solo en el mismo layout |
| `--composer-compare` (`CompareSequences`) | diferencias entre lo generado y lo corregido | aprendizaje con permiso |

Las recetas y las frases de shows comprados o de la familia **no se publican**.
