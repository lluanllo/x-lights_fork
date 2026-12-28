---
paths:
  - "src-core/{effects,render,lyrics,models,outputs,controllers,media,utils,graphics}/**"
  - "src-ui-wx/*.{cpp,h}"
  - "src-ui-wx/{sequencer,effectpanels,preferences,layout,setup}/**"
  - "xLights/**"
---
Archivo de xLights, no del Composer:
- El cambio mínimo, sin reordenar ni reformatear: cada línea es un conflicto futuro con upstream.
- No cambies el comportamiento de xLights para facilitarle algo al Composer.
- Hace falta línea en `README.txt` y fila en `plans/platform-parity/` (`AGENTS.md` §3 y §10).
