# Nebula

Nebula is a C++17 game engine and editor built from scratch to learn rendering,
engine architecture and tooling. It has its own math library, an entity-component
scene system, a batched 2D renderer, the start of a PBR 3D renderer, and **Nebula
Studio**, a Dear ImGui editor for building scenes.

The current focus is **macOS on Apple Silicon with a native Metal backend**, written in
pure C++ through Apple's metal-cpp, with no hand-written Objective-C.

> **Status: work in progress.** Development happens on the `mac` branch. The 2D editor
> workflow runs on Metal. Play mode, depth testing and audio are being ported or fixed.
> See [`docs/MACOS_STATUS.md`](docs/MACOS_STATUS.md) for the detailed list.

![Nebula Studio](screenshots/mainEditor.png)
<sub>Screenshot from the 2020 OpenGL build.</sub>

---

## Contents

- [Features](#features)
- [Platform support](#platform-support)
- [Getting started](#getting-started)
- [Using the engine without the editor](#using-the-engine-without-the-editor)
- [Repository layout](#repository-layout)
- [Roadmap](#roadmap)
- [Documentation](#documentation)

## Features

### Working

- **Metal renderer (macOS):** metal-cpp backend with runtime-compiled `.metal` shaders and
  shader reflection (uniforms are bound by name)
- **Renderer2D:** batched quads and lines, 32 texture slots per batch, up to 100k quads
  per batch, tiling and tinting, sprite sheets (`TileMap`)
- **Framebuffers** with color and entity-ID attachments, and **mouse picking**
- **Entity-component system** on [EnTT]: tags, transforms, sprites, cameras, mesh,
  parent/child hierarchy
- **Native C++ scripting** through `ScriptableEntity` (`OnCreate`/`OnUpdate`/`OnDestroy`)
- **Scene serialization** to YAML (`.nst`) and project files (`.nsp`)
- **OBJ mesh import** with materials and textures, plus a static PBR shader
- **Dear ImGui (docking)** integration, with Retina support on macOS
- **Event system** (window, keyboard, mouse) and polled `Input`
- **Hand-written math library:** `Vec2/3/4`, `Mat3/4`, `Quat`, `AABB`
- **Virtual file system** for project-relative asset paths
- **Profiling:** Chrome-trace instrumentation (`NEB_PROFILE_*`) and Metal GPU capture
- **Nebula Studio editor:** project picker, scene hierarchy, component inspector,
  ImGuizmo transform gizmos, editor camera, copy/paste entities, autosave, log panel,
  shader hot-reload (Shift+F5)

### Partial

- **3D meshes on Metal:** they render, but there's no depth testing yet
- **Play mode:** scripts run, but runtime scene rendering is broken
- **Window management on macOS:** resize, zoom and fullscreen work. Maximize, minimize,
  vsync, icon and window style setters are stubs
- **Scene serialization:** meshes and scripts aren't saved yet

### Not yet implemented

- Depth/stencil, alpha blending and MSAA on Metal
- Skeletal animation on Metal (GLSL version exists), cube maps on Metal
- FBX import
- Audio (the old OpenAL system is disabled)
- Physics, particles, text rendering, multithreaded rendering
- Asset browser and asset pipeline. Engine shaders currently live with the editor's assets

## Platform support

| Platform | Graphics | Status |
|---|---|---|
| macOS (Apple Silicon) | Metal | **Active.** Builds and runs the editor |
| macOS (Intel) | Metal | Untested. The build is configured for `arm64` only |
| Linux | OpenGL | Code present, not functional on the `mac` branch |
| Windows | OpenGL | Last maintained on `master` (2022) |

## Getting started

### Requirements

- macOS on Apple Silicon (developed on macOS 15)
- Xcode installed at `/Applications/Xcode.app` (the framework search path is hardcoded)
- Rosetta 2 (the bundled premake binary is x86_64): `softwareupdate --install-rosetta`
- GNU Make (ships with the Xcode command line tools)

### Build

```sh
git clone --recursive -b mac https://github.com/KevinMiller77/Nebula.git
cd Nebula
# If you cloned without --recursive:
git submodule update --init --recursive

scripts/premake5-macos gmake2      # generate makefiles
make -j16                          # Debug build
make -j16 config=release           # Release build
```

The first build compiles all dependencies from source (glslang, SPIRV-Tools, shaderc and
others), so it takes a while.

### Run Nebula Studio

The editor **must be started from the `NebulaStudio/` directory**, because the engine
loads its shaders from `assets/shaders/` relative to the working directory.

```sh
cd NebulaStudio
../bin/Debug/macosxARM64/NebulaStudio/NebulaStudio
```

On first launch, Studio asks for an install directory and creates
`NSAssets/textures/` there. Copy `NebulaStudio/assets/internal/*.png` into that folder so
the toolbar icons appear. Then create or open a project (`.nsp`).

VS Code users can use the bundled tasks (`build`, `run`, `run mtl dbg`) and the
`(Mac) Debug` launch configuration (lldb-dap with the Metal validation layer).

## Using the engine without the editor

A game links `NebulaEngine`, subclasses `Nebula::Application`, and defines
`CreateApplication()`. The engine provides `main()`.

```cpp
#include <Nebula.h>

class MyGame : public Nebula::Application {
public:
    MyGame() : Application(this, Nebula::WindowInfo("My Game", 1280, 720)) {
        PushLayer(CreateRef<MyGameLayer>());
    }
};

Nebula::Application* CreateApplication() { return new MyGame(); }
```

For the full walkthrough (premake project, required shader assets, rendering through a
framebuffer), see [`docs/NEW_HEADLESS_PROJECT.md`](docs/NEW_HEADLESS_PROJECT.md).

## Repository layout

```
Nebula/                 Engine static library (NebulaEngine)
  src/Nebula/           Platform-agnostic engine: Core, Events, Graphics, Scene, Math, Utils
  src/Platform/         Metal + OpenGL backends, macOS/Linux/Windows windowing
  include/              metal-cpp, AppKit/MetalKit C++ bindings, EnTT, yaml-cpp headers
  ext/                  Dependencies (git submodules) + premake scripts
NebulaStudio/           Editor application and the engine's runtime assets (shaders)
docs/                   Architecture, conventions, status and guides
scripts/                premake binaries and setup scripts
premake5.lua            Workspace definition
```

## Roadmap

Near-term, in order:

1. Fix play-mode rendering and Metal frame robustness (resize, minimize)
2. Depth testing, blending and MSAA on Metal
3. Finish the macOS window and input layer (event pump, window setters, Cmd shortcuts)
4. Give the engine its own asset root so games don't depend on Studio's folder
5. Serialize meshes and scripts. Restore audio with a modern backend
6. Merge `mac` into `master`

The full backlog with file references is in [`docs/MACOS_STATUS.md`](docs/MACOS_STATUS.md).

## Documentation

| Document | Contents |
|---|---|
| [`docs/MACOS_STATUS.md`](docs/MACOS_STATUS.md) | What works, what's broken, prioritized backlog |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Subsystem reference |
| [`docs/CONVENTIONS.md`](docs/CONVENTIONS.md) | Code style and patterns to follow |
| [`docs/NEW_HEADLESS_PROJECT.md`](docs/NEW_HEADLESS_PROJECT.md) | Building a standalone app on the engine |
| [`docs/OBJC_RUNTIME_LAYER.md`](docs/OBJC_RUNTIME_LAYER.md) | How Cocoa is called from pure C++ |

## Dependencies

[EnTT], [Dear ImGui] (docking), [ImGuizmo], [yaml-cpp], [metal-cpp],
[shaderc] / [glslang] / [SPIRV-Cross] / [SPIRV-Tools], [stb_image],
[nativefiledialog], glad.

[EnTT]: https://github.com/skypjack/entt
[Dear ImGui]: https://github.com/ocornut/imgui
[ImGuizmo]: https://github.com/CedricGuillemet/ImGuizmo
[yaml-cpp]: https://github.com/jbeder/yaml-cpp
[metal-cpp]: https://developer.apple.com/metal/cpp/
[shaderc]: https://github.com/google/shaderc
[glslang]: https://github.com/KhronosGroup/glslang
[SPIRV-Cross]: https://github.com/KhronosGroup/SPIRV-Cross
[SPIRV-Tools]: https://github.com/KhronosGroup/SPIRV-Tools
[stb_image]: https://github.com/nothings/stb
[nativefiledialog]: https://github.com/mlabbe/nativefiledialog

The original demo video (2020, OpenGL) is at https://www.youtube.com/watch?v=cP7HQGcCWcU.
