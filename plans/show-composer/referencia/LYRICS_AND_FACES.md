# Letra y caras

## Camino

texto, LRC o SRT → `ParseLyricsFile` (`LyricDocument.cpp`) → `AlignLyrics` (`LyricAligner.cpp`) → `BuildLyricTrack` (frases, palabras, fonemas) → efecto *Faces*.

| Capacidad | Estado | Dónde |
|---|---|---|
| Texto, LRC, SRT | ✅ `--composer-lyrics-test` | `ParsePlainLyrics`, `ParseLrcLyrics`, `ParseSrtLyrics` |
| Fonemas del español | ✅ | `SpanishPhonemizer.cpp`: `PhonemizeSpanish` |
| Tiempos por palabra desde una transcripción | ✅ `--composer-assist-test` | `AlignTranscriptToLyrics`, opción `--transcript` |
| Reparto de voces entre caras | ✅ | `EffectiveCast`, `AssignVoiceFaces` (`CompositionPlan.cpp`) |
| Detectar tramos con voz pero sin letra | ❌ | — |

## Voz principal y coro

Se dirige con el archivo de `--corrections`, sin tocar código:

- `voices`: cada voz con su `id`, `role` (`lead`, `chorus`…) y sus `faces`.
- `lyrics`: una corrección `"level": "voice"` por frase. `targetId` es el `id` de la frase en `lyrics-alignment.json`.
- `plan`: `move-boundary` corta la escena donde empieza el coro; `include` enciende una cara como figura cuando no canta.

Reglas del motor:
- Con voces, una cara canta solo las frases de su voz; **una frase sin voz no la canta nadie**.
- El efecto *Faces* dura la escena entera, no la frase: por eso hacen falta los cortes.
- Una cara que no canta queda en reposo, salvo que una persona la incluya en el plan (`Roles` en `StageDirector.cpp`; prueba en `StageTest.cpp`).

Para que la letra no salga escrita en una pantalla hacen falta **las dos** opciones: `--lyrics-mode free` y `--screens "<figura>=media"`.
