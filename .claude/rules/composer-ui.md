---
paths:
  - "src-ui-wx/composer/**"
---
- La ventana pide y enseña; las decisiones viven en `src-core/composer/`.
- Trabajo largo en `ComposerJob`, nunca en el hilo de la ventana.
- Textos con `_()` y su traducción en `resources/locale/es.po`. El `.mo` se compila al construir.
- Prueba: `--composer-ui-test`. Se cierra si se pulsa Esc mientras corre.
