<p align="center">
  <img src="Thane/assets/icons/thane_256x256_rounded.png" width="128" alt="Thane icon">
</p>

<h1 align="center">Thane</h1>

<p align="center">A 2D and 3D game engine in C++17, for macOS (Metal) and Windows (OpenGL).</p>

<p align="center">
  <a href="https://github.com/KevinMiller77/Thane/actions/workflows/build.yml"><img src="https://github.com/KevinMiller77/Thane/actions/workflows/build.yml/badge.svg?branch=master" alt="Build status"></a>
</p>

![A cloaked character on a stone path in a tiled meadow](screenshots/demo.png)

Games are written in C++ against a static library. Thane is in development, and its API
still changes. The first full game planned on it is a 2D RPG.

## What it does

- **2D:** batched sprites, tile maps, custom sprite shaders, layer and Y sorting, and
  post effects.
- **Animation:** flipbooks, directional sequences, frame events and state machines.
- **Text:** TrueType fonts drawn from a distance field, with wrapping, alignment, and color
  and bold tags.
- **3D:** OBJ meshes with materials and a PBR shader. Meshes are static for now.
- **Scenes:** entities and components on [EnTT], parent/child transforms, C++ scripts, and
  YAML scene files.
- **Audio:** WAV, MP3, FLAC and Ogg, with positional sources.
- **App loop:** keyboard and mouse input, fixed timestep, and frame pacing.
- **Debugging:** frame capture, scripted input playback, and Chrome trace profiling.

Physics, particles, 2D lighting, game UI and an asset pipeline are planned. So is an optional
app, also called Thane, for editing assets and packaging games.

[ROADMAP.md](ROADMAP.md) lists all of it, and explains names like `E4.M1.200` in commit messages.

## Build

You need Git and curl, plus Xcode on an Apple Silicon Mac (macOS 14 or later) or Visual
Studio 2026 on Windows. The scripts download the right version of premake.

```sh
git clone --recursive https://github.com/KevinMiller77/Thane.git
cd Thane
```

**macOS**

```sh
scripts/premake.sh gmake
make -j8
bin/Debug/macosxARM64/FourWilds/FourWilds
```

Add `config=release` to `make` for a release build.

**Windows**

```powershell
scripts\premake.ps1 vs2026
```

Then open `Thane.slnx` and run `FourWilds`. The first build also compiles the shader
tools, so it takes longer.

Four Wilds is the demo in the screenshot. Walk with WASD or the arrow keys. F1 shows the collision shapes.

## The `thane` command

The build also makes `bin/Debug/macosxARM64/Thane/Thane`. Run it in your project's folder:

| Command | What it does |
|---|---|
| `thane new "Lost Lake"` | Makes a folder with a small game that runs, and downloads Thane into it |
| `thane import raw/tree.png` | Makes an asset from a picture, font, sound, mesh or folder of pictures |
| `thane reimport Tree` | Reads the picture again. Everything that uses the asset keeps working |
| `thane copy Tree Bush` | Copies an asset |
| `thane check` | Lists what is broken in a project's assets |

You don't need it to make a game. Code can do all of this too.

## Your first game

This opens a window with a square you can move with A and D. Save it as `MyGame/main.cpp`:

```cpp
#include <Thane.h>

using namespace Thane;

class Mover : public NativeScript {
protected:
    void OnUpdate(float ts) override {
        auto& transform = GetComponent<TransformComponent>();

        if (Input::IsKeyHeld(KeyCode::A)) transform.Translation.X -= 4.0f * ts;
        if (Input::IsKeyHeld(KeyCode::D)) transform.Translation.X += 4.0f * ts;
    }
};

class GameLayer : public Layer {
public:
    void OnAttach() override {
        m_Scene = CreateRef<Scene>(RenderPassSpecification());

        Entity camera = m_Scene->CreateEntity("Camera");
        camera.AddComponent<CameraComponent>().Camera.SetOrthographicSize(10.0f);

        Entity player = m_Scene->CreateEntity("Player");
        player.AddComponent<SpriteRendererComponent>().Color = { 0.9f, 0.4f, 0.2f, 1.0f };
        player.AddComponent<NativeScriptComponent>().Bind<Mover>();

        m_Scene->OnPlay();
    }

    void OnDetach() override { m_Scene->OnStop(); }
    void OnUpdate(float ts) override {
        m_Scene->OnUpdateRuntime(ts);
        m_Scene->OnDrawRuntime();
    }

private:
    Ref<Scene> m_Scene;
};

class MyGame : public Application {
public:
    MyGame() : Application(WindowInfo("My Game", 1280, 720)) {
        PushLayer(CreateRef<GameLayer>());
    }
};

Application* CreateApplication() { return new MyGame(); }
```

Add the project to the end of the root `premake5.lua`:

```lua
project "MyGame"
    kind "ConsoleApp"
    ThaneApp()
    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location "build"
    files { "MyGame/**.h", "MyGame/**.cpp" }
```

Run premake again and build. The engine provides `main()` and calls your
`CreateApplication()`.

## In the repo

| Folder | What's there |
|---|---|
| `Thane/src/Thane` | The engine: scenes, graphics, animation, audio, math |
| `Thane/src/Platform` | The Metal and OpenGL backends, and window code for each OS |
| `Thane/assets` | Built-in shaders, font, icons, and pictures of keys and buttons |
| `Thane/ext` | Third-party libraries, as submodules |
| `FourWilds` | The demo |
| `Tools` | The `thane` command |
| `Tests` | Engine tests. Run `bin/Debug/macosxARM64/Tests/Tests` after a build |

## Built with

[EnTT], [Dear ImGui], [ImGuizmo], [metal-cpp], [miniaudio], [yaml-cpp], [stb],
[nativefiledialog], [glad], [shaderc], [glslang], [SPIRV-Cross], [SPIRV-Tools]
and [doctest].

## License

Thane is under the [Apache License 2.0](LICENSE). You can use it in commercial and
closed-source games.

The demo's art in `FourWilds/raw/textures` is not included:
[all rights reserved](FourWilds/raw/textures/LICENSE). Third-party libraries and
the built-in font keep their own licenses.

The pictures of keys and buttons are from [Input Prompts] by Kenney, who gives them away
under [CC0](Thane/assets/prompts/LICENSE). Your game can ship them too. Xbox, PlayStation and
Nintendo Switch are trademarks of their owners, who have nothing to do with Thane.

[Input Prompts]: https://kenney.nl/assets/input-prompts
[EnTT]: https://github.com/skypjack/entt
[Dear ImGui]: https://github.com/ocornut/imgui
[ImGuizmo]: https://github.com/CedricGuillemet/ImGuizmo
[metal-cpp]: https://developer.apple.com/metal/cpp/
[doctest]: https://github.com/doctest/doctest
[miniaudio]: https://miniaud.io
[yaml-cpp]: https://github.com/jbeder/yaml-cpp
[stb]: https://github.com/nothings/stb
[nativefiledialog]: https://github.com/mlabbe/nativefiledialog
[glad]: https://github.com/Dav1dde/glad
[shaderc]: https://github.com/google/shaderc
[glslang]: https://github.com/KhronosGroup/glslang
[SPIRV-Cross]: https://github.com/KhronosGroup/SPIRV-Cross
[SPIRV-Tools]: https://github.com/KhronosGroup/SPIRV-Tools
