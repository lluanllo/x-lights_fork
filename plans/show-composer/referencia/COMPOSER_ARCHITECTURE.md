# Arquitectura del Composer

Núcleo sin wx en `src-core/composer/`; ventana en `src-ui-wx/composer/` (`ShowComposerDialog.cpp`); CLI en `src-ui-wx/xLightsApp.cpp`.

## Etapas

`GenerateShow` (`ShowGenerationPipeline.cpp`) ejecuta en orden; si una falla, no se publica nada:

| Etapa | Función | Hace |
|---|---|---|
| Inputs | `CheckInputs` | valida rutas; **rechaza si la salida ya existe** |
| Layout | `LoadLayout` | modelos, roles y capacidades |
| Analysis | `AnalyzeAudio` | música |
| Lyrics | `PrepareLyrics` | letra, tiempos, voces, caras |
| Plan | `PlanShow` | quién hace qué; tema; recetas; medios |
| Choreography | `ChoreographShow` | qué efecto; escena; color |
| Spec | `BuildSequence` | `SequenceSpec`, datos planos |
| Write | `WriteAndPublish` | temporal, reabrir, validar, renderizar, publicar |

`GenerationRequest` son las entradas; `GenerationRun`, todo lo que va produciendo cada etapa. Las etapas se pueden ejecutar hasta una dada, y así se prueban.

## Módulos por tarea

| Tarea | Archivos |
|---|---|
| Oír | `SongAnalysis`, `MusicStructure`, `AudioUnderstanding`, `VocalUnderstanding`, `MusicAssist` |
| Letra | `LyricDocument`, `LyricAligner`, `SpanishPhonemizer`, `PerformanceMapping` |
| Conocer la casa | `ModelCapabilities`, `FigureGeometry`, `FigureSemantics`, `StageSpace` |
| Planificar | `CompositionPlan`, `VisualDirection`, `SongVisualPlan`, `RecipeLibrary` |
| Efectos | `Choreography`, `TemplateLibrary` |
| Escena | `StageDirector`, `CompositionSelector`, `StagePresence`, `ProceduralField` |
| Color | `ChromaticDirector`, `ColorSpace` |
| Imagen y vídeo | `MediaLibrary`, `MediaAnalysis`, `VisualModel`, `MediaStoryboard`, `MediaDirection`, `MediaFraming` |
| Escribir | `SequenceWriter`, `GenerationSidecar` |
| Comprobar | `GenerationValidator`, `StageCheck`, `ColorCheck`, `RenderUnderstanding`, `ProductionCheck` |
| Aprender | `ShowPhrases`, `PhraseExtraction`, `ReferenceStudy`, `SequenceComparison`, `ArtisticPreferences`, `VisualReview` |

## Quién manda sobre quién

1. **Lo que decide una persona** (correcciones, ediciones, bloqueos: `DecisionState::ManualEdit`, `DecisionState::Locked`) gana siempre.
2. El director de escena (`DirectStage`) manda sobre los efectos del plan: en los niveles `Presence` y superiores, la presencia apaga lo que no participa (`StagePresence.cpp`). **Un efecto que «desaparece» casi siempre lo ha apagado la presencia.**
3. Una cara cantando, un texto, una imagen y un vídeo están protegidos (`Protected` en `StagePresence.cpp`).

## Dos maneras de hacer el show

| | Coreografía (por defecto) | Frases (`--phrases`) |
|---|---|---|
| De dónde sale | plantillas, recetas y director de escena | trozos de shows terminados sobre el mismo layout |
| Quién decide la escena | `DirectStage` | `ComposeFromPhrases`: energía, longitud, tempo, continuidad y repetición |
| Qué pone siempre el Composer | todo | caras y letra con una máscara debajo; imágenes y vídeos, encima de lo que haga la pantalla (`PutPhrasesUnder`) |
| Efectos del autor | — | `authored`: lo raro que traigan se avisa, no detiene el show |

## Niveles

- Automatización: `AutomationLevel` (conservador, equilibrado, creativo).
- Arte: `ArtLevel`, acumulativo; `Calibrated` es el que usa la CLI con `--art-direction calibrated`.

## Reglas de diseño

- Determinista: misma entrada y semilla, mismo `specHash`. Todo azar sale de la semilla y de la clave de la escena.
- Cada decisión lleva su razón (`Reason`), que acaba en el informe.
