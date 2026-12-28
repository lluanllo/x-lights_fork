# Lo que el Composer usa del motor de xLights

La arquitectura general está en `AGENTS.md` §2. Aquí, solo los puntos de contacto.

| Pieza | Dónde | Para qué |
|---|---|---|
| Contexto sin ventana | `src-core/render/HeadlessRenderContext.cpp` (`LoadShowFolder`) | abrir layout y secuencias. **Cargar un show pregunta por red a sus controladores activos** |
| Lectura y guardado de `.xsq` | `src-core/render/SequenceFile.cpp` | el Composer no escribe XML a mano: usa el de xLights |
| Elementos y efectos | `src-core/render/SequenceElements.h` | construir la secuencia en memoria |
| Ajustes de cada efecto | `resources/effectmetadata/*.json` | validar parámetros (`TemplateLibrary.h`, `CheckSetting`) |
| Rutas de medios | `src-core/utils/FileUtils.cpp` (`FixFile`) | ver `SEQUENCING_AND_XSQ.md` |

**Cambios del fork fuera del Composer** (respecto a la base `37c29d698`):
- `src-core/effects/StageFieldEffect.cpp`: efecto nuevo; dibuja un campo de luz sobre toda la casa (`src-core/composer/ProceduralField.h`). Un xLights oficial no lo conoce.
- `src-core/effects/TextEffect.cpp`, `src-core/render/D2DTextDrawingContext.cpp`: texto.
- `src-core/lyrics/LRCParser.cpp`, `src-core/lyrics/SRTParser.cpp`.
- `src-core/render/SequenceFile.cpp`: la duración se redondea (`GetSequenceDurationMS`).
- `src-ui-wx/sequencer/LyricSyncDialog.cpp`, `src-ui-wx/xLightsApp.cpp` (toda la CLI).
