# Nebula

Nebula is a C++17 game engine built from scratch to learn rendering, engine
architecture and tooling. It has its own math library, an entity-component scene system,
a batched 2D renderer, the start of a PBR 3D renderer and audio. **Nebula Studio**, its
Dear ImGui editor, lives in its own repository with this one as a submodule.

It runs on **macOS with a native Metal backend**, written in pure C++ through Apple's
metal-cpp with no hand-written Objective-C, and on **Windows with OpenGL**.

> **Status: work in progress.** macOS is feature complete for the current scope. The
> Windows build is being brought back up. The goal is a 2D RPG built on the engine; see
> [`docs/ENGINE_ROADMAP.md`](docs/ENGINE_ROADMAP.md).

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
- **Metal rendering:** depth testing, alpha blending, MSAA, entity picking
- **Audio** (miniaudio): wav, mp3, flac and ogg, spatial sources and a listener
- **Window management on macOS:** resize, fullscreen, minimize/maximize, VSync, icon,
  borderless, floating, click-through, app menu with standard shortcuts
- **Logging** with history and sinks (the editor shows it live)

### Partial

- **3D meshes:** OBJ only, static
- **Scene serialization:** scripts aren't saved yet

### Not yet implemented

- Skeletal animation, glTF/FBX import, cube maps (planned for later, after the 2D work)
- Physics, particles, text rendering, multithreaded rendering
- Asset browser and asset pipeline

## Platform support

| Platform | Graphics | Status |
|---|---|---|
| macOS (Apple Silicon) | Metal | **Active.** Builds and runs the demo and the editor |
| Windows | OpenGL | Being brought back up. CI builds it on every push |
| macOS (Intel) | Metal | Untested. The build is configured for `arm64` only |
| Linux | OpenGL | Code present, not maintained |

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

On Windows, the OpenGL path also compiles glslang, SPIRV-Tools and shaderc from source,
so the first build takes a while.

### Run the demo

```sh
bin/Debug/macosxARM64/CallOfTheForest/CallOfTheForest
```

CallOfTheForest is a small 2D platformer that shows the engine's features. VS Code users
can use the bundled tasks (`build`, `run`, `run mtl dbg`) and the `(Mac) Debug` launch
configuration (lldb-dap with the Metal validation layer).

The editor is built from the NebulaStudio repository.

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

For the full walkthrough (premake project, rendering through a framebuffer), see [`docs/NEW_HEADLESS_PROJECT.md`](docs/NEW_HEADLESS_PROJECT.md).

## Repository layout

```
Nebula/                 Engine static library (NebulaEngine)
  src/Nebula/           Platform-agnostic engine: Core, Events, Graphics, Scene, Math, Utils
  src/Platform/         Metal + OpenGL backends, macOS/Linux/Windows windowing
  include/              metal-cpp, AppKit/MetalKit C++ bindings, EnTT, yaml-cpp headers
  ext/                  Dependencies (git submodules) + premake scripts
  assets/               Built-in engine assets (shaders)
  premake5.lua          Engine build module: dependencies, NebulaEngine, NebulaApp()
CallOfTheForest/        2D tech demo
docs/                   Architecture, conventions, status and guides
scripts/                premake binaries and setup scripts
premake5.lua            Workspace: the engine module plus CallOfTheForest
```

## Roadmap

Milestones, from [`docs/ENGINE_ROADMAP.md`](docs/ENGINE_ROADMAP.md): a shared macOS +
Windows base, then a render core for 2D, 2D game systems (physics, sprites, tilemaps,
lighting), hot reload, UI, RPG systems (stats, dice, inventory, dialogue, save/load) and
shipping. Bugs and platform gaps are in [`docs/MACOS_STATUS.md`](docs/MACOS_STATUS.md).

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
