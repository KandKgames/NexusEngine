# Nexus Engine

**English** · [Русский](README.ru.md) &nbsp; / &nbsp; 0.5.0 preview · C++20 · [MIT](LICENSE)

Nexus is a 3D game engine with a docking editor, a standalone player and hot-reloadable C++ scripts. Build a scene in the editor, press **F5** to play a temporary copy, then stop to return to your original scene.

![Nexus Editor with a transform gizmo, scene hierarchy, material inspector and asset browser](docs/Editor.png)

## Build and run

The tested setup is **Windows x64 with Clang 23**. Install Git, CMake 3.22 or newer, Ninja and a C++20 toolchain. The editor and player need Vulkan or OpenGL 4.3. Linux builds are unverified. macOS needs additional Vulkan portability work.

```sh
git clone --recurse-submodules https://github.com/KandKgames/NexusEngine.git
cd NexusEngine
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
```

For an existing checkout, run `git submodule update --init --recursive` before configuring. The GitHub source ZIP omits the submodule contents.

From the repository root, run either command in PowerShell.

```powershell
.\build\NexusEditor.exe
.\build\NexusPlayer.exe --scene assets/Playground.scene
```

Vulkan is the default. Use `--gl` to select OpenGL or `--vulkan` to disable fallback. To try the demo inside the editor, double-click **Playground.scene** in **Content**, press **F5**, then move with **WASD** and jump with **Space**. In the Scene view, hold the right mouse button and use WASD to fly. Press **F** to frame the selection.

![Playground in the standalone player with the controllable capsule and animated glTF mesh](docs/Playground.png)

## Inside the engine

| Module | What you can do |
| --- | --- |
| [Editor](editor/) | Arrange panels, select and transform objects, edit materials, save prefabs and keyframe positions. |
| [Renderer](engine/renderer/) | Load glTF and GLB meshes, use metallic-roughness materials, switch between ray-traced shadows and cascaded shadow maps with PCF. |
| [Simulation](engine/scene/Simulation.hpp) | Run Jolt rigid bodies and triggers at 60 Hz, blend skeletal clips and play spatial audio through miniaudio. |
| [Scripts](samples/Scripts.cpp) | Modify the four example behaviours and rebuild `NexusScripts` while the editor is running. |
| [Core](engine/core/) | Schedule jobs, publish events and iterate over archetypes in the [ECS](engine/ecs/World.hpp). |

Rebuild scripts with `cmake --build build --target NexusScripts`. Reloading recreates script instances, so their private fields reset. Scene data survives. Only load trusted native libraries.

The repository includes SPIR-V for the engine. To recompile shaders, install `glslang` or `glslangValidator` on PATH, run CMake configuration again and build the `NexusShaders` target.

## Sample game · Shift 13

[Shift 13](games/Shift13/) is a short first-person horror game built on Nexus. Restore power to a basement elevator by finding three fuses. Your flashlight stops the figure stalking the corridors. The game has a Russian interface.

| Main menu | Holding the pursuer in the beam |
| --- | --- |
| ![Shift 13 title screen in a basement corridor](docs/Shift13.png) | ![First-person gameplay with the pursuer caught in the flashlight beam](docs/ShiftChase.png) |

The game is a separate build target. Install the shader compiler described above **before configuring CMake**.

```powershell
cmake --build build --target Shift13 ShiftTests
.\build\games\Shift13\ShiftTests.exe
.\build\Shift13\Shift13.exe
```

**Enter** starts the game. Use **WASD** and the mouse to move and look around, **Shift** to run, **E** to interact, **F** for the flashlight, **Tab** for the map and **Esc** to pause.

## Headless build

To build the core sample and tests without the graphics stack, use a separate build directory.

```sh
cmake -S . -B build-core -DNEXUS_WINDOW=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

## Preview limits and license

The renderer currently caps internal resolution at 1600 × 1000 and supports one directional light. Textures use triplanar projection. Full glTF material import and animation state graphs are still in development.

Nexus source code is available under the [MIT license](LICENSE). Dependencies in [third_party](third_party/) retain their own licenses. See [CMake configuration](cmake/Studio.cmake) and the [detailed Russian guide](docs/Guide.ru.md).
