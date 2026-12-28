---
name: producir-show-seguro
description: Producir un show real de principio a fin sin tocar los originales - copia, generación, dirección, render final, comprobación, entrega y paquete para otro equipo. Úsala cuando la persona pida un show para una canción.
---
1. **Copia de trabajo** del show: layout, red y carpetas de medios. Pon `ActiveState="Inactive"` en todos los controladores de la copia. Anota las huellas de los originales.
2. **Letra.** Solo con permiso explícito para esa canción: `--composer-assist transcribe --allow-upload --language <idioma>`, luego `transcript-lrc`. Busca huecos comparando con `--composer-assist lrclib`.
3. **Base** sin ediciones de escena ni de color de esa canción. Lee la música: secciones, energía, cambios de canción.
4. **Dirección** con datos: `--corrections` (secciones, voces, medios, plan) y `ShowComposer/stage|color/<audio>.edits.json`. Los `id` de escena cambian si cambian los cortes: rehaz lo que dependa de ellos.
5. **Final:** `--composer-generate` → `--composer-final-render` → `--composer-production` → `--composer-validate`. Tiene que dar 0 bloqueos y 0 riesgos, y el render final, idéntico al de la generación.
6. **Mira las capturas** (`--composer-snapshots`, tiempos en ms separados por comas) y di lo que se ve, sin juzgarlo por la persona.
7. **Entrega** solo archivos nuevos. Si ya hay una versión, otra con número; la anterior se queda.
8. **Para otro equipo:** `scripts/paquete.py` hace una carpeta con todo suelto y rutas propias.
   ```bash
   python .claude/skills/producir-show-seguro/scripts/paquete.py --show <copia> --destino <dir> --carpeta "<nombre>" a.xsq b.xsq
   ```
   Pruébala en una carpeta de show **con otro nombre**: el render tiene que ser idéntico, y distinto si quitas los medios.
9. Comprueba las huellas de los originales. Di siempre que nadie lo ha aprobado.
