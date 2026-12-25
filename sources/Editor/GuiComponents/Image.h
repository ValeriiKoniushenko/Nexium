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

#include "Widget.h"

namespace NX
{
    class TextureAtlas;
}

namespace NX::Gui
{
    CLASS();
    class Image : public Widget
    {
        ECS_DECL(Image, NX::Gui::Widget);

    public:
        /// Shows a texture or a part of it, from `uvTopLeft` to `uvBottomRight`. The caller keeps
        /// the texture loaded until the frame is rendered.
        void setTexture(ImTextureID texture, glm::vec2 uvTopLeft = glm::vec2(0.f),
                        glm::vec2 uvBottomRight = glm::vec2(1.f)) noexcept;

        /// Shows a texture of the atlas the way SceneObj::Rectangle draws it: the UVs choose a part
        /// of that texture, and an unknown name shows the whole atlas.
        void setAtlasTexture(const NX::TextureAtlas& atlas, const StringAtom& name,
                             glm::vec2 uvOffset = glm::vec2(0.f),
                             glm::vec2 uvSize = glm::vec2(1.f));

        /// Without a texture, the image is an empty space of its size.
        void resetTexture() noexcept;

        [[nodiscard]] bool hasTexture() const noexcept { return _texture != 0; }

        void setSize(glm::vec2 size) noexcept;

        [[nodiscard]] glm::vec2 getRealSize() const;

        [[nodiscard]] float getWidth() const override { return getRealSize().x; }
        [[nodiscard]] float getHeight() const override { return getRealSize().y; }

        void setWidth(float newWidth) override;

        void setHeight(float newHeight) override;

        /// The biggest size with these proportions that fits into the region.
        [[nodiscard]] static glm::vec2 FitSize(glm::vec2 region, glm::vec2 proportions) noexcept;

    protected:
        void onDraw() override;

        void onInitialize() override;

    protected:
        FIELD();
        glm::vec2 _size = glm::vec2(50.f);

        ImTextureID _texture = 0;
        glm::vec2 _uvTopLeft = glm::vec2(0.f);
        glm::vec2 _uvBottomRight = glm::vec2(1.f);
    };
} // namespace NX::Gui

#include "Image.generated.h" // added by the code generator. Better don't move it.
