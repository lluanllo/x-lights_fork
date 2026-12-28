# Del plan al `.xsq`

1. `PlanComposition` (`CompositionPlan.cpp`): tramos, y en cada uno quién lidera, acompaña, acentúa o descansa.
2. `DirectShow` (`VisualDirection.cpp`): tema, familias de figuras, cobertura y movimiento por escena.
3. `PlanSongVisuals` (`SongVisualPlan.cpp`): qué receta toca cada escena.
4. `Choreograph` (`Choreography.cpp`): plantilla o receta → efecto nativo con ajustes, paleta y fundidos.
5. `DirectStage` (`StageDirector.cpp`): cómo se usa la casa entera; gestos *Stage Field*.
6. `DirectColors` (`ChromaticDirector.cpp`): familia de color de la canción y de cada escena.
7. `ToSequenceSpec` → `WriteSequenceSafely` (`SequenceWriter.cpp`).

## Escritura

- Se construye con las clases de xLights, se guarda en un temporal, se reabre, se valida (`GenerationValidator.cpp`), se renderiza y solo entonces se publica.
- *Round trip*: lo publicado, guardado otra vez, tiene que ser idéntico.
- Los tiempos caen en fotogramas (25 ms). Un efecto de menos de dos fotogramas se descarta, salvo caras, texto y máscaras.

## Rutas de medios: por qué «no salen los vídeos»

`FixFile` (`src-core/utils/FileUtils.cpp`) resuelve una ruta relativa contra **la carpeta del show y las carpetas de medios**. Nunca busca junto a la secuencia. Orden: ruta relativa en el show o en medios → nombre suelto en esas carpetas → nombre suelto en las subcarpetas directas del show.

Para que un show viaje a otro equipo: una carpeta con todo suelto, rutas `<carpeta>/<archivo>` (también `mediaFile`) y esa carpeta justo dentro de la del show. `BuildProductionPackage` (`ProductionCheck.cpp`) prepara un paquete, y la skill `producir-show-seguro` lo comprueba en una carpeta de show distinta.

## El `.fseq`

Solo contiene canales por fotograma. Sirve para comparar (`--fseqcmp`) y medir (`CheckStage`, `ColorCheck.h`), no para saber qué efecto hay.
