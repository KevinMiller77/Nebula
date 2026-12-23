# Roadmap

What is built, what is next, and what the names in commit messages mean.

## Reading a name

Work is named epic, milestone, task. `E4.M1.200` is epic 4, milestone 1, task 200.

| Part | Example | What it is |
|---|---|---|
| Epic | `E4` | A large goal, ending in something you can run |
| Milestone | `E4.M1` | One part of an epic, usable on its own |
| Task | `E4.M1.200` | One piece of work, made of one or more commits |

A commit that belongs to a task ends with a line like this:

```
Roadmap: E4.M1.200 (Engine tests)
```

To see everything done for a task, run `git log --grep="E4.M1.200"`.

Tasks count in hundreds so that a late one fits in between, as 101. Numbers never change
once used. A missing number is a task that was dropped or left for games to do. Commits
without the line are small fixes, or older than this file.

## Where it stands

A task is done when it works on both macOS and Windows.

| Epic | Goal | Status |
|---|---|---|
| E1 | macOS does what Windows does | Done |
| E2 | One codebase for both platforms | Done |
| E3 | Render and scene core | Done |
| E4 | Asset files | In progress |
| E5 | A walkable world | Started |
| E6 | Game UI | Started |
| E7 | RPG and story systems | Started |
| E8 | Look and sound | Started |
| E9 | Shipping a game | Planned |
| E10 | The Thane app on Thane's own UI | Planned |

The demo, Four Wilds, grows with each epic and uses every system at least once.

## E1: macOS does what Windows does

**E1.M1 Rendering**

| Task | Work | Status |
|---|---|---|
| 100 | Shader errors | Done |
| 200 | Depth test | Done |
| 300 | Alpha blending | Done |
| 400 | MSAA | Done |
| 500 | Pipelines on Metal | Done |

**E1.M2 Window and audio**

| Task | Work | Status |
|---|---|---|
| 100 | VSync | Done |
| 200 | Window controls | Done |
| 300 | Audio, on both platforms | Done |

## E2: One codebase for both platforms

**E2.M1 One codebase**

| Task | Work | Status |
|---|---|---|
| 100 | Merge the macOS branch into `master` | Done |
| 200 | Pick the graphics API per platform | Done |
| 300 | Shader paths that work on every backend | Done |
| 400 | Find engine assets from any folder | Done |
| 500 | Move the old editor out | Done |

**E2.M2 Builds**

| Task | Work | Status |
|---|---|---|
| 100 | A premake module that games include | Done |
| 200 | Windows build working again | Done |
| 300 | CI on macOS and Windows | Done |
| 400 | Pinned premake, fetched by script | Done |

**E2.M3 Debug tools**

| Task | Work | Status |
|---|---|---|
| 100 | Frame capture and scripted input | Done |

## E3: Render and scene core

**E3.M1 2D renderer**

| Task | Work | Status |
|---|---|---|
| 100 | One pipeline model for 2D and 3D | Done |
| 200 | Sprites with materials | Done |
| 300 | Draw straight to the window | Done |
| 400 | Blending, depth and sorting | Done |
| 500 | Render layers and post effects | Done |
| 600 | Sprite flip | Done |

**E3.M2 Text**

| Task | Work | Status |
|---|---|---|
| 100 | Text | Done |

**E3.M3 App loop**

| Task | Work | Status |
|---|---|---|
| 100 | ImGui is optional | Done |
| 200 | Fixed timestep | Done |
| 300 | VSync and frame pacing | Done |
| 400 | Scenes follow the window size | Done |

**E3.M4 Scenes**

| Task | Work | Status |
|---|---|---|
| 100 | Child transforms | Done |
| 200 | Entity types | Done |
| 300 | Several scripts per entity | Done |

**E3.M5 Cleanup**

| Task | Work | Status |
|---|---|---|
| 100 | Cleanup pass | Done |

## E4: Asset files

Every asset becomes a file with its own ID, so moving or renaming it breaks nothing.
Everything can still be made in code with no file.

**E4.M1 Asset core**

| Task | Work | Status |
|---|---|---|
| 100 | IDs that never clash | Done |
| 101 | Rename the demo to Four Wilds | Done |
| 200 | Engine tests | Done |
| 300 | Text asset files | Done |
| 400 | Binary asset files | Done |
| 500 | Find assets by ID or name | Planned |

**E4.M2 Import**

| Task | Work | Status |
|---|---|---|
| 100 | Textures | Done |
| 200 | Fonts | Planned |
| 300 | Import from code | Planned |

**E4.M3 First asset types**: 100 sprites, 200 tile sets, 300 materials, 400 collision
shapes drawn over the game.

**E4.M4 Projects**: 100 project settings, 200 the `thane` command.

## E5: A walkable world

**E5.M1 Physics**

| Task | Work | Status |
|---|---|---|
| 100 | 2D physics | Planned |
| 200 | Sprite and tile collision | Planned |
| 300 | Spawn and remove entities during play | Done |

**E5.M2 Making maps**: 100 the Thane app's window, 200 collision shape tool, 300 tile maps
and a tool to paint them (tile maps work, the tool doesn't exist yet), 400 asset hot reload.

**E5.M3 The player**: 100 input actions, 200 camera, 300 find the nearest entity.

**E5.M4 Scenes and state**: 100 session, 200 scene switching, 201 scene entry, 300 scenes
that remember changes, 400 app states and pausing.

## E6: Game UI

**E6.M1 Drawing**: 100 UI pass (started), 200 more characters, 300 layout, 400 widgets.

**E6.M2 Using it**: 100 input routing, 200 keyboard and gamepad navigation, 300 button
prompts, 400 drag and drop.

**E6.M3 Motion and data**: 100 tweens and timers, 200 text reveal, 300 UI from data files.

## E7: RPG and story systems

Quests, inventories and combat are game code. The engine supplies what they are built from.

**E7.M1 Story**: 100 data tables, 200 events, 300 variables, 400 debug console, 500 app
clock, 600 string tables, 700 dialogue.

**E7.M2 Characters**: 200 random numbers (started), 500 pathfinding, 600 behavior.

**E7.M3 Scenes and saves**: 100 scene files and prefabs, 200 scene tool, 300 save and load.

**E7.M4 Playable demo**: 100 `thane package`, 200 data and dialogue tools, 300 finish the
demo from start to end.

## E8: Look and sound

**E8.M1 Animation and effects**: 100 animation assets and tool (animation works, the tool
doesn't exist yet), 200 particles, 300 hit effects, 400 parallax.

**E8.M2 Light**: 100 2D lighting, 200 day and night.

**E8.M3 Sound**: 100 music, streaming and mixing (basic audio works), 200 world sound.

**E8.M4 Cutscenes**: 100 cutscenes.

## E9: Shipping a game

**E9.M1 Packages**: 100 release archive, 200 signed app and installer, 300 store build.

**E9.M2 Player settings**: 100 settings, 200 accessibility.

**E9.M3 Quality**: 100 logs and crash reports, 200 profiling overlay, 300 performance
budget, 400 full playthrough test.

## E10: The Thane app on Thane's own UI

**E10.M1 Our UI in the app**: 100 tool widgets, 200 move the tools over.

**E10.M2 Playing inside the app**: 100 games as a library, 200 code hot reload, 300 play
inside the window.

## Later: 3D

The first game is 2D, so these wait:

- Lighting: directional, point and spot lights with shadows
- Cubemaps and a skybox
- glTF import
- Skeletal animation
