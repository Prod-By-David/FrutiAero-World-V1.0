# Arquitectura de FrutiAero World HD

La idea es la del prototipo web *Zero-Asset*: cargar **cero archivos de arte**. Todo se calcula: geometría paramétrica,
colores por vértice, cielo y nubes en el shader, y el audio como suma de osciladores.

```
            ┌────────────────────────── main.cpp (GLFW) ──────────────────────────┐
            │  ventana · entrada · bucle · F11 · ajustes (settings.json / CLI)    │
            └──────┬───────────────────┬──────────────────────┬───────────────────┘
                   │                   │                      │
            ┌──────▼──────┐     ┌──────▼───────┐       ┌──────▼───────┐
            │  Game (C++) │────▶│ IRenderer    │       │ Synth        │◀── AudioDevice (miniaudio)
            │  núcleo     │     │  · GL + GLSL │       │ (C++, sin SO)│
            │  portable   │     │  · D3D11+HLSL│       └──────────────┘
            └──┬────┬─────┘     └──────────────┘
               │    │ IScript
   ┌───────────▼┐  ┌▼──────────────┐
   │ World      │  │ LuaScript     │  scripts/main.lua
   │ Terrain(C) │  │ (Lua 5.4)     │
   └────────────┘  └───────────────┘
```

## Capas

### `src/core` — portable y testeable sin GPU
| Archivo | Responsabilidad |
|---|---|
| `noise.c/h` | Ruido Simplex 2D y FBM en **C99** (tabla de permutación con semilla). |
| `terrain.*` | `height(x, z)`: colinas (2 octavas) + valle plano de la avenida + laguna + borde de isla. Color por altitud. |
| `geometry.*` | Cajas, cilindros, esferas y arcos de toro generados con matemáticas. `Vertex` = posición + normal + color (40 B). |
| `world.*` | Construye mallas (terreno, agua, carretera, edificios, follaje, props, hierba) y colisionadores AABB. Determinista por semilla. |
| `player.*` | Movimiento en primera persona: gravedad, salto, nado, colisión con AABB y suelo en O(1) consultando el terreno. |
| `synth.*` | Sintetizador polifónico: seno / triángulo / ruido, envolventes exponenciales, secuenciador de 96 bpm (Cmaj7–Am7–Fmaj7–G6), eco *ping-pong*, cola de eventos sin bloqueos. |
| `hud.*` | Paneles de cristal tipo "Aero" y fuente bitmap 5×7 incrustada. |
| `game.*` | Simulación (frutas, burbujas, rondas), eventos de audio y composición del frame. Solo conoce `IRenderer`, `Synth` e `IScript`. |
| `script.hpp` | Contrato `IScript` / `ScriptHost` entre el motor y Lua. |
| `settings.*` | `settings.json` (parser plano, sin dependencias) y opciones de línea de comandos. |

### `src/render` — dos backends, una interfaz
`IRenderer` define el orden de un frame: `beginFrame` (limpia y dibuja el cielo) → `draw`* → `renderPost` (bloom) →
`drawUi` → `endFrame`. Los materiales son `Lit`, `Water` y `Bubble`.

- **OpenGL 3.3 core** (`renderer_gl.cpp`): shaders GLSL en `shaders/glsl/`, cargador propio en C (`gl_loader.c`), FBOs para la escena y el bloom.
- **Direct3D 11** (`renderer_d3d11.cpp`): shaders HLSL (`shaders/hlsl/`) compilados con `D3DCompileFromFile`.

Los dos backends comparten el mismo diseño: la misma matemática de shaders, el mismo layout de vértice y los mismos
pasos de post-proceso. `tools/check_project.py` comprueba que cada shader existe en ambos lenguajes y que los
*constant buffers* HLSL coinciden con las estructuras de C++.

### Shaders
- **Cielo** (`sky`): degradado de 3 colores + halo solar (`pow(dot(dir, sol), …)`) + nubes con FBM de ruido de valor. Es una función
  analítica que también sirve de **entorno de reflexión** (sustituye al PMREM/cubemap del prototipo web).
- **Lit**: luz hemisférica + sol + reflejo glossy del cielo ponderado por Fresnel + especular + niebla exponencial.
  Con `windows > 0` dibuja el patrón procedural de ventanas (algunas encendidas → alimentan el bloom).
- **Water**: tres senos cruzados desplazan los vértices; la normal es su derivada analítica. Fresnel + brillo del sol.
- **Bubble**: borde Fresnel, color iridiscente (coseno de paleta) y brillo especular.
- **Post**: un solo shader con tres modos — filtro de brillo, desenfoque gaussiano separable (2 iteraciones) y composición.

### `src/platform`
`gl_loader.c` (C), `audio_device.cpp` (miniaudio), `lua_script.cpp` (binding de Lua en *sandbox*).

## Decisiones de diseño
- **Sin culling de caras**: toda la geometría es de doble cara y el shader invierte la normal hacia la cámara; así no hay errores de *winding*.
- **Hierba**: 24 000 hojas (por defecto) fusionadas en **una sola malla estática** = 1 *draw call* (equivalente nativo del `InstancedMesh` del prototipo).
- **Delta time limitado** a 0,1 s: volver de otra ventana no atraviesa el suelo.
- **Mundo determinista**: misma semilla → mismo mundo en todas las plataformas (PCG32 + ruido propio).
- **Núcleo sin dependencias** (`fruti_core`): se prueba en CI sin GPU, sin dispositivo de audio y sin Lua.

## Ideas para seguir
- Instancing de árboles y edificios para mapas mucho mayores.
- Audio espacial (paneo por posición de las fuentes de agua y cristales).
- Colisiones con el anillo-portal y los arcos; sombras (shadow map) en la gama alta.
