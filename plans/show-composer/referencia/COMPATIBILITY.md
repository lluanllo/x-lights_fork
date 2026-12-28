# Compatibilidad

| Plataforma | Estado | Evidencia |
|---|---|---|
| Windows x64, CMake + Ninja, Release | ✅ | baterías y shows reales |
| Windows x64, MSBuild, Debug | ✅ hasta la fase 23 | `xLights/xLights.vcxproj` lista los `.cpp` del Composer |
| Linux | ❌ nunca compilado con el Composer | `xLights/xLights.cbp` los lista; sin probar |
| macOS | ❌ nunca compilado con el Composer | el proyecto Xcode descubre `src-core/` solo; sin probar |
| iPad | ❌ sin interfaz ni compilación | fila 200 de `plans/platform-parity/12-ai-automation-scripting.md` |

**CI del fork:** ningún flujo compila al subir una rama ni al abrir una PR: se disparan en `master` (el fork usa `main`), al publicar una etiqueta o con un horario. En las PR del fork se lanza a mano `include_policy.yml`. Ningún flujo pasa las baterías.

**No escribas «compatible con» sin una compilación y una batería en esa plataforma.**

## Qué necesita quien recibe un show

- Una secuencia con efectos *Stage Field* necesita este fork para **volver a renderizarse**. Con un xLights oficial se reproduce el `.fseq`, pero esos efectos no existen.
- Las rutas de medios: ver `SEQUENCING_AND_XSQ.md`.

## Trampas de portabilidad

- `small` y `far` son macros de Windows.
- `-ffast-math` en macOS y Linux: `AGENTS.md` §6.
- Un `.cpp` nuevo va en `xLights/xLights.cbp`, `xLights/xLights.vcxproj` y `.filters`. CMake ya recoge `src-core/composer/*.cpp` y `src-ui-wx/composer/*.cpp`, pero hay que reconfigurar.
