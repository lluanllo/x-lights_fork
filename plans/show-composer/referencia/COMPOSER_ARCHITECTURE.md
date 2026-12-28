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

## Tres maneras de hacer el show

| | Coreografía (por defecto) | Frases (`--phrases`) | Construir (`--hand`) |
|---|---|---|---|
| De dónde sale | plantillas, recetas y director de escena | trozos de shows terminados sobre el mismo layout | gestos sueltos aprendidos de esos shows, colocados sobre los compases, la batería y las voces de **esta** canción |
| Quién decide la escena | `DirectStage` | `ComposeFromPhrases`: energía, longitud, tempo, continuidad y repetición | `BuildByHand` (`ShowHand.cpp`): velocidad que se siente, fuerza de la escena y a qué respondía cada gesto |
| Qué pone siempre el Composer | todo | caras y letra con una máscara debajo; imágenes y vídeos, encima de lo que haga la pantalla (`PutPhrasesUnder`) | lo mismo |
| Efectos del autor | — | `authored`: lo raro que traigan se avisa, no detiene el show | `authored`, igual |

### Cómo construye `--hand`

Lo que enseñan los shows medidos: casi todo empieza en una marca (compás, golpe, batería, frase, cambio de parte), cada figura repite un mismo gesto que dura hasta la marca siguiente, y al volver solo cambia la dirección o el color.

1. `ShowPhrases` anota a qué marca respondía cada efecto (`PhraseAnchor`), por la forma de la pista y no por su nombre.
2. La canción se corta en escenas de 4 u 8 compases, siempre sobre un compás.
3. En cada escena entran, por este orden: batería (`hits`), instrumentos si nadie canta (`melody`), pulso (`pulse`) y luz sostenida (`bed`).
4. `PaceRule` fija cuántas figuras se mueven y cada cuánto, **en milisegundos**: así una canción lenta contada al doble sigue siendo lenta. Una onda (`Shockwave`) empieza 50 ms antes (`HandLeadMS`), porque da su luz cuando ya se ha abierto.
5. Una parte que vuelve trae las mismas figuras y colores. Antes de algo más fuerte el pulso se dobla y la luz sostenida se apaga en el último golpe.

`hand.txt`, en el informe, dice de cada escena qué figura responde a qué y cada cuánto.

## Niveles

- Automatización: `AutomationLevel` (conservador, equilibrado, creativo).
- Arte: `ArtLevel`, acumulativo; `Calibrated` es el que usa la CLI con `--art-direction calibrated`.

## Reglas de diseño

- Determinista: misma entrada y semilla, mismo `specHash`. Todo azar sale de la semilla y de la clave de la escena.
- Cada decisión lleva su razón (`Reason`), que acaba en el informe.
