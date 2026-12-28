# Análisis de audio

| Capacidad | Estado | Dónde |
|---|---|---|
| Tempo, golpes, ataques, energía, secciones, clímax | ✅ `--composer-analyzer-test` | `SongAnalysis.cpp`: `AnalyzeSong`, `AnalyzeSongCached` |
| Partes por la letra (estribillo = lo que se repite) | ✅ | `MusicStructure.cpp` |
| Actividades: voz, coro, instrumental, percusión, silencios | ✅ `--composer-understanding-test` | `AudioUnderstanding.cpp`: `UnderstandAudio` |
| Separar voces («Voz A», «Voz B») | 🧪 | `VocalUnderstanding.cpp`: `UnderstandVoices` |
| Compás y primer tiempo fuerte | 🟡 `downbeats` puede salir vacío | `SongAnalysis.cpp` |
| Oído con modelos: golpes, compases, batería, notas, coro | ✅ reglas en `--composer-hand-test`; 🧪 con música real | `MusicEar.cpp`: `HearSong`, `ApplyEar`, `CastFromEar` |
| Cambios de canción dentro de una mezcla | ❌ | — |

## Lo que hay que saber

- El análisis usa su propio `AudioManager`; nunca comparte el del reproductor.
- Los resultados se guardan en caché por huella del audio y `OptionsKey`. Es repetible en el mismo equipo; entre plataformas no se promete.
- **Un silencio inicial muy corto puede comerse la introducción** (se une al tramo siguiente y todo queda como silencio). Remedio: una corrección de sección que empiece en 0.
- **La energía es relativa a todo el archivo.** En una mezcla, una canción fuerte puede quedar en «media» junto a otra más fuerte.
- **La separación de voces puede partir a un solo cantante en muchas.** Con voces asignadas a mano, usa `--understanding off`.
- Correcciones de una persona: `ApplyCorrections`, `ApplySectionCorrections`.

- **Golpes a contratiempo (sin corregir):** si los platillos suenan más que el bombo, el seguidor puede quedarse a media pulsación (visto en 2 de 13 canciones con golpes marcados a mano). Se probó a decidirlo con los graves y no separaba bien los casos. Si un show suena a destiempo, sospecha de esto.

## El oído (`--ear`, y siempre con `--hand`)

Todo se ejecuta en el equipo. Necesita tres archivos en `<show>/ai-models/`, o en la carpeta de `--ear`. Sin ellos se avisa (`ear-not-used`) y se sigue con el analizador.

| Archivo | Qué es | De dónde |
|---|---|---|
| `beat_this.onnx`, `mel-filterbank.bin` | Beat This! (CPJKU, MIT) en ONNX | `musetric/beat-this-onnx` en Hugging Face |
| `htdemucs.onnx` | separación en batería, bajo, otros y voz | el mismo que descarga la vista de pistas de xLights (`AIModelStore.h`) |

- **Golpes y compases** (`TrackBeats`): sustituyen a los del analizador; las secciones pasan al compás más cercano. Lo que corrigió una persona se queda. Una canción lleva una sola cuenta: donde el modelo cuenta el doble o la mitad se iguala (`KeepOneCount`), y un solo largo de compás, 3 o 4 (`CountBars`). En música a dos, cuál de los dos golpes abre el compás de cuatro puede quedar cambiado.
- **Lenta o rápida** (`FeelPace`): lo decide la batería, no los golpes por minuto. Sin batería, tranquila.
- **Coro** (`HearVoices`): el solista va en el centro de la mezcla y los coros a los lados. La anchura separa uno de otros y, por tramos, estima 1, 2 o 3 voces. **Límites:** el número es una estimación; un coro mezclado en el centro no se oye, y si la voz entera lleva un efecto estéreo no se afirma ningún coro.
- **Reparto** (`CastFromEar`): el solista en todas las líneas, menos las que van enteras entre paréntesis; cada voz del coro, una cara más. `--lead-faces` y `--choir-faces` dicen cuáles. Unas voces puestas a mano ganan.
- Se guarda en `<huella>.ear.json`. La primera vez tarda alrededor de un minuto por canción en este equipo.

## Servicios externos (`MusicAssist.cpp`)

| Servicio | Envía | Requisito |
|---|---|---|
| LRCLIB (`LookupLrclib`) | título y artista | ninguno |
| Groq Whisper | **el audio** | `--allow-upload`, que solo se pone con el consentimiento de la persona para esa canción |
| Groq chat (`BriefWithGroq`) | la letra | `--allow-upload` |
| Gemini (`DescribeWithGemini`) | el audio | `--allow-upload` |

- `--language` es el idioma cantado; **por defecto `es`**. Una canción inglesa sin `--language en` devuelve basura.
- La clave sale del almacén seguro o del entorno; nunca de un archivo del repositorio ni de un registro.
