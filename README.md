<div align="center">
  <img src="logo.png" alt="IAVis Logo" width="190" style="border-radius: 1.15rem;"/>
  <br/>

  <img src="https://img.shields.io/badge/license-Apache_2.0-darkblue.svg" alt="License"/>
  <img src="https://img.shields.io/badge/standard-C%2B%2B20-darkred.svg" alt="C++ Standard"/>
  <img src="https://img.shields.io/badge/compiler-Clang | Emscripten-darkgreen.svg" alt="Compiler"/>
  <img src="https://img.shields.io/badge/platforms-Linux | Windows | macOS | WASM-darkslateblue.svg" alt="Platforms"/>

  <p style="padding-top: 0.2rem;">
    <b>IAVis: IA Real-Time Visualization Library</b>
  </p>
</div>

IAVis is a modular C++20 library for real-time **3D** and **high-scale 2D** visualization built on [Auxid](https://github.com/auxid-org/libauxid) and [IAGHI](https://github.com/auxid-org/iaghi). It supports **Vulkan 1.3** on desktop (Linux / Windows) and **WebGPU** in the browser (via Emscripten), plus a zero-GPU CPU core library for spatial indexing and SDF text batching.

## Use of AI in IAVis

IAVis is built on [Auxid](https://github.com/auxid-org/libauxid), IASoft's effort to build a platform that lets AI agents write safer and more stable code. **Human engineers make the design and architectural decisions and direct the agents that write the actual code.** As our [AI-Human Map](AI-Human-Map.md) shows, **most of IAVis was written this way: by agents, led by IASoft engineers.**

We're watching with curiosity how AI is shaping our industry. It's already a core part of software engineering, and we seem to be heading towards a future where agents write most production code.

## Status

IAVis has no stable API yet, so pin a commit. On macOS, only the core library is built and tested. Wayland surfaces aren't supported yet.

## Quick start

### Linking

IAVis has three interfaces. Which one you use depends on your compiler:

| Your compiler | Interface | Link with |
| --- | --- | --- |
| Clang 21 or newer (22 on Windows) or Emscripten, with C++20 or newer | C++ modules: `import iavis;`, `import iavis.gui;` and `import iavis.canvas2d;` | the target that belongs to it ([the list](#targets-and-modules)) |
| Any other C++ compiler, with C++17 or newer | [iavis.hpp](include/iavis/iavis.hpp), a header-only wrapper in standard C++ | `iavis::iavis` |
| Any C compiler, with C99 or newer | [iavis.h](include/iavis/iavis.h), a plain C header | `iavis::iavis` |

The modules are the first choice, because [Auxid's validator](https://github.com/auxid-org/auxid-cli) can check the code that uses them. Clang builds them together with your program, so both need the same C++ standard.

The two headers use IAVis as a shared library with a C API, so your compiler and C++ standard don't have to match the ones it was built with. Building that library still takes Clang. The C++ wrapper has the names and classes of the modules, and CI tests it with GCC and Microsoft's `cl`. Use either the modules or the wrapper in one file, not both. For the web there are only the modules. [C and other compilers](#c-and-other-compilers) shows how to install and use it.

### 3D with Vulkan

In a project made with `auxid new`, `auxid add package iavis` is all it takes. Otherwise:

You need CMake 3.28 or newer, Clang 21 or newer, and a GPU with Vulkan 1.3.

```cmake
cmake_minimum_required(VERSION 3.28)
project(my_app CXX)

include(FetchContent)

FetchContent_Declare(
  IAVis
  GIT_REPOSITORY https://github.com/auxid-org/iavis.git
  GIT_TAG        main  # pin a commit
)
FetchContent_Declare(
  SDL
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG        release-3.4.20
)
FetchContent_MakeAvailable(IAVis SDL)

auxid_setup_project()

add_executable(my_app main.cpp)
set_target_properties(my_app PROPERTIES CXX_SCAN_FOR_MODULES ON)
target_link_libraries(my_app PRIVATE IAVis::IAVis iamath SDL3::SDL3)
```

`main.cpp`, a rotating cube in an SDL3 window:

```cpp
#include <auxid/macros.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

import auxid;
import iamath;
import iavis;

using namespace au;
using namespace iamath;

auto create_surface(void *instance, void *window) -> void *
{
  VkSurfaceKHR surface{};
  SDL_Vulkan_CreateSurface(static_cast<SDL_Window *>(window), static_cast<VkInstance>(instance), nullptr, &surface);
  return surface;
}

auto run(SDL_Window *window) -> Result<void>
{
  auto context = AU_TRY(iavis::Context::create({
      .app_name = "My app",
      .width = 800,
      .height = 600,
      .surface = {.create = create_surface, .user_data = window},
  }));
  context.set_background_color({0.1f, 0.2f, 0.3f});
  context.set_projection(
      perspective(Angle::from_degrees(45.0f), 800.0f / 600.0f, 0.1f, 100.0f, DepthRange::ZeroToOne).value_or(mat4{}));
  context.set_view(look_at(vec3(0, 0, 3), vec3(0, 0, 0), vec3(0, 1, 0)).value_or(mat4{}));

  auto scene = AU_TRY(context.create_scene());
  const auto cube = AU_TRY(scene.create_entity(scene.cube_geometry()));

  for (bool is_open = true; is_open;)
  {
    SDL_Event event;
    while (SDL_PollEvent(&event))
      is_open = is_open && event.type != SDL_EVENT_QUIT;

    const f32 seconds = static_cast<f32>(SDL_GetTicks()) / 1000.0f;
    const auto turn = rotation_around(vec3(0.5f, 1.0f, 0.0f), Angle::from_radians(seconds));
    AU_TRY_DISCARD(scene.set_entity_transform(cube, to_mat4(turn.value_or(quat{}))));
    AU_TRY_DISCARD(scene.draw());
  }
  return {};
}

auto main() -> int
{
  const auxid::MainThreadGuard guard;

  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window *window = SDL_CreateWindow("IAVis", 800, 600, SDL_WINDOW_VULKAN);

  const auto result = run(window);
  if (result.is_err())
    auxid::get_thread_logger().error("{}", result.unwrap_err().describe());

  SDL_DestroyWindow(window);
  SDL_Quit();
  return result.is_err() ? 1 : 0;
}
```

SDL3 isn't required. `create` only has to return a `VkSurfaceKHR`, so GLFW and others work too. Without a surface, IAVis draws off-screen, and `Context::read_screen_into()` gives the picture. In the browser, return a `WGPUSurface` and call `Context::create_async(options, on_done)`, because WebGPU makes its device later.

### 2D canvas, with Vulkan or WebGPU

On Emscripten, `IAVis_BUILD_3D` defaults to `OFF` when IAVis is a subproject. For a 2D-only desktop tool, disable the 3D target so `iamath` and `SDL` are not fetched:

```cmake
set(IAVis_BUILD_3D OFF CACHE BOOL "" FORCE)
set(IAVis_BUILD_CANVAS2D ON CACHE BOOL "" FORCE)
set(IAVis_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(IAVis_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(IAVis)

target_link_libraries(my_2d_app PRIVATE IAVis::Canvas2D)
```

```cpp
#include <auxid/macros.hpp>

import auxid;
import iavis.canvas2d;

using namespace au;

// Two cards with a connector between them, off-screen.
auto run() -> Result<void>
{
  auto canvas = AU_TRY(iavis::Canvas2D::create({.app_name = "My canvas", .width = 640, .height = 360}));

  iavis::Scene2D scene;
  const u32 blue = iavis::pack_rgba8(64, 132, 255);
  const u32 from = scene.add_marker({.world_x = 180, .world_y = 80, .rgba = blue});
  const u32 to = scene.add_marker({.world_x = 320, .world_y = 200, .rgba = blue});
  scene.add_card({.x = 40, .y = 40, .w = 140, .h = 80, .header_rgba = blue, .marker_start = from, .marker_count = 1});
  scene.add_card({.x = 320, .y = 160, .w = 140, .h = 80, .header_rgba = blue, .marker_start = to, .marker_count = 1});
  scene.add_connector(from, to, blue);
  scene.finalize();

  Vec<iavis::GlyphQuad> glyphs;
  iavis::append_text("Hello", 52, 54, {.font_size = 13}, glyphs);

  iavis::Canvas2DFrameParams params{};
  params.camera.set_viewport(640, 360, 1.0f);
  params.lod = params.camera.lod_level();
  params.glyphs = glyphs;

  // The scene stays on the GPU. `scene.dirty` says what to send again, and is empty afterwards.
  scene.move_card(1, 320, 200);
  AU_TRY_DISCARD(canvas.draw({.cards = scene.cards, .markers = scene.markers, .beziers = scene.beziers},
                             scene.dirty, params));

  Vec<u8> pixels;
  pixels.resize(640 * 360 * 4);
  return canvas.read_screen_into(pixels);
}

auto main() -> int
{
  const auxid::MainThreadGuard guard;
  return run().is_ok() ? 0 : 1;
}
```

With `.surface` it draws on a window or a `<canvas>`, as in 3D, and in the browser `Canvas2D::create_async()` makes it. [webgpu-canvas2d](examples/webgpu-canvas2d/cpp/main.cpp) shows a whole page with zooming, dragging and clusters.

If you already fetch `libauxid` or `IAGHI` in a parent project, IAVis automatically detects and reuses those targets.

IAVis and everything linked into it use Auxid's compile flags: no exceptions and no RTTI. They must also share one C++ standard. The default is C++20, so set `CMAKE_CXX_STANDARD` before `FetchContent_MakeAvailable` if you want a newer one. `auxid_setup_project()` turns CMake's module scanning off, which is why the target turns it back on.

## What's in it

### Targets and modules

IAVis is split into four CMake targets so you only pull the dependencies your platform and application need:

| CMake target | Modules | Needs | Platforms | What it provides |
| --- | --- | --- | --- | --- |
| `IAVis::Core` | `iavis.spatial`, `iavis.text`, `iavis.scene2d` | `libauxid` | Linux, Windows, macOS, WASM | Camera, boxes and curves, a tree for finding rectangles, text layout, and a 2D scene that can be edited. No GPU |
| `IAVis::Canvas2D` | `iavis.canvas2d` | `IAVis::Core`, `IAGHI` | Linux, Windows (Vulkan), WASM (WebGPU) | Draws 2D scenes with up to a million elements |
| `IAVis::IAVis` | `iavis` | `IAGHI`, `iamath` | Linux, Windows (Vulkan), WASM (WebGPU, WebGL 2) | Draws 3D scenes |
| `IAVis::Gui` | `iavis.gui` | `IAVis::IAVis`, [Dear ImGui](https://github.com/ocornut/imgui) | As `IAVis::IAVis` | Windows, buttons and other widgets on top of a 3D scene |

### The shape of the API

- **Objects** are made by `create()`, which returns a `Result`. They can be moved but not copied, and free what they own when they go.
- **What a scene makes** is known by an id, such as `Entity` or `Texture`. An id from before a `destroy_...()` is an error or does nothing, and never means something newer.
- **Options** are structs with names and defaults: `create_material({.texture = rock})`.
- A 3D `Scene` keeps what it needs of its `Context`, so the order in which they go doesn't matter.

### 3D (`import iavis;`)

- **Geometry.** Quad, cube, sphere and cylinder are built in, or bring your own vertices and indices.
- **Materials and textures.** A texture with a tint. Textures come from files or raw texels, with mipmaps.
- **Lights.** Up to four, with Blinn-Phong shading. The first one can cast shadows.
- **Many entities.** What has the same geometry is drawn together, up to 100,000 entities per picture unless you raise `max_entity_count`.
- **On WebGPU and WebGL 2**, each texture has a bind group of its own, because they have no bindless textures.

### GUI (`import iavis.gui;`)

[Dear ImGui](https://github.com/ocornut/imgui) 1.93.1 with docking, on top of a 3D scene. It draws the same with Vulkan, WebGPU and WebGL 2.

```cpp
#include <imgui.h>
import iavis;
import iavis.gui;

auto gui = AU_TRY(iavis::Gui::create(context, {.scale = 2.0f}));

// For each picture:
gui.begin(seconds_since_the_last_one);
if (ImGui::Begin("Scene"))
  ImGui::SliderFloat("Distance", &distance, 3.0f, 20.0f);
ImGui::End();
AU_TRY_DISCARD(gui.draw(scene));
```

- **In the browser**, `gui.connect_to_page()` in the program and `attachGui()` of [iavis-canvas](web/iavis-canvas) in the page are all it takes for the pointer, keys, text, clipboard and cursor.
- **With a window of your own**, call `move_pointer()`, `press_pointer()`, `press_key()`, `type_text()` and the others for what the user does.
- **`uses_pointer()` and `uses_keys()`** say if the GUI takes them, or if they are for the scene.
- **`needs_picture()`** says if anything happened, so that a program can rest while nothing does.
- **Strict code** cannot call Dear ImGui, which takes pointers. Keep those calls in a file with `AU_PROFILE(trusted, "...")`.
- Dear ImGui has no support for screen readers.

### 2D (`import iavis.canvas2d;`)

- **Canvas.** Cards in nine shapes, markers, connectors, general shapes, text and a grid of dots. The GPU decides what is visible. Only what changed is sent, unless it is more than 16 KiB.
- **Three levels of detail.** Everything, flat rectangles, or clusters of the tree. `Camera2D::lod_level()` chooses by the zoom.
- **Scene2D.** Moves cards with their markers and connectors, hides and restores them, keeps a selection, and finds what is under the pointer. It notes what changed for the canvas.
- **FlatBvh.** Built in linear time, and corrected in logarithmic time after a move. Its items can stay in structs of your own.
- **Text.** An embedded font as distances to the edges (ASCII only), `append_text()`, `measure_text()`, and `TextRunCache`, so that moved text isn't laid out again. [gen_sdf_atlas.cpp](tools/gen_sdf_atlas.cpp) makes the font.
- Indices of cards, markers and connectors are plain numbers that are never used again, not ids, because the shaders read them.

The API is declared in [iavis.cppm](src/modules/iavis.cppm), [iavis-gui.cppm](src/modules/iavis-gui.cppm), [iavis-canvas2d.cppm](src/modules/iavis-canvas2d.cppm), [iavis-scene2d.cppm](src/modules/iavis-scene2d.cppm), [iavis-spatial.cppm](src/modules/iavis-spatial.cppm) and [iavis-text.cppm](src/modules/iavis-text.cppm). The API reference is at [docs.iasoft.dev/iavis](https://docs.iasoft.dev/iavis).

## Examples

| Example | Shows |
| --- | --- |
| [unlit-cube](examples/unlit-cube/cpp/main.cpp) | A textured cube without lighting |
| [lights](examples/lights/cpp/main.cpp) | Moving lights |
| [shadows](examples/shadows/cpp/main.cpp) | Shadow mapping |
| [off-screen](examples/off-screen/cpp/main.cpp) | Rendering to an image file without a window |

Run them from the repository root, so they find their texture in `examples/res`.

The WebGPU samples build with the `IAVis-wasm32-emscripten` preset:

| Example | Shows |
| --- | --- |
| [webgpu-canvas2d](examples/webgpu-canvas2d/cpp/main.cpp) | 3,000 cards with ports and connectors on `Canvas2D` and `Scene2D`. Labels up close, flat cards further out, and clusters from far away. Shift+click to select several, dragging, double-click to add a card, Delete to hide the selection. The page uses [@iavis/canvas](web/iavis-canvas/README.md) |
| [webgpu-cube](examples/webgpu-cube/cpp/main.cpp) | Rotating checker cube over a floor, one light with shadow mapping (`S` toggles shadows). Also builds for WebGL 2 |
| [web-gui](examples/web-gui/cpp/main.cpp) | A panel that changes the scene, and the demo window of Dear ImGui. Also builds for WebGL 2 |

A threaded WASM build (the default) needs a cross-origin isolated page, so serve the output with [serve.py](examples/serve.py), which adds the COOP/COEP headers:

```bash
python3 examples/serve.py out/build/IAVis-wasm32-emscripten/bin/Release
```

Then open `iavis-webgpu-canvas2d.html`, `iavis-webgpu-cube.html` or `iavis-gui.html` at `http://localhost:8000/` in a browser with WebGPU.

## C and other compilers

[iavis.h](include/iavis/iavis.h) is the same API for C99, in a shared library that works with every C and C++ compiler. [iavis.hpp](include/iavis/iavis.hpp) wraps it for C++17, header-only, with the names and classes of the modules.

```bash
cmake --install out/build/IAVis-x64-linux --config Release --component iavis --prefix <somewhere>
```

```cmake
find_package(iavis 0.1 REQUIRED)
target_link_libraries(my_app PRIVATE iavis::iavis)
```

```cpp
#include <iavis/iavis.hpp>

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

int main()
{
  iavis::ContextOptions options;
  options.width = options.height = 256;
  auto made = iavis::Context::create(options); // without a window, so it draws off-screen
  if (!made)
  {
    std::puts(made.unwrap_err().describe().c_str());
    return 1;
  }
  iavis::Context context = std::move(made).unwrap();
  context.set_background_color({0.1f, 0.2f, 0.3f});

  auto new_scene = context.create_scene();
  if (!new_scene)
    return 1;
  iavis::Scene scene = std::move(new_scene).unwrap();
  if (!scene.create_entity(scene.cube_geometry()) || !scene.draw())
    return 1;

  std::vector<std::uint8_t> picture(256 * 256 * 4);
  return context.read_screen_into(picture) ? 0 : 1;
}
```

The C API has 3D and the 2D canvas. The GUI (`iavis.gui`) is only in the modules.

## Building and testing

### CMake options

| Option | Default (Desktop) | Default (Emscripten) | Description |
| --- | --- | --- | --- |
| `IAVis_BUILD_CORE` | `ON` | `ON` | Build `IAVisCore` |
| `IAVis_BUILD_CANVAS2D` | `ON` | `ON` | Build `IAVisCanvas2D` (`iavis.canvas2d`) |
| `IAVis_BUILD_3D` | `ON` | `ON` (standalone), `OFF` (subproject) | Build `IAVis` (`iavis`) |
| `IAVis_BUILD_GUI` | `ON` (top-level) | `ON` (top-level) | Build `IAVisGui` (`iavis.gui`). Needs `IAVis_BUILD_3D` |
| `IAVis_BUILD_TESTS` | `ON` (top-level) | `OFF` | Build the tests. Those that draw need a Vulkan driver, and are skipped without one |
| `IAVis_BUILD_EXAMPLES` | `ON` (top-level) | `ON` (top-level) | Build the examples: 3D SDL3 ones on desktop, WebGPU ones on Emscripten |

### Desktop (Linux / Windows)

```bash
git clone --recursive https://github.com/auxid-org/iavis.git
cd iavis
cmake --preset IAVis-x64-linux
cmake --build --preset IAVis-x64-linux --config Release
ctest --preset IAVis-x64-linux
```

### macOS ARM64 (`IAVisCore` and unit tests)

```bash
cmake --preset IAVis-arm64-darwin
cmake --build --preset IAVis-arm64-darwin --config Release
ctest --preset IAVis-arm64-darwin
```

### WebAssembly / WebGPU (Emscripten)

```bash
emcmake cmake --preset IAVis-wasm32-emscripten
cmake --build --preset IAVis-wasm32-emscripten --config Release
```

The 3D examples use SDL3, which needs the [usual X11 and Wayland packages](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies) on Linux. Wayland surfaces aren't supported yet, so on a Wayland desktop run them through XWayland with `SDL_VIDEODRIVER=x11`.

[CI](.github/workflows/ci.yaml) runs on every push and pull request to `main`. It builds all targets, tests, and examples with Clang 21 and 23 on Linux x64, the newest Clang on Windows x64, and Emscripten WebAssembly. On Linux it also draws small 3D and 2D scenes with a Vulkan driver that runs on the CPU, checks the pictures, and fails if the Vulkan validation layer finds a mistake. [CMakePresets.json](CMakePresets.json) has presets for additional targets including macOS ARM64 and Emscripten WebAssembly.

IAVis passes `auxid validate` with the Strict profile, and CI checks that too. After changing code, commit it and run `python3 tools/authorship_map.py` to update the [AI-Human Map](AI-Human-Map.md). CI checks that it is up to date.

### WebAssembly / WebGL 2 (Emscripten)

The 3D renderer also draws with WebGL 2, for browsers and web views without WebGPU, such as WebKitGTK on Linux. The 2D canvas needs compute shaders, so it is not in this build.

```bash
emcmake cmake --preset IAVis-wasm32-emscripten-webgl2
cmake --build --preset IAVis-wasm32-emscripten-webgl2 --config Release
ctest --test-dir out/build/IAVis-wasm32-emscripten-webgl2 -C Release
```

A program is built for one of the two, and `findGraphicsApi()` of [iavis-canvas](web/iavis-canvas) says which one the browser can run. The page of [webgpu-cube](examples/webgpu-cube/index.html) does that: put `iavis-webgl2-cube.mjs` and `iavis-webgl2-cube.wasm` next to the files for WebGPU. For WebGL 2, `.surface.create` returns the selector of the canvas instead of a `WGPUSurface`.

The tests draw the same pictures as those for Vulkan, in Chrome without a window. They need Python 3. With Node 22 or newer, one more uses the pointer, the keys and the clipboard in [web-gui](examples/web-gui).

## Dependencies

IAVis downloads IAGHI and [iamath](https://github.com/auxid-org/iamath) (for 3D) at configure time, plus [SDL](https://github.com/libsdl-org/SDL) for the 3D examples, and [Dear ImGui](https://github.com/ocornut/imgui) (MIT) for the GUI. Each has its own license. The rock texture in `examples/res` is [Rock063](https://ambientcg.com/view?id=Rock063) from ambientCG.

The embedded SDF font atlas (`src/hpp/iavis_font_atlas.hpp`) is generated from [Source Sans Pro](https://github.com/adobe-fonts/source-sans) Regular by Adobe, under the SIL Open Font License 1.1. The licence is in [src/hpp/iavis_font_atlas.LICENSE.txt](src/hpp/iavis_font_atlas.LICENSE.txt). To regenerate the atlas, run `tools/gen_sdf_atlas.cpp` (macOS) on a font file whose licence allows redistribution; never on a font that ships with the operating system.

## License

Copyright © 2026 IASoft (PVT) LTD. Licensed under the [Apache License, Version 2.0](LICENSE).
