# Compilar y probar

Los comandos exactos y los errores conocidos están en la skill `compilar-windows`; las baterías, en `baterias-composer`; la regresión, en `regresion-spechash`. Aquí, el mapa.

| Qué | Cómo | Estado |
|---|---|---|
| Release | CMake + Ninja en una carpeta fuera del repositorio; sale en `bin/` | ✅ |
| Debug | MSBuild, `xLights/xLights.vcxproj` | ✅ hasta la fase 23 |
| Pruebas del Composer | baterías dentro del ejecutable: `--composer-<nombre>-test --out <carpeta>` | ✅ 18 |
| Pruebas unitarias | `xLights-Test/` | no cubren el Composer |
| CI | `.github/workflows/include_policy.yml` | solo la frontera de includes; las baterías se pasan a mano |

## Qué demuestra cada cosa

- **Batería:** reglas del módulo sobre casos sintéticos; en `*Test.cpp`.
- **`specHash`:** que lo de antes no ha cambiado.
- **Render final idéntico** (`SameFrames`, `ProductionCheck.cpp`): que se verá lo que se generó.
- **`--composer-validate`:** que la secuencia abre y hace lo que dice.
- **Nada de esto dice si el show es bonito.** Eso lo dice una persona.
