// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor

#pragma once

#include <cstdint>

namespace NX::Gui
{
    class PropertyChoices;
    class PropertyCustomizations;
    class PropertyEditors;
} // namespace NX::Gui

namespace NX
{
    /// Where the edited component lives. The same edit is stored differently: an asset keeps its
    /// fields, an object placed in a scene keeps only its scene data.
    enum class PanelKind : std::uint8_t
    {
        /// A component of a `.nx` asset. Also used for the world, where nothing differs.
        Asset,
        /// An object of the current scene.
        SceneObject,
    };

    /// Registers how the engine's classes look in property grids: section titles, computed and
    /// custom rows, asset choice lists ("Atlas", "AtlasFrame", "Scene", "RectangleAnimation") and
    /// editors for engine value types.
    void RegisterEditorPropertyCustomizations(Gui::PropertyCustomizations& customizations,
                                              Gui::PropertyChoices& choices,
                                              Gui::PropertyEditors& editors, PanelKind kind);

    /// The registered customizations for one kind of panel. The first call fills the global
    /// registries, so every window that hosts a PropertyGrid must call it before drawing one.
    [[nodiscard]] const Gui::PropertyCustomizations& GetEditorPropertyCustomizations(
        PanelKind kind);
} // namespace NX
