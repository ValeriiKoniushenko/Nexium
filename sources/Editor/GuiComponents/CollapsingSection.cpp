// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "CollapsingSection.h"

#include "Misc.h"

namespace NX::Gui
{
    ECS_IMPL(CollapsingSection);

    CollapsingSection::CollapsingSection(const StringAtom& title, ImGuiTreeNodeFlags headerFlags)
        : VerticalLayout(componentType, title.isEmpty() ? "CollapsingSection"_atom : title),
          _title(title),
          _headerFlags(headerFlags),
          _isOpen((headerFlags & ImGuiTreeNodeFlags_DefaultOpen) != 0)
    {
        // The defaults of a VerticalLayout, which only its public constructor sets.
        setFlex(Flex::FlexWidth);
        setVerticalAlign(Align::Top);
        setHorizontalAlign(Align::Center);
    }

    float CollapsingSection::getHeight() const
    {
        const float rowsHeight = VerticalLayout::getHeight();
        if (_isDrawingRows)
        {
            // The layout asks for the height it places the rows in.
            return rowsHeight;
        }

        // Gui::CollapsingHeader puts an empty item, one gap high, above the header.
        const float spacing = style().ItemSpacing.y;
        const float headerHeight = spacing + spacing + ImGui::GetFrameHeight();
        return _isOpen && rowsHeight > 0.f ? headerHeight + spacing + rowsHeight : headerHeight;
    }

    void CollapsingSection::onDraw()
    {
        // Widget has pushed the id of this object. Without it the header's id is its title, so a
        // section that is created again stays as the user left it.
        ImGui::PopID();
        _isOpen = CollapsingHeader(_title.c_str(), _headerFlags);
        ImGui::PushID(_id);

        if (_isOpen && VerticalLayout::getHeight() > 0.f)
        {
            _isDrawingRows = true;
            VerticalLayout::onDraw();
            _isDrawingRows = false;
        }
    }
} // namespace NX::Gui
