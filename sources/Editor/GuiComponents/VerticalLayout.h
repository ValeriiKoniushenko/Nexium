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

#include "Layout.h"

namespace NX::Gui
{
    CLASS();
    class VerticalLayout : public Layout
    {
        ECS_DECL_NO_CNSTR(VerticalLayout, NX::Gui::Layout);

    public:
        explicit VerticalLayout(const StringAtom& name = "");

        [[nodiscard]] float getWidth() const override;

        [[nodiscard]] float getHeight() const override;

        /// It will work only while Top/Bottom/Center for vert. align
        void setSpacing(float value);

        void resetSpacing();

        [[nodiscard]] float getSpacing() const;

    protected:
        void onAddChild(BaseComponent* newChild) override;

        void recalcFlexChildren();

        void onTick(float delta) override;

        void onDraw() override;

        void onInitialize() override;

        void prepareAlignSpaceBetween();

        void prepareAlignTop();

        void prepareAlignBottom();

        void prepareAlignCenter();

        void directDraw();

        void calcXOffsets();

    private:
        void recalcFlexWidthChildren();
        void recalcFlexHeightChildren();

        /// The gap that spreads the visible children over the height inside the paddings, or
        /// nothing when there are fewer than two of them.
        [[nodiscard]] std::optional<float> calcSpaceBetweenGap() const;

    protected:
        std::vector<float> _xOffsets;

        FIELD();
        std::optional<float> _spacing;
    };
} // namespace NX::Gui

#include "VerticalLayout.generated.h" // added by the code generator. Better don't move it.
