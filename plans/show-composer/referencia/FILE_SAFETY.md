# Seguridad de archivos

## Lo que garantiza el código

| Garantía | Dónde |
|---|---|
| Nunca sustituye una secuencia, su `.xbkp` ni su sidecar: `output-exists` | `CheckInputs`, `ShowGenerationPipeline.cpp` |
| Publicar no puede pisar un archivo: temporal + enlace duro | `PublishNewFile` |
| La carpeta de informes no es la del show y está vacía | `report-dir-is-show`, `report-dir-not-empty` |
| Si el layout o la red cambian durante la generación, falla: `layout-modified` | `ProtectedHashes` |
| Textos de estado escritos de forma atómica | `WriteTextFileAtomically` (`UnderstandingStore.h`) |
| Nada se aprueba solo | `VisualReview.h`; el resultado dice `review pending` |

## Lo que NO garantiza

- `ShowComposer/` se escribe dentro de la carpeta del show.
- **Cargar un show con un controlador `Active` hace peticiones de red.** Se trabaja en una copia con `ActiveState="Inactive"`.
- `xLights -r` cambia `%APPDATA%/xLights/settings.json`.
- La ventana de xLights reescribe el `.xbkp` al abrir una secuencia.

## Reglas del entorno

`.claude/hooks/guardia.py` bloquea lo que se puede decidir sin ambigüedad: escribir sobre originales, preparar o confirmar archivos privados, git destructivo, subir a otro remoto que no sea `fork` y abrir un show con controladores activos. No es una jaula: un programa lanzado desde la terminal puede escribir donde quiera.
