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
| E4 | Asset files | Done |
| E5 | A walkable world | Started |
| E6 | Game UI | Started |
| E7 | RPG and story systems | Started |
| E8 | Look and sound | Started |
| E9 | Shipping a game | Planned |
| E10 | The Thane app on Thane's own UI | Planned |

The demo, Four Wilds, grows with each epic and uses every system at least once.

## The Thane app

An optional app for people who would rather click than type: a window for a project's
assets, with a tool for each kind. Everything it does can also be done in code. It isn't
an epic of its own, because each tool is built with the system it edits. The terminal commands work today.

| Task | Part of the app |
|---|---|
| E4.M4.200 | Terminal commands, such as `thane new` and `thane import` |
| E5.M2.100 | The window: open a project, see its assets, import by dragging files in |
| E5.M2.101 | Open an asset in another program. Saving there updates the asset |
| E5.M2.200 | Draw collision shapes |
| E5.M2.202 | Make collision tags and set what each pair does |
| E5.M2.203 | Make action sets |
| E5.M2.300 | Paint tile maps |
| E7.M3.200 | Place and edit things in a scene |
| E7.M4.100 | Package a game |
| E7.M4.200 | Edit data tables and dialogue |
| E8.M1.100 | Edit animations |
| E10.M1 | Built on Thane's own UI |
| E10.M2 | Play the game inside the window |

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
| 500 | Find assets by ID or name | Done |

**E4.M2 Import**

| Task | Work | Status |
|---|---|---|
| 100 | Textures | Done |
| 200 | Fonts | Done |
| 300 | Import from code | Done |
| 400 | Thane owns the asset folder. Your raw files stay in a folder you name | Done |

**E4.M3 First asset types**

| Task | Work | Status |
|---|---|---|
| 100 | Sprites: part of a texture, with a pivot and collision shapes | Done |
| 200 | Tile sets, with collision shapes and tags for each tile | Done |
| 201 | Shaders: one asset for the Metal and GL versions, which checks that they match | Done |
| 300 | Materials: a shader, its values and textures in one file | Done |
| 301 | Flipbooks: a folder of pictures as one asset | Done |
| 302 | Animation sequences, and the source that names them | Done |
| 303 | Animation state machines | Done |
| 304 | Sounds | Done |
| 305 | Tile maps | Done |
| 306 | Cube textures, for skies. Drawing them on macOS comes with 3D | Done |
| 307 | Meshes | Done |
| 308 | Scenes: entities, their components and scripts in one file | Done |
| 400 | Draw collision shapes over the game | Done |

**E4.M4 Projects**

| Task | Work | Status |
|---|---|---|
| 100 | Project settings | Done |
| 200 | The `thane` command | Done |

## E5: A walkable world

**E5.M1 Physics**

Thane's own physics and collision engine, with no outside library.

| Task | Work | Status |
|---|---|---|
| 100 | Shape math: do two shapes touch, where, and how deep | Done |
| 101 | Colliders: choose the shape, size and place of what an entity bumps with | Done |
| 102 | A pivot for flipbooks, so a character stands on its feet | Done |
| 103 | Tags for shapes, also your own, and which ones block, overlap or ignore each other | Done |
| 104 | The physics world, run in fixed steps | Done |
| 105 | Collision events for scripts | Done |
| 106 | Raycasts, shape casts and overlap checks | Done |
| 107 | Everything has a name. A second `Tree` becomes `Tree1` | Done |
| 200 | Sprite and tile collision | Done |
| 201 | Move and slide along walls, for any character | Done |
| 202 | The player's collider in Four Wilds | Done |
| 300 | Spawn and remove entities during play | Done |
| 400 | Rigid bodies: mass, forces, gravity and spin | Planned |
| 401 | Friction and bounce | Planned |
| 402 | Bodies at rest sleep, and fast ones don't pass through walls | Planned |
| 403 | Joints | Planned |

**E5.M2 Making maps**

| Task | Work | Status |
|---|---|---|
| 100 | The Thane app's window | Planned |
| 101 | Edit in: open an image, font or sound in another program, and saving there updates the asset | Planned |
| 200 | Collision shape tool | Planned |
| 201 | Change an entity's collider in the app | Planned |
| 202 | Make collision tags and set what each pair does | Planned |
| 203 | Make action sets | Planned |
| 300 | A tool to paint tile maps | Planned |
| 400 | Asset hot reload | Planned |

**E5.M3 The player**

| Task | Work | Status |
|---|---|---|
| 100 | Action sets: say what the player can do, and which keys do it | Planned |
| 101 | Gamepads | Planned |
| 102 | Events: send one, and whoever listens hears it | Planned |
| 103 | Scripts sleep when they have nothing to do each frame | Planned |
| 104 | When an action counts: hold, tap, double tap, repeat, toggle | Planned |
| 105 | Animation notifies on scripts | Planned |
| 200 | Camera | Planned |
| 300 | Find the nearest entity | Planned |

**E5.M4 Scenes and state**

| Task | Work | Status |
|---|---|---|
| 100 | Session: what outlives a scene | Planned |
| 200 | Scene switching | Planned |
| 201 | Scene entry: why and where a scene was entered | Planned |
| 300 | Scenes that remember changes | Planned |
| 400 | App states and pausing | Planned |

## E6: Game UI

**E6.M1 Drawing**

| Task | Work | Status |
|---|---|---|
| 100 | UI pass. Drawing over the game works, sizes in screen pixels are left | Started |
| 200 | More characters, such as accents | Planned |
| 300 | Layout | Planned |
| 400 | Widgets | Planned |

**E6.M2 Using it**

| Task | Work | Status |
|---|---|---|
| 100 | Input routing between UI and game | Planned |
| 200 | Keyboard and gamepad navigation | Planned |
| 300 | Button prompts | Planned |
| 400 | Drag and drop | Planned |

**E6.M3 Motion and data**

| Task | Work | Status |
|---|---|---|
| 100 | Tweens and timers | Planned |
| 200 | Text that types itself out | Planned |
| 300 | UI from data files | Planned |

## E7: RPG and story systems

Quests, inventories and combat are game code. The engine supplies what they are built from.

**E7.M1 Story**

| Task | Work | Status |
|---|---|---|
| 100 | Data tables | Planned |
| 300 | Variables | Planned |
| 400 | Debug console | Planned |
| 500 | App clock | Planned |
| 600 | String tables | Planned |
| 700 | Dialogue | Planned |

**E7.M2 Characters**

| Task | Work | Status |
|---|---|---|
| 200 | Random numbers. Seeds work, weighted picks are left | Started |
| 500 | Pathfinding | Planned |
| 600 | Behavior | Planned |

**E7.M3 Scenes and saves**

| Task | Work | Status |
|---|---|---|
| 100 | Prefabs: an entity to place many times | Planned |
| 200 | Scene tool | Planned |
| 300 | Save and load | Planned |

**E7.M4 Playable demo**

| Task | Work | Status |
|---|---|---|
| 100 | `thane package` | Planned |
| 200 | Data and dialogue tools | Planned |
| 300 | Finish the demo from start to end | Planned |

## E8: Look and sound

**E8.M1 Animation and effects**

| Task | Work | Status |
|---|---|---|
| 100 | Animation tool. Animation works, the tool is left | Started |
| 200 | Particles | Planned |
| 300 | Hit effects | Planned |
| 400 | Parallax | Planned |

**E8.M2 Light**

| Task | Work | Status |
|---|---|---|
| 100 | 2D lighting | Planned |
| 200 | Day and night | Planned |

**E8.M3 Sound**

| Task | Work | Status |
|---|---|---|
| 100 | Music, streaming and mixing. Sounds work | Started |
| 200 | World sound | Planned |

**E8.M4 Cutscenes**

| Task | Work | Status |
|---|---|---|
| 100 | Cutscenes | Planned |

## E9: Shipping a game

**E9.M1 Packages**

| Task | Work | Status |
|---|---|---|
| 100 | Release archive | Planned |
| 200 | Signed app and installer | Planned |
| 300 | Store build | Planned |

**E9.M2 Player settings**

| Task | Work | Status |
|---|---|---|
| 100 | Settings | Planned |
| 200 | Accessibility | Planned |

**E9.M3 Quality**

| Task | Work | Status |
|---|---|---|
| 100 | Logs and crash reports | Planned |
| 200 | Profiling overlay | Planned |
| 300 | Performance budget | Planned |
| 400 | Full playthrough test | Planned |

## E10: The Thane app on Thane's own UI

**E10.M1 Our UI in the app**

| Task | Work | Status |
|---|---|---|
| 100 | Tool widgets | Planned |
| 200 | Move the tools over | Planned |

**E10.M2 Playing inside the app**

| Task | Work | Status |
|---|---|---|
| 100 | Games as a library | Planned |
| 200 | Code hot reload | Planned |
| 300 | Play inside the window | Planned |

## Later: 3D

The first game is 2D, so these wait:

| Work | Status |
|---|---|
| Lighting: directional, point and spot lights with shadows | Later |
| Cubemaps and a skybox | Later |
| glTF import | Later |
| 3D physics | Later |
| Skeletal animation | Later |
| Update a mesh when its `.mtl` file or pictures change | Later |

## Later: side-view games

| Work | Status |
|---|---|
| Jumping, slopes, ladders and platforms you can jump up through | Later |
