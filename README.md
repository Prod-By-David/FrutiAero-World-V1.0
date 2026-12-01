<p align="center"><img src="docs/icon.png" width="128" alt="FrutiAero World HD"></p>

<h1 align="center">FrutiAero World HD</h1>

<p align="center">
Un mundo 3D en primera persona de la estética <b>Frutiger Aero</b> (2004–2010): cielo turquesa, agua cristalina,
rascacielos de cristal, burbujas, frutas brillantes y música de marimba estilo Mii Maker.<br>
<b>Todo se genera por código</b>: ni una textura, ni un modelo, ni un archivo de audio.
</p>

---

## Qué es

Versión nativa y "de verdad" del concepto *Zero-Asset*: el mundo, los reflejos, las nubes, la música y hasta la fuente
del HUD se calculan en tiempo real a partir de matemáticas.

- **Terreno** con ruido Simplex (2 octavas), una bahía central, una avenida plana y un borde de isla.
- **Avenida** con rascacielos de cristal (ventanas procedurales), arcos de cristal, palmeras y un anillo-portal con un orbe luminoso.
- **Iluminación**: reflejo glossy del cielo (analítico, sin cubemap), Fresnel, especular del sol, niebla de "Aero".
- **Agua** con olas animadas (vertex shader) y Fresnel; **burbujas** iridiscentes que revientan al tocarlas.
- **Bloom** (post-proceso) para el brillo etéreo de Wii / Windows Vista y 7.
- **Audio sintetizado**: sintetizador polifónico con eco *ping-pong*; música generativa y efectos.
- **Jugabilidad**: recoge frutas, revienta burbujas, nada en la laguna, combos y rondas (todo scripteado en Lua).

## Lenguajes y tecnologías

| Capa | Lenguaje | Dónde |
|---|---|---|
| Motor, mundo, jugador, audio, HUD, juego | **C++17** | `src/core`, `src/render`, `src/main.cpp` |
| Ruido Simplex y cargador de OpenGL | **C** | `src/core/noise.c`, `src/platform/gl_loader.c` |
| Reglas de juego y configuración | **Lua 5.4** | `scripts/main.lua` (recarga en caliente con `R`) |
| Shaders (OpenGL 3.3) | **GLSL** | `shaders/glsl/` |
| Shaders (Direct3D 11) | **HLSL** | `shaders/hlsl/` |
| Compilación, dependencias y tests | **CMake** | `CMakeLists.txt` |
| Generador de icono y comprobaciones del repo | **Python 3** | `tools/` |
| Lanzador con menú (edita `settings.json`) | **C# / .NET 8** | `tools/csharp/FrutiLauncher` |

Bibliotecas externas (las descarga CMake solas): [GLFW](https://www.glfw.org) 3.4 (ventana y entrada),
[Lua](https://www.lua.org) 5.4.7 y [miniaudio](https://miniaud.io) (salida de audio).

## Compilar y jugar

Necesitas **CMake ≥ 3.20**, un compilador C++17 y conexión a Internet la primera vez (descarga las 3 bibliotecas).

```bash
git clone <tu-repositorio>
cd frutiaero-world-hd
cmake -S . -B build
cmake --build build --config Release
```

- **Linux**: antes instala los paquetes de X11: `sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`.
- **Windows**: Visual Studio 2019+ (o MinGW). Para usar **Direct3D 11 + HLSL**: `cmake -S . -B build -DFRUTI_RENDERER=D3D11`.

Ejecuta el juego desde la raíz del repositorio o desde la carpeta de compilación:

```bash
./build/frutiaero                 # Linux / macOS
build\Release\frutiaero.exe       # Windows
./build/frutiaero --quality 2 --fullscreen --seed 42
```

O usa el lanzador con menú: `dotnet run --project tools/csharp/FrutiLauncher`.

### Controles

| Tecla | Acción |
|---|---|
| `W A S D` / flechas | Moverse |
| Ratón | Mirar |
| `Espacio` | Saltar (en el agua: nadar) |
| `Shift` | Correr |
| `M` | Música on/off |
| `H` | Ocultar/mostrar HUD |
| `R` | Recargar `scripts/main.lua` |
| `F11` | Pantalla completa |
| `Esc` | Salir |

### Opciones de línea de comandos y `settings.json`

`--width N --height N --fullscreen --windowed --quality 0|1|2 --seed N --volume F --no-music --no-vsync --help`.
Los mismos valores (y `mouseSensitivity`) se guardan en `settings.json`, que también edita el lanzador de C#.

## Scripting en Lua

`scripts/main.lua` devuelve una tabla con `config` y varios *hooks* (`on_start`, `on_fruit`, `on_bubble`,
`on_all_fruits`, `on_update`). Cada uno recibe la tabla `game` con `message`, `sfx`, `fruits`, `fruits_total`,
`bubbles`, `round`, `time` y `respawn_fruits`. Los scripts corren en un *sandbox* (sin `io`, `os` ni `package`).
Pulsa `R` en el juego tras editar el archivo.

## Tests y comprobaciones

```bash
ctest --test-dir build -C Release --output-on-failure   # 68 comprobaciones sin GPU ni audio
python3 tools/check_project.py                          # shaders GLSL/HLSL, hooks Lua, CMake, constant buffers
```

La suite de tests cubre el ruido, el terreno, la generación del mundo (determinismo por semilla), la física del jugador
(colisiones, salto, nado, límites), el sintetizador (sin NaN, sin clipping, colas que se apagan), el HUD, los ajustes
y un bucle de juego completo con un renderer nulo (frutas, burbujas, rondas y una prueba de estrés de un minuto).

## Documentación

Consulta [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) para ver el diseño por capas, los shaders y el sintetizador.

## Estado del proyecto

- Backend **OpenGL 3.3**: por defecto en Windows/Linux.
- Backend **Direct3D 11**: experimental; comparte la misma lógica y comprueba en CI que compila.
- macOS: sin probar (GLFW y miniaudio lo soportan, pero no está en el CI).

## Licencia

[MIT](LICENSE).
