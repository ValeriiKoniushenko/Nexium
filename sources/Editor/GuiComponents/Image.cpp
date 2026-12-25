// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Image.h"

#include "NxFundamental/TextureAtlas/TextureAtlas.h"

#include <algorithm>

namespace NX::Gui
{
    ECS_IMPL(Image);

    void Image::setTexture(ImTextureID texture, glm::vec2 uvTopLeft,
                           glm::vec2 uvBottomRight) noexcept
    {
        _texture = texture;
        _uvTopLeft = uvTopLeft;
        _uvBottomRight = uvBottomRight;
    }

    void Image::setAtlasTexture(const NX::TextureAtlas& atlas, const StringAtom& name,
                                glm::vec2 uvOffset, glm::vec2 uvSize)
    {
        glm::vec2 regionOffset{ 0.f, 0.f };
        glm::vec2 regionSize{ 1.f, 1.f };
        if (const auto* rect = atlas.findRect(name))
        {
            regionOffset = rect->getLeftTop();
            regionSize = rect->getRightBottom() - rect->getLeftTop();
        }

        const auto start = regionOffset + regionSize * uvOffset;
        const auto end = start + regionSize * uvSize;
        // V grows upwards in an atlas and downwards in ImGui.
        setTexture(atlas.getTexture().getTextureId(), { start.x, end.y }, { end.x, start.y });
    }

    void Image::resetTexture() noexcept
    {
        _texture = 0;
    }

    void Image::setSize(glm::vec2 size) noexcept
    {
        _size = glm::max(size, glm::vec2(0.f));
    }

    glm::vec2 Image::getRealSize() const
    {
        return _size;
    }

    void Image::setWidth(float newWidth)
    {
        setSize({ newWidth, _size.y });
    }

    void Image::setHeight(float newHeight)
    {
        setSize({ _size.x, newHeight });
    }

    glm::vec2 Image::FitSize(glm::vec2 region, glm::vec2 proportions) noexcept
    {
        if (proportions.x <= 0.f || proportions.y <= 0.f)
        {
            return glm::vec2(0.f);
        }

        const auto scale = region / proportions;
        return proportions * std::max(0.f, std::min(scale.x, scale.y));
    }

    void Image::onDraw()
    {
        if (hasTexture())
        {
            ImGui::Image(_texture, _size, _uvTopLeft, _uvBottomRight);
        }
        else
        {
            ImGui::Dummy(_size);
        }
    }

    void Image::onInitialize()
    {
        Widget::onInitialize();
        if (_name.isEmpty())
        {
            setComponentName("Image"_atom);
        }
    }
} // namespace NX::Gui
