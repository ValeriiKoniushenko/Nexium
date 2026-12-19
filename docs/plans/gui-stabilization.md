# Editor GUI stabilization plan

Goal: editor windows build their UI from `NX::Gui` components (`sources/Editor/GuiComponents/`)
instead of raw ImGui calls, and every component is covered by tests.

Written 2026-12-18 on branch `ui-stabilizing`, checked against commit `d838307d`. Line numbers
drift, so search for the named function if one is off. Tick the boxes as work lands.

**Status:** Stage 0 is done, and so are items 3 to 7 of Stage 1 (2026-12-19). Next: item 8, or the
`Menu` component of Stage 2, which replaces the most raw calls.

## Before you start

- Read `AGENTS.md` first. Its rules win over this file (TDD, commit messages, build, verification).
- Work in small steps: one window or one component per PR. The team is one or two people working
  after hours, so a finished small step is worth more than a half-done large one.
- Do not change how a window looks or behaves while migrating it, unless the item says so. Report
  other bugs you find instead of fixing them silently.

### Decisions

- **Do not use the branch `property-grid-recovered`, nor the stash made on top of it** ("WIP on
  editor-window-reflection: b0d1af3b"). The user rejected that work on 2026-12-18: it was generated
  without their control. Do not merge it, copy from it, or use it as a reference. Property panels
  stay written by hand, as `AGENTS.md` says.
- **Open, ask the user:** is `origin/feature/animation-editor-redesign` still wanted? It redesigns
  the window in Stage 1 item 1 (2 commits, far behind). Decide before migrating that window; the
  other items do not depend on it.

## Done: Stage 0, base components

Fixed with tests: `VerticalLayout` (height, spacing and alignment maths), `NumInput` (precision,
every number type), `TextInput::setReadOnly(false)`, `ToggleButton` with a custom colour, empty
`List`/`Combo` selection, `Label` truncation of UTF-8, `ImageButton` ids, and `BaseModalPopUp`
closing. Tests are in `tests/Editor/`.

Known and left alone on purpose:

- A window-filling `VerticalLayout` (root with `Flex::FlexHeight`) leaves the cursor at its top, not
  below it. The three search pop-ups no longer depend on this: `SearchPopUpLayoutTests` passes with
  and without a fix.
- `Spacer` and `Separator` report more height than ImGui gives them (one `ItemSpacing.y` and 1 px),
  so a `VerticalLayout` that contains them ends a few pixels too low.
- `VerticalLayout` with `Align::SpaceBetween` overlaps its children when they do not fit.

## How NX::Gui works, and what to watch for

- Widgets are **retained**: create them in `onOpen()`, `tick()` the root layout in `onDraw()`, and
  clear them in `onClose()`. Raw ImGui loops create items every frame, so a row in a dynamic list
  needs its own widget. `SceneTabs` shows a workaround: one shared button, ticked once per row.
- Create children with `addChildComponent<T>()`. `attachChild()` **clones** the widget, so a pointer
  to the original does not point at what is drawn.
- Text is measured when it is set. `setText()`, `initialize()` and similar need an ImGui context, so
  do not call them from constructors of objects created before the editor starts.
- `onX->subscribeAndGetID(...)` must be kept: `_subscriptionPool << widget->onClick->...`.
- `Separator` and `CheckBox` assert when they are resized. Do not give them a flex.
- Windows derived from `BaseEWC` register themselves. Open one with
  `GetEditor()->tryToOpenWindow<T>()`.

Testing:

- `tests/Editor/ImGuiFrameFixture.h` gives a headless ImGui frame, without OpenGL.
- `ButtonTests.cpp` and `InputTests.cpp` show simulated clicks, drags, typing, and reading the text
  that was drawn.
- `EditorWindowFixture.h` is the same for whole windows, and fails on wrong ImGui usage.
  `RenamePopUpWindowTests.cpp` uses it to drive a pop-up with the keyboard and the mouse.
- Test files are found by a glob: re-run the CMake configure step after adding or removing one.
- Use `MakeTemporaryDirectory()` for files and `TakeLogs(text)` for log messages. Fixed folder names
  clash when two test processes run, and other tests make GLFW log errors.

## Measuring progress

Raw `ImGui::` calls in the windows, counted with
`grep -rhoE "\bImGui::[A-Za-z]+" sources/Editor/Windows --include="*.cpp" | wc -l`:

| When | Calls |
|---|---|
| Start (2026-12-18) | 563 |
| After `RenamePopUpWindow` | 556 |
| After moving the pop-up keys to `BaseModalPopUp` | 548 |
| Before Stage 1 items 3, 4, 6, 7 (two calls came with bug fixes) | 550 |
| After Stage 1 items 3, 4, 6, 7 | 527 |

A CI check on this number was proposed, and the user decided to skip it (2026-12-18).

These stay raw, because they are framework or canvas code: `BaseWindow`, `RootDockWindow`,
`GameViewport`, and outside `Windows/` also `GameEditor` and `SceneGizmo`.

## Stage 1: use the components that already exist

Paths are relative to `sources/Editor/Windows/`.

- [ ] **1. `ECSAdapters/Animation/FrameByFrameAnimationEditor.cpp`** (64 raw calls, the most).
      Derive from `BaseModalPopUp`. Use `LabelRow` with `TextInput`, `IntInput`, `FloatInput` and
      `CheckBox`; `ComboView` for the three combos; `Button` for the fixed buttons; `Gui::CollapsingHeader` for the three headers. Drop the `char` buffers and
      `CopyToBuffer`. It stores a raw `FrameByFrameAnimator*`: as a window it can outlive the
      animator, so hold it weakly. The per-frame list waits for Stage 3.
- [ ] **2. `Scenes/ScenePropertiesWindow.cpp`**: `LabelRow`, `SearchableComboBox` (with a `<None>`
      entry), `CheckBox`, `Button`. The scene name must be renamed only when editing ends, so it
      waits for `TextInput::onCommit`. The tooltips wait for `Widget::setTooltip`. Keep
      `ScenePropertiesWindowTests.cpp` green.
- [x] **3. `Scenes/SceneTreeWindow.cpp`**: the top bar is a `HorizontalLayout` with two `Button`s.
      Subscriptions that must survive closing the window are in `_permanentSubscriptions`.
- [x] **4. `AssetsExplorer/AssetsManagerWindow.cpp`**: "Create Blueprint" is a `Button` in
      `_treeHeader`, whose paddings replace the `Dummy` calls. The `Dummy` below the tree stays until
      `TreeView`.
- [x] **5. `AssetsExplorer/RenamePopUpWindow.cpp`**: derives from `BaseModalPopUp` and shows the
      error in a `Label`. Use it as the example for the other pop-ups:
      - Ask `isConfirmedByKey()` and `isCancelledByKey()` after the layout is ticked. Never check
        Enter or Escape directly: Enter also presses the focused button.
      - Keep the error label in the layout all the time. A pop-up gets its height when it opens, so
        a text added later is cut off.
- [x] **6. `ModalPopUp`, `ModalECSSearchPopUp`, `ModalAssetsSearchPopUp`, `ModalCreateBlueprint`,
      `SceneDeleteConfirmation`**: no raw `Dummy` or `Separator` is left. The one in the three search
      pop-ups did nothing and was removed.
- [x] **7. `ShaderManager.cpp`, `createGui()`**: the 8 rows are `LabelRow`s. `addPathRow()` adds the
      "Edit" button of the `.vert` and `.frag` rows.
- [ ] **8. `WorldSettings.cpp`, `onOpen()`**: turn the 6 hand-built lighting rows into `LabelRow`.
- [ ] **9. `ObjectPropertiesWindow.cpp`, `createGui()`** (no raw ImGui, so the lowest priority): 36
      rows are built with `attachChild()` and then found again with
      `getLastChildAs<HLayout>()->getLastChildAs<T>()`. `addChildComponent<LabelRow<T>>()` gives the
      pointer directly.

## Stage 2 and 3: build a component, then use it

Do each pair together: write the component with tests, then migrate its users in the same or the
next PR. A component without a user is not finished. The order is by value.

- [ ] **`Menu` / `ContextMenu` / `MenuBar`** (42 `MenuItem` calls)
      - Needs: icon, label, shortcut text, enabled state, action, separators, submenus.
      - Use in: `EditorMenuBarWindow`, `NxEditorBaseEditor`, `TextEditor`, `AssetsManagerWindow`,
        `ThumbnailFile`, `SceneTreeWindow`, `NxECSBasedEditor`.
- [ ] **`DialogPopUp`**, on top of `BaseModalPopUp`
      - Needs: OK/Cancel footer, an error line, initial focus. Enter and Escape are already in
        `BaseModalPopUp`.
      - Use in: `ModalPopUp`, `SceneDeleteConfirmation`, `RenamePopUpWindow`, the animation editor,
        `ModalCreateBlueprint`, both search pop-ups.
- [ ] **`TreeView`**
      - Needs: selection, reveal an item, a button before the row (the eye in the scene tree), a
        context menu, and deleting or duplicating only after the tree is drawn.
      - Use in: `SceneTreeWindow`, `NxECSBasedEditor`, the asset folder tree, `EditorSettings`.
- [ ] **`Panel` / `SplitPanel`**
      - Needs: a child region that always calls `EndChild()`, and can be resized.
      - Use in: `AssetsManagerWindow`, `NxEditorBaseEditor`, `EditorSettings`, `LogsWindow`, the
        animation frames.
- [ ] **`Widget::setTooltip`**, plus a tooltip with several lines
      - Use in: `ScenePropertiesWindow`, `ThumbnailFile`.
- [ ] **`Label` modes**: wrapped text, and muted, error and success colours
      - Use in: `ModalPopUp`, `RenamePopUpWindow`, `ShaderManager`, the animation editor.
- [ ] **`TextInput`: `onCommit`, `onCancel`, multiline**
      - Use in: `ScenePropertiesWindow` (scene name), `TextEditor`.
- [ ] **`Table`**: columns and a row provider
      - Use in: `ShaderManager` (two nearly identical tables).
- [ ] **`Image` and `ImageCanvas`** (zoom and pan)
      - Use in: `ImageViewer` and `NxTextureEditor`, which duplicate zoom and pan (take the
        `ImageViewer` behaviour), the animation preview, `ToastNotifications`.
- [ ] **`IconButton` and button styles** (flat, danger, success)
      - Use in: `SceneTreeWindow`, `SceneTabs`, `SceneDeleteConfirmation`.

Later, one user each:

- [ ] `LogView` with clipping: `LogsWindow`
- [ ] `TileGrid`: asset thumbnails. `Gui::ImageButton` has no users today; use it here or delete it.
- [ ] `TabBar`: `SceneTabs`

## Stage 4: extras

### Bugs in windows

Write the failing test first where the code can run headless.

- [x] **7.** Debug builds aborted when an unfinished pattern such as `[` was typed into a "Regex filter"
      field or the log filter. Fixed on 2026-12-19 in the Utils repository
      (https://gitea.vakon.dev/Vakon/Utils/pulls/6), covered here by `ListFilterTests`.
- [x] **6.** The Enter that chose "Delete" in a context menu also confirmed the dialog it opened, so
      the file was deleted without a question. Fixed on 2026-12-19: pop-ups ignore the keys in their
      first frame (`BaseModalPopUp::isWaitingForAnswer()`).
- [x] **5.** Enter on the focused Cancel button still confirmed: it deleted the file, added the
      component or object, or overwrote the blueprint. Enter on OK confirmed twice. Fixed on
      2026-12-19 in all pop-ups, with `PopUpKeyboardTests.cpp`.
- [x] **1.** Renaming with Enter ran the rename twice, and the second run logged an error.
- [x] **2.** `AssetsManagerWindow::drawExplorer()` returned without `EndChild()` when
      `BeginChild()` was false, e.g. in a window narrower than the folder tree. Fixed on 2026-12-19.
- [x] **3.** "VAO ID" showed the VBO id in `ObjectPropertiesWindow`. Fixed on 2026-12-19.
- [x] **4.** The second "Create a folder" did nothing, because `createFolderAutoName()` picked a taken
      name. Fixed on 2026-12-19. Tests for 2-4: `AssetsManagerWindowTests.cpp` and
      `ObjectPropertiesWindowTests.cpp`.
- [x] **8.** Pasting in the asset explorer (`pasteTo()`): with a taken name the copy landed next to the
      original, a folder spilled its contents into the target instead of being pasted as a folder,
      and a folder pasted into its own subfolder nested itself until the path was too long. Fixed on
      2026-12-19, with `PasteTests` in `AssetsManagerWindowTests.cpp`.

### Work done on every frame

- [ ] The asset explorer reads and sorts its folder every frame (`prepareExplorerEntries()`).
- [ ] `ModalECSSearchPopUp` and `ModalCreateBlueprint` rebuild and sort the full type list for every
      row, every frame.
- [ ] `LogsWindow` submits every log line, visible or not.
- [ ] `ObjectPropertiesWindow.cpp:1081` has a "super slow" TODO on the atlas lookup.

### Less boilerplate

- [ ] `LabelRow::bind(getter, setter)`, so a row does not need its own subscription and refresh code.
- [ ] One owner that clears a window's widgets and subscriptions. Today windows hold 91
      subscriptions and 74 `= nullptr` resets by hand.
- [ ] Shared style values: label widths (80 to 150 px) are redefined in about a dozen files, and
      button colours are hardcoded in `SceneTabs` and `SceneDeleteConfirmation`.

### Dead code to remove

- [ ] `AssetsManagerWindow::drawAssetsContextMenu()`: never called, duplicates the thumbnail menu.
- [ ] The loop with `int i = 123;` in `NxECSBasedEditor.cpp`, `onSave()`.

Not dead code: `GuiGenerator` and `createExtraGui()` in `WorldSettings.cpp` are the user's own
experiment, continued on their `editor-window-reflection` branch. Ask before touching it.

## When is a step done

1. The new tests failed before the change, for the expected reason, and pass after it.
2. The full test suite and the game run pass, as described in `AGENTS.md`.
3. The window was opened and used by hand, or the PR says that it was not.
4. The raw `ImGui::` count went down. Add the new number to the table above.
5. This file is updated: boxes ticked, and new findings added.
