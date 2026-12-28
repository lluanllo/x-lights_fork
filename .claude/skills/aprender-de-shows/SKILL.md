---
name: aprender-de-shows
description: Enseñar al Show Composer el estilo de shows terminados y generar shows nuevos con él (biblioteca de frases; --hand construye, --phrases copia trozos). Úsala cuando la persona quiera que lo generado se parezca a sus shows o cuando añada shows terminados.
---
Una **frase** es un trozo de un show terminado con todos sus efectos, sobre las mismas figuras. `src-core/composer/ShowPhrases.h` explica cómo se leen y se tocan. Solo sirven en el **mismo layout** en el que se leyeron.

1. **Copia** del show con la red inactiva. Copia también las secuencias terminadas, su audio y los *shaders* que nombran, con la misma ruta relativa.
2. **Lista** `shows.json`: `[{"id": "a1", "name": "…", "sequence": "<xsq>", "audio": "<mp3>", "mood": "calm|lively|harmonic"}]`. `mood` es opcional; sin audio se usa la pista de golpes de la propia secuencia.
3. **Leer:** `bin/xLights.exe --composer-phrases-extract -s <copia> --shows shows.json --out phrases.json`
4. **Generar construyendo (lo normal):** `--composer-generate … --hand phrases.json --ear <carpeta de modelos> --lead-faces "…" --choir-faces "…;…;…" [--pace calm|medium|lively] [--phrase-shows a1,a5 | -a3]`. Usa los gestos, no los tiempos: cada uno cae en un compás, un golpe o una frase de la canción nueva.
   - `--phrases` toca trozos enteros. Solo va a tiempo si las dos canciones se parecen mucho: muchos efectos de un show responden a la batería o a las sílabas de *su* canción.
5. **Mirar** `hand.txt` (qué responde a qué en cada escena) y `ear.json` (golpes, batería, coro). Si la velocidad no es la que se siente, `--pace`.

Comprobar que se parece:
- **Dejar uno fuera:** genera una canción que ya tiene show con `--phrase-shows -<id>` y compáralo con el de verdad.
- Las medias globales engañan (un show pobre puede quedar «dentro»). Mira las capturas de la casa entera una junto a otra y cuántas figuras hay encendidas a la vez.
- Que se parezca lo dice la persona.

`phrases.json` contiene trozos de shows comprados o de la familia: **nunca** va al repositorio.
