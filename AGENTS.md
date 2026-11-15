# AGENTS.md

## Project

Nexium - a personal C++ game engine. Currently focused on 2D scene rendering, an ECS architecture, and an ImGui-based
editor. Before, it had implementation and ready to use components for 3D world and env. But now, the focus on the 2D
to simplify development based on the size of a team.

### Development process

This project is being developed by one, sometimes two people after usual working day. The final game is to get custom game engine to write some games.
Don't be too picky to some moments, because a lot of things, of course, can be optimized/improved - but lack of time and people here is the main issue.

Also, this project is trying to be totally non-AI. To develop own skills by manual coding. So, usually the developer uses AI only for some review process, refactoring, and some menial/routine job.

### Rules:

1. The main guideline for all of us - TDD. If you're not sure, put a test, dive deeper, and after that look at the code.
2. If you do commit, totally never include your collaboration message. Commit message should be clear, short, and without any mentions about collaborations. After that, push it.
3. If you have gitea-mcp connection -> use it. Create a PR, if this is a new branch, and this branch doesn't have some new PR. If you don't have Gitea MCP - ask use to install it, just in term of recomendations.
4. If the user asks to create a task/issue/bug -> use the `create-issue` skill. It goes to YouTrack, project Nexium (NEX).

## Architecture

Nexium is a single-threaded engine split into eight layers of static libraries. Its ECS is a tree of reflected
components, not archetype storage: scene objects, cameras, input controllers, animators, and editor windows all derive
from `NX::BaseComponent`.

`docs/nexium/modules/` covers each topic in more depth; start at `engine_architecture/pages/index.adoc`. Those pages can
lag behind, so when they disagree with the code, trust the code.

### Layers

| #   | Directory in `sources/` | Contents                                                                               |
| --- | ----------------------- | -------------------------------------------------------------------------------------- |
| 8   | `Editor`                | ImGui windows and widgets, property panels, object picking, transform gizmo            |
| 7   | `NxRuntime`             | Startup, main loop, saving on exit                                                     |
| 6   | `NxWorld`               | `GameInstance`, `World`, scenes and their objects, cameras, animation, input routing   |
| 5   | `NxSubsystems`          | `AssetsManager`, `ShaderManager`, vertex data, text rendering                          |
| 4   | `NxFundamental`         | Component base and factory, transforms, JSON persistence, asset types, texture atlases |
| 3   | `RawBackend`            | OpenGL textures and framebuffers, image loading (stb), fonts (FreeType)                |
| 2   | `Platform`              | Window and input devices (GLFW), OpenGL loader (glad)                                  |
| 1   | `Foundation`            | Paths and configuration, logging, latency profiler                                     |

- A layer may include only the layers below it. `NxRuntime` and `NxWorld` call the editor through the
  `ApplicationIntegration` interface, never directly. The one known violation is `NxSubsystems/Graphics/Font.cpp`,
  which includes `Camera.h` from `NxWorld`; don't add more.
- Each layer is split into small CMake targets with names like `Nexium::World::Base`. Add new sources and public headers
  to the module's `CMakeLists.txt`, unless it uses a glob, as `Editor` and `game-examples/dino-game` do.
- `Core::` types such as `StringAtom`, `IntrusivePtr`, and `Delegate` come from `dependencies/Utils`.

### Components (ECS)

- To add a component, put `CLASS();` above the class, `ECS_DECL(Foo, NX::Parent);` inside it, and `ECS_IMPL(Foo);` in
  the `.cpp`. JRM generates a `.generated.h` file next to the header and adds the `#include` for it.
- `ECS_IMPL` registers the type in `GlobalComponentFactory` through a static initializer, so there is no type list to
  edit. A linker normally drops static-library files that nothing references, and their registrations with them.
  `World::Base` and `Editor::Base` are linked with `WHOLE_ARCHIVE` to prevent this. In any other library, a component
  registers only if other code references something in its `.cpp`.
- `BaseComponent::onTick()` ticks the children, so an override must call its parent's version to keep them ticking.
- Scene and `.nx` files store type names (`NX::SceneObj::Rectangle`) and `FIELD()` member names (`_atlasName`). Renaming
  a type makes files that use it fail to load, and renaming a field silently resets its saved value to the default.
  Update the files in `data/` along with the code.

### Runtime and scenes

- `game-examples/dino-game/main.cpp` creates the global `gGameInstance`, then `Runtime` and `EditorIntegration`. The
  editor is always linked in; F1 switches between it and the plain game view.
- `GameInstance` owns `World` (time and start scene), `SceneManager`, and `AssetsManager`. Reach them through the
  functions in `NxWorld/Framework/GameInstanceAccess.h`, such as `GetWorld()` and `GetCurrentCamera()`. `ShaderManager`,
  `InputSystem`, and `CacheSystem` are singletons with similar `Get...()` functions.
- Each frame, `NxRuntime/Runtime.cpp` polls and routes input, ticks the current scene, draws the editor UI, draws the
  scene, applies queued scene changes, and swaps buffers.
- `SceneManager` loads every scene in `Scene::GetScenesDir()`, but only the current one ticks and draws. Code that runs inside a
  tick must change scenes with `requestCurrentScene()`, `requestCloseScene()`, or `requestRemoveScene()`; the immediate
  versions are refused there.
- In the editor, a stopped scene ticks only its spectator and is drawn through its spectator camera. While it plays
  (F5), and in the game view, every object ticks and the main camera is used. Both cameras are chosen explicitly. If the
  one that applies isn't set, the scene isn't drawn and `GameInstance::onTick()` isn't called.
- Play saves the scene to its file and Stop loads it back; no copy is kept in memory. So a playing scene is never
  written: _Save all_, quitting, and renaming leave its file alone, and a scene that can't be saved doesn't start
  playing. The F1 game view has no such protection: it runs the authored scene, and quitting saves what happened there.
- An object placed from a `.nx` asset saves only its name, transform, and what `getTypeSpecificSceneDataAsJson()`
  returns. Any other change to that object is lost when the scene reloads.

### Rendering

- The context is OpenGL 4.6 core, but CI runs on 4.5, so keep shaders at `#version 450` or lower.
- A shader is a pair of files, `data/assets/shaders/<name>.vert` and `<name>.frag`, fetched with
  `GetShaderManager().getShaderProgram("<name>"_atom)`. Set its vertex layout in `GameInstance::initializeShaders()`, or
  in an `onLoadShaders()` override for a game's own shaders.
- `Scene::directDraw()` draws the grid (only in the editor, while the scene is stopped), then the root objects in scene
  order, each followed by its children. `SceneObject::draw()` is final, so objects override `onDraw()`. Nothing is
  sorted by depth; at equal z, the object drawn later is on top.
- Sprites are `SceneObj::Rectangle` quads that sample a named texture atlas. Atlases are packed at startup from image
  folders in `GameInstance::loadCoreResources()`.
- The infinite grid is a shader (`grid.vert`, `grid.frag`) with LOD, anti-aliasing, and axis highlighting. It works with
  both orthographic and perspective cameras.

### Editor

- An editor window is a component derived from `BaseEWC`. `GameEditor` finds these types by `Tag_EditorWindow` and
  creates one window of each, so there is no window list to edit.
- Property panels are generated from `FIELD()` by `Gui::PropertyGrid`. Labels, setters, and limits come from the
  field's annotations (`R::Meta`, `R::Min`). What a field can't describe, such as computed rows and rules that differ
  between scene objects and `.nx` assets, goes to `EditorPropertyCustomizations.cpp`.
- `Windows/ECSAdapters/` holds the parts of the asset editor that aren't field data, such as previews. New adapters must
  be added in `NxECSBasedEditorEWC::onOpen()`.
- Clicking in the viewport casts a ray through the active camera, orthographic or perspective, and can hit only
  `SceneObj::Rectangle` and its subclasses. 3D meshes are picked with a separate color-ID pass.

### Assets, input, and saving

- `AssetsManager` scans `data/` at startup for `.nx` (component templates, called Blueprints in the editor), `.nxtex`
  (textures), and `.nxfface` (fonts). An asset's ID is its path from the project folder, such as
  `"data/assets/Player.nx"_atom`, so moving or renaming a file breaks references to it.
- The project folder is compiled in. By default it is the repository root; a game sets its own by calling
  `nexium_set_project_dir()` in its `CMakeLists.txt`. `DinoGame` uses `game-examples/dino-game/`, where `data` is a
  symlink to the root `data/`, so its own assets have IDs like `"assets/DinoPlayer.nx"_atom`.
- `InputSystem` queues window and gamepad events and offers them to `InputController` components in priority order. By
  default, a controller that has a binding for an event consumes it. Gameplay code adds actions to a controller and
  reads their values; see `game-examples/dino-game/Player.cpp`.
- `GetCacheSystem()` saves JSON under `data/`, and scenes under `scenes/` in the folder set by
  `nexium_set_game_assets_dir()` (`game-data/` for `DinoGame`). Both paths are compiled in. Running `DinoGame` from any
  directory rewrites tracked files there on exit: scenes, the world, and editor windows. Compare `git status` before and
  after a run, and don't commit changes you didn't intend.

### Placeholders and disabled code

- `ActorManager`, `CameraManager`, `ControllerManager`, `WorldObjectManager`, `GameInstanceSubsystem`, `GameState`,
  `PlayerState`, and `UserInterface` only provide logging so far.
- `AssetsManager::getSkybox()` asserts, so skybox assets can't be loaded.
- 3D code (`StaticMesh`, `StaticMeshBundle`, the Assimp importer) compiles only with `-DNEXIUM_ENABLE_3D_MODULE=ON`. CI
  never builds it.

## Build

- CMake 3.30 or newer, cross-platform (Linux, Windows): MSVC / GCC / Clang.
- MSVC debug info: use `/Z7`, not `/Zi` — required for ccache compatibility.
- CI runs on self-hosted Gitea (gitea.vakon.dev) via act_runner:
  clang-format, clang-tidy, build (GCC+Clang), unit tests, valgrind.

## Project Workflows

The skills in `.agents/skills/<name>/SKILL.md` are shared and repository-independent: they
hold the general procedure and rules. The exception is `create-issue`, which is
Nexium-only and has no section here. The sections below match the skill names and hold only
the Nexium-specific values. Read both, and where they differ, this file wins.

### Shared configuration

- Run every command from the repository root unless a workflow says otherwise.
- The standard build directory is `build/`; legacy local layouts may also use
  `build/{clang,gcc}/{debug,release}`. Substitute the selected configured directory in
  every command and artifact path consistently.
- CMake writes executables to `<build_dir>/bin/` and libraries to `<build_dir>/lib/`.
- Tests and benchmarks are disabled by default. Configure with `-DNEXIUM_DISABLE_TESTS=OFF`
  or `-DNEXIUM_DISABLE_BENCHMARKS=OFF` when the requested workflow needs them.
- If required submodules are missing, synchronize their recorded configuration and check
  out the revisions pinned by this repository:

    ```sh
    git submodule sync --recursive
    git submodule update --init --recursive
    ```

    Do not add `--remote`, force submodule contents, or update submodules beyond the pinned
    revisions unless the user explicitly requests that operation.

### `build`

Configure when `build/` is absent or unconfigured, then build incrementally:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DNEXIUM_DISABLE_TESTS=OFF
cmake --build build --parallel
```

The all-target build runs `CodeGenerator` and builds `DinoGame`, plus `Nexium_Tests` and
`Nexium_ECS_Benchmarks` when enabled. Current Linux CI (`cpp-ci` image, Debian 13) uses
Clang 22 and GCC 14; no Windows job is configured.

### `clean-build`

After removing the build directory, use the `build` commands above, including
`-DNEXIUM_DISABLE_TESTS=OFF`. Do not remove generated JRM headers.

### `test`

Tests use GoogleTest and are not registered with CTest, so run the executable directly:

```sh
cmake --build build --parallel --target Nexium_Tests
build/bin/Nexium_Tests
```

### `verification-run`

Both commands must exit successfully:

```sh
build/bin/Nexium_Tests
build/bin/DinoGame --timeout 2
```

`DinoGame` needs a working graphical/OpenGL environment.

### `codegen`

JustReflectMe (JRM), not native C++ reflection, is the generator used by this repository.
CMake defines the always-built `CodeGenerator` target as `jrm ${CMAKE_SOURCE_DIR}`.
Generated `*.generated.h` files live beside their owning headers under `sources/` and
`tests/`; do not edit them manually.

Regenerate after changing a `CLASS()`/`ENUM_CLASS()` type or another JRM annotation, after
changing the JRM adapter/configuration, or when generated metadata is stale. For a forced
regeneration, remove `.jrm/cache.data` (`Remove-Item .jrm/cache.data` in PowerShell), then
run:

```sh
cmake --build build --parallel --target CodeGenerator
cmake --build build --parallel
```

### `lint-and-format`

CI uses clang-format 22 and clang-tidy 22. Use these project helpers instead of the raw
`clang-format` and `run-clang-tidy` commands in the skill, so file selection and diagnostic
handling match CI. Pass `--no-gitea` for local checks:

```sh
python3 .gitea/check_clang_format.py --base develop --no-gitea \
  --exclude dependencies/ --exclude docs/ --exclude cmake/ --exclude data/
python3 .gitea/check_clang_tidy.py --base develop --build-dir build --fail-on error --no-gitea \
  --exclude dependencies/ --exclude docs/ --exclude cmake/ --exclude data/
```

Apply formatting with:

```sh
python3 .gitea/check_clang_format.py --base develop --fix --no-gitea \
  --exclude dependencies/ --exclude docs/ --exclude cmake/ --exclude data/
```

The branch-based helpers compare committed changes with `develop`. For uncommitted task
changes or when that ref is unavailable, pass the exact changed C++ paths with `--files`
instead. Point `--build-dir` at the directory whose `compile_commands.json` matches the
active toolchain. Do not widen the excluded scope unless requested.

### `ci-generate`

- Workflows: `.gitea/workflows/code-quality.yml` (one PR-triggered `Build` job) and
  `.gitea/workflows/ci-cache-cleanup.yml` (deletes a closed PR's checkouts and build
  directories; see the **Caches** section of `ci-cd.adoc`).
- Project values: `.gitea/ci-config.sh`; shared runner logic lives in the `scripts`
  submodule under `scripts/ci/gitea/` (a separate repository: change it there, then bump).
- Validate helper changes with `python3 -m unittest discover -s .gitea/tests -v` and
  `python3 -m unittest discover -s scripts/ci/gitea/tests -v`.
- Docs to keep in step: `docs/nexium/modules/build/pages/ci-cd.adoc` (step table) and the
  **Platform status** section of `docs/nexium/modules/ROOT/pages/installation.adoc`.

### `valgrind`

Linux-only; requires a Debug build and the repository-root `valgrind.supp`. Run the unit
tests through the CI-aligned wrapper (GoogleTest arguments go after `--`):

```sh
cmake --build build --parallel --target Nexium_Tests
python3 .gitea/check_valgrind.py --executable build/bin/Nexium_Tests \
  --suppressions valgrind.supp --no-gitea --verbose
```

CI also checks the game in a headless Xvfb environment:

```sh
python3 .gitea/run_game_valgrind.py \
  --executable build/bin/DinoGame --timeout 5 \
  --suppressions valgrind.supp \
  --window-cache data/cache/RootWindow.json \
  --environment NEXIUM_HEADLESS_GL=1 --no-gitea
```

### `benchmark` and `ecs-benchmarks`

The only Google Benchmark executable is the ECS suite: source
`benchmarks/ECS/ECSBenchmarks.cpp`, target `Nexium_ECS_Benchmarks`. Build it in Release:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXIUM_DISABLE_BENCHMARKS=OFF
cmake --build build --parallel --target Nexium_ECS_Benchmarks
build/bin/Nexium_ECS_Benchmarks --benchmark_list_tests
```

Run the complete executable before concluding that an ECS performance change is safe.
Benchmark-only components are deliberately not JRM-reflected; run `codegen` first only
when an annotated engine header used by the benchmark changed.

### `code-coverage`

Code coverage uses GCC, gcov, and gcovr 8.6 or newer in a dedicated Debug build. Configure
and generate the report with:

```sh
cmake -S . -B build/coverage -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DNEXIUM_DISABLE_TESTS=OFF \
  -DNEXIUM_DISABLE_BENCHMARKS=ON \
  -DNEXIUM_ENABLE_CODE_COVERAGE=ON
cmake --build build/coverage --parallel --target Nexium_Coverage
```

`Nexium_Coverage` clears stale runtime counters, runs the complete `Nexium_Tests` suite,
and writes a self-contained HTML report, JSON summary, and text summary under
`build/coverage/coverage-report/`. Coverage includes project files under `sources/` and
excludes JRM-generated files.

### `docs-generation`

- Page sources: `docs/nexium/modules/`; navigation: `docs/nexium/modules/ROOT/nav.adoc`.
- Component descriptor: `docs/nexium/antora.yml`; playbook: `docs/antora-playbook.yml`.
- Generated output, never a source: `docs/html/`.
- The site build needs Node.js/npm and may download the Antora CLI or UI bundle.

## Conventions

- Target standard: **C++26** (`-std=c++2c` on GCC/Clang). Support is still partial across compilers — verify a given
  feature is actually available on the toolchain/compiler version in use before relying on it, rather than assuming full
  C++26 conformance.
- MSVC in particular lags GCC/Clang on C++26 feature coverage — check before using newer standard features in code that
  must build on MSVC.
- Do **not** confuse native C++26 reflection (`std::meta`, P2996) with this project's own **JustReflectMe (JRM)**
  system — they are unrelated. JRM is the reflection mechanism actually used in this codebase (see the JRM section
  above); native reflection is not currently in use here.
- Prefer modern standard-library facilities over hand-rolled equivalents when available on the target compilers, but
  check availability first — don't assume a C++23/26 feature compiles everywhere this project builds.
- **Reflection (JustReflectMe / JRM)**: mark types with `CLASS()` / `ENUM_CLASS()`
  macros before the relevant keyword. Full details live in
  `dependencies/JustReflectMe/sources/JustReflectMe/Adapter.h` — read that before generating or modifying reflected
  types.
  Regeneration is covered by `codegen` above.
- **Strings**: use `Core::StringAtom` + the `_atom` literal for interned/ static strings — don't use raw `std::string`/
  `const char*` for these.
- **Smart pointers**: use `Core::IntrusivePtr` / `Core::WeakPtr`, not
  `std::shared_ptr`/`std::weak_ptr`.
- **`dependencies/` folder**: these are separate real repos, not engine code. Generally out of scope for engine-side
  changes; exceptions are
  `Utils` and `JustReflectMe`, where cross-cutting fixes may be relevant.
- **Testing**: TDD-leaning — add at least minimal tests alongside new implementation, not after. Tests live in `tests/`.
- Prefer `std::array` over C arrays (mid-migration — match existing style in the file you're editing).
- **Commit messages**: never add a `Co-authored-by: ...` line, including for AI tools — CI rejects it. Check a branch
  with `python3 .gitea/check_commit_messages.py --base develop`.
- clang-tidy must pass; don't introduce new suppressions without reason.
- New ECS components: use the self-registration macro, don't hand-wire into a central list.
- Try don't use C-style arrays

## Verification

Before calling a change done, run the `build` skill, then the `verification-run` skill. "Looks correct" is not enough.
