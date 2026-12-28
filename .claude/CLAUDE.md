# Juajilandia Show Composer — guía de trabajo

Fork de xLights con el Show Composer: audio + letra + layout + perfil → `.xsq` nativo. `AGENTS.md` manda sobre xLights en general; esto, sobre el Composer.

- **Código:** `src-core/composer/` (núcleo sin wx), `src-ui-wx/composer/` (ventana), CLI `--composer-*` en `src-ui-wx/xLightsApp.cpp`, recursos en `resources/composer/`.
- **Referencia:** `plans/show-composer/referencia/README.md` dice qué documento leer. Lee uno, no todos.

## Cómo trabajar
- Archivos de más de 1000 líneas: busca el símbolo (Grep o `graphify query`) y lee solo ese tramo.
- El grafo orienta; la verdad es el código. Cita `archivo:línea`.
- Un efecto que «desaparece» suele haberlo apagado `StagePresence`; una figura apagada, el director. Mira `stage-score.json` antes de tocar nada.
- Prefiere resolverlo con datos (`--corrections`, ediciones de escena y color, perfiles, recetas) antes que con código.
- Mismo resultado para lo de antes: un cambio que altere el `specHash` de un show anterior tiene que ser a propósito y decirse.
- Lo que decide una persona gana a lo automático. Nunca apruebes un show ni presentes una simulación como revisión humana.
- Responde al usuario en español.

## Hacer un show que se parezca a los de la persona
- Skill `aprender-de-shows`: frases de sus shows terminados (`--phrases`). Es lo que más se acerca a su estilo en su layout.

## Delegar
- Buscar por muchos archivos → `explorador-codigo`. Compilar y pasar baterías → `ejecutor-pruebas`.
- Antes de subir algo → `guardian-publicacion`. Cambio delicado de C++ → `revisor-cpp`.
- Dudas de música y voces → `especialista-audio`. De formato, rutas y capas → `especialista-xsq`.
- No delegues lo que resuelves con dos búsquedas. No lances agentes en paralelo si uno espera al otro.

## Líneas rojas
- No escribas sobre audios, layouts, secuencias ni shows originales. Se trabaja en copias, y lo nuevo va con otro nombre.
- No abras un show con controladores activos.
- No confirmes ni publiques audio, letras completas, vídeos, secuencias, layouts, recetas de shows ni claves. El fork es público.
- Sube solo a `fork`, nunca a `origin`. Sin push forzado ni reescribir historia.
- No envíes audio a un servicio sin que la persona lo pida para esa canción.
- No digas que algo funciona en macOS, Linux o iPad sin haberlo compilado allí.
