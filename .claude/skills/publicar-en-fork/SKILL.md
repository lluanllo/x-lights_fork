---
name: publicar-en-fork
description: Publicar un cambio en el fork público de GitHub - rama, commit, escaneo, push, PR, CI y fusión. Úsala cuando la persona pida subir o publicar código.
---
1. Rama nueva desde `fork/main`. `git add` de archivos concretos; `.claude/` está en el `.gitignore` de upstream, así que lo suyo va con `git add -f <archivo>` (nunca `*.local.json`).
2. `README.txt`: una línea en la versión de arriba. Paridad: la fila que toque en `plans/platform-parity/`.
3. `python .claude/skills/publicar-en-fork/scripts/escanear.py` y el agente `guardian-publicacion`.
4. `git push fork <rama>` desde Bash (en PowerShell falla la credencial). Nunca `origin`.
5. `python .claude/skills/publicar-en-fork/scripts/pr.py abrir "<título>" cuerpo.md` — **crea la PR**: no lo ejecutes para probar.
6. `pr.py ci` lanza la comprobación de includes; `pr.py estado` la consulta; `pr.py fusionar <n>` hace una fusión normal, solo si la persona ha pedido publicar.

El cuerpo cuenta qué cambia, cómo se ha comprobado y qué no se ha podido comprobar. Sin nombres de canciones, rutas ni datos del layout.
