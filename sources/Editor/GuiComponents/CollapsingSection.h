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
    /// A `VerticalLayout` under a collapsing header: the widget form of
    /// `if (Gui::CollapsingHeader(title, flags)) { layout.tick(delta); }`.
    /// Rows are its ordinary children, and they are drawn only while the section is open.
    /// Two sections with the same title in one place need an id suffix: "Global##second".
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
