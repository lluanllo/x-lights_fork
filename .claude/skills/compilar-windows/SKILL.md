---
name: compilar-windows
description: Compilar xLights con el Show Composer en Windows (Release con CMake y Ninja, Debug con MSBuild), ejecutable en uso, .cpp nuevos y errores de enlace conocidos. Úsala antes de cualquier compilación.
---
Compila con la herramienta **PowerShell**; desde Bash `cmd //c` no hace nada.

**Release** (lo normal; genera unas 40 veces más rápido que Debug):
```powershell
cmd /c .claude\skills\compilar-windows\scripts\compilar.bat
```
Reconfigura solo si hace falta (también con `.cpp` nuevos), enseña los errores y acaba en `BUILD OK` o `BUILD FAILED`. Sale en `bin\xLights.exe`. Los registros quedan en `C:\xlcmk`.

Si `CMAKE_CXX_COMPILER is not a full path`, Visual Studio se ha actualizado: añade `configurar`. Recompila todo, así que lánzalo en segundo plano.

**Debug:** `MSBuild xLights/xLights.vcxproj -m:4 -p:Configuration=Debug -p:Platform=x64`. Con `-m:8`, `C1060` (sin memoria).

| Error | Qué es |
|---|---|
| `LNK1104`/`LNK1168` en `xLights.exe` | la persona lo tiene abierto. **No lo cierres.** Renómbralo a `bin/xLights-abierto-<PID>.exe` (Windows lo permite) y enlaza otra vez |
| símbolos `glslang`/`SPIRV` sin resolver | el Vulkan SDK instalado tapa las librerías del paquete: `compilar.bat configurar` las antepone |
| `wxwebp` sin resolver | lo mismo: `configurar` pasa `WEBP_LIB` y `WEBPDEMUX_LIB` |
| `templates-empty` al ejecutar | faltan los recursos en `bin/`: se copian al enlazar |
| `LNK2019` de un `.cpp` nuevo | falta reconfigurar |

Frontera del núcleo: `bash ci_scripts/check_core_include_boundaries.sh --mode strict` (necesita `rg` en el PATH; hay uno en la carpeta de VS Code).
