---
name: compilar-windows
description: Compilar xLights con el Show Composer en Windows (Release con CMake y Ninja, Debug con MSBuild), ejecutable en uso, .cpp nuevos y errores de enlace conocidos. Úsala antes de cualquier compilación.
---
Compila con la herramienta **PowerShell**; desde Bash `cmd //c` no hace nada.

**Release** (lo normal; genera unas 40 veces más rápido que Debug):
```powershell
cmd /c '"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul && cmake --build C:\xlcmk 2>&1' | Select-String "error|Linking|FAILED" | Select-Object -Last 15
```
Sale en `bin\xLights.exe`. Que no salga nada significa que no había nada que compilar.

**Con un `.cpp` nuevo**, reconfigura antes: el mismo comando con `cmake -S . -B C:\xlcmk &&` delante de `cmake --build`.

**Debug:** `MSBuild xLights/xLights.vcxproj -m:4 -p:Configuration=Debug -p:Platform=x64`. Con `-m:8`, `C1060` (sin memoria).

| Error | Qué es |
|---|---|
| `LNK1104`/`LNK1168` en `xLights.exe` | la persona lo tiene abierto. **No lo cierres.** Renómbralo a `bin/xLights-abierto-<PID>.exe` (Windows lo permite) y enlaza otra vez |
| símbolos `glslang`/`SPIRV` sin resolver | caché de CMake nueva: hay que anteponer `glslang.lib`, `SPIRV-Tools-opt.lib` y `SPIRV-Tools.lib` de `dependencies-bundle\lib` en `CMAKE_EXE_LINKER_FLAGS`; el Vulkan SDK las tapa |
| `wxwebp` sin resolver | `-DWEBP_LIB` y `-DWEBPDEMUX_LIB` con `dependencies-bundle\wxWidgets\lib\vc_x64_lib\wxwebp.lib` |
| `templates-empty` al ejecutar | faltan los recursos en `bin/`: se copian al enlazar |
| `LNK2019` de un `.cpp` nuevo | falta reconfigurar |

Frontera del núcleo: `bash ci_scripts/check_core_include_boundaries.sh --mode strict` (necesita `rg` en el PATH; hay uno en la carpeta de VS Code).
