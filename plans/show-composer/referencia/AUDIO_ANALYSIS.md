# Análisis de audio

| Capacidad | Estado | Dónde |
|---|---|---|
| Tempo, golpes, ataques, energía, secciones, clímax | ✅ `--composer-analyzer-test` | `SongAnalysis.cpp`: `AnalyzeSong`, `AnalyzeSongCached` |
| Partes por la letra (estribillo = lo que se repite) | ✅ | `MusicStructure.cpp` |
| Actividades: voz, coro, instrumental, percusión, silencios | ✅ `--composer-understanding-test` | `AudioUnderstanding.cpp`: `UnderstandAudio` |
| Separar voces («Voz A», «Voz B») | 🧪 | `VocalUnderstanding.cpp`: `UnderstandVoices` |
| Compás y primer tiempo fuerte | 🟡 `downbeats` puede salir vacío | `SongAnalysis.cpp` |
| Cambios de canción dentro de una mezcla | ❌ | — |

## Lo que hay que saber

- El análisis usa su propio `AudioManager`; nunca comparte el del reproductor.
- Los resultados se guardan en caché por huella del audio y `OptionsKey`. Es repetible en el mismo equipo; entre plataformas no se promete.
- **Un silencio inicial muy corto puede comerse la introducción** (se une al tramo siguiente y todo queda como silencio). Remedio: una corrección de sección que empiece en 0.
- **La energía es relativa a todo el archivo.** En una mezcla, una canción fuerte puede quedar en «media» junto a otra más fuerte.
- **La separación de voces puede partir a un solo cantante en muchas.** Con voces asignadas a mano, usa `--understanding off`.
- Correcciones de una persona: `ApplyCorrections`, `ApplySectionCorrections`.

- **Golpes a contratiempo (sin corregir):** si los platillos suenan más que el bombo, el seguidor puede quedarse a media pulsación (visto en 2 de 13 canciones con golpes marcados a mano). Se probó a decidirlo con los graves y no separaba bien los casos. Si un show suena a destiempo, sospecha de esto.

## Servicios externos (`MusicAssist.cpp`)

| Servicio | Envía | Requisito |
|---|---|---|
| LRCLIB (`LookupLrclib`) | título y artista | ninguno |
| Groq Whisper | **el audio** | `--allow-upload`, que solo se pone con el consentimiento de la persona para esa canción |
| Groq chat (`BriefWithGroq`) | la letra | `--allow-upload` |
| Gemini (`DescribeWithGemini`) | el audio | `--allow-upload` |

- `--language` es el idioma cantado; **por defecto `es`**. Una canción inglesa sin `--language en` devuelve basura.
- La clave sale del almacén seguro o del entorno; nunca de un archivo del repositorio ni de un registro.
