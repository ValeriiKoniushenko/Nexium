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

#include "VerticalLayout.h"

namespace NX::Gui
{
    /// A `VerticalLayout` under a collapsing header. Rows are its ordinary children, and they are
    /// drawn only while the section is open. An editor window uses it like any other layout:
    /// @code{cpp}
    /// // A member of the window. It starts open; pass ImGuiTreeNodeFlags_None to start closed.
    /// Gui::CollapsingSection _lighting{ "Lighting"_atom };
    ///
    /// // onOpen(): add the rows.
    /// _strength = _lighting.addChildComponent<Gui::LabelRow<Gui::FloatInput>>("Strength", 120.f);
    ///
    /// // onDraw(): draw the header and, while it is open, the rows.
    /// _lighting.tick(delta);
    ///
    /// // onClose(): remove the rows. The section stays open or closed, as the user left it.
    /// _lighting.removeAllChildren();
    /// @endcode
    ///
    /// Why not `ImGui::CollapsingHeader()`? It draws only the header and returns whether it is
    /// open, so every window has to keep a title, a layout and an `if` in step by hand:
    /// @code{cpp}
    /// if (ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen))
    /// {
    ///     _lightingLayout.tick(delta);
    /// }
    /// @endcode
    /// Such a header is not a widget either, so it can't be a row of a layout. A section can: it
    /// nests in layouts and other sections, and `getHeight()` includes its header.
    ///
    /// For content without widgets, such as a table drawn with ImGui calls, a section has nothing
    /// to add. Use `Gui::CollapsingHeader()` there: ImGui's header with the editor's gap above it.
    ///
    /// @note ImGui remembers by the title whether a section is open. Two sections with the same
    /// title directly in one window or layout need different ids. Add them after "##", which isn't
    /// shown: "Lighting##second".
    CLASS();
    class CollapsingSection : public VerticalLayout
    {
        ECS_DECL_NO_CNSTR(CollapsingSection, NX::Gui::VerticalLayout);

    public:
        explicit CollapsingSection(const StringAtom& title = ""_atom,
                                   ImGuiTreeNodeFlags headerFlags = ImGuiTreeNodeFlags_DefaultOpen);

        [[nodiscard]] const StringAtom& getTitle() const noexcept { return _title; }

        /// Whether the last draw showed the rows; before the first one, the default state.
        [[nodiscard]] bool isOpen() const noexcept { return _isOpen; }

        /// The header and, while open, the rows. `setHeight()` sets the height of the rows alone.
        [[nodiscard]] float getHeight() const override;

    protected:
        void onDraw() override;

    protected:
        FIELD();
        StringAtom _title;

        FIELD();
        int _headerFlags = ImGuiTreeNodeFlags_DefaultOpen;

    private:
        bool _isOpen = true;
        bool _isDrawingRows = false;
    };
} // namespace NX::Gui

#include "CollapsingSection.generated.h" // added by the code generator. Better don't move it.
