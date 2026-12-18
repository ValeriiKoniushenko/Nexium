# AGENTS.md

## Project

Nexium - a personal C++ game engine. Currently focused on 2D scene rendering, an ECS architecture, and an ImGui-based
editor. Before, it had implementation and ready to use components for 3D world and env. But now, the focus on the 2D
to simplify development based on the size of a team.

## Architecture

- **Rendering**: OpenGL. GLSL infinite grid shaders (LOD, AA, axis highlighting) for both orthographic and perspective
  cameras.
- **ECS**: components self-register via linker sections (no manual registry list — new components just need the
  macro/section attribute).
- **Editor**: ImGui, docking layout, tree views, property panels. Object picking via ray casting, works for both camera
  projections.
- **Assets**: texture atlases, image loading via stb.

## Build

- CMake 3.30 or newer, cross-platform (Linux, Windows): MSVC / GCC / Clang.
- MSVC debug info: use `/Z7`, not `/Zi` — required for ccache compatibility.
- CI runs on self-hosted Gitea (gitea.vakon.dev) via act_runner:
  clang-format, clang-tidy, build (GCC+Clang), unit tests, valgrind.

## Project Workflows

The skills in `.agents/skills/<name>/SKILL.md` are shared and repository-independent: they
hold the general procedure and rules. The sections below match the skill names and hold only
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

The all-target build runs `CodeGenerator` and builds `TemplateGame`, plus `Nexium_Tests` and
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
build/bin/TemplateGame --timeout 5
```

`TemplateGame` needs a working graphical/OpenGL environment.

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
  --executable build/bin/TemplateGame --timeout 5 \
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
  `sources/JustReflectMe/Adapter.h` — read that before generating or modifying reflected types.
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

## Verification

Before calling a change done, run the `build` skill, then the `verification-run` skill. "Looks correct" is not enough.
