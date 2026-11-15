// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::World

#pragma once

#include "Core/Size.h"
#include "NxWorld/Scene/SceneObjects/SceneObject.h"

#include <array>
#include <utility>

namespace NX
{
    class BaseGraphicsData;
}

namespace NX::SceneObj
{

    CLASS();
    class Rectangle : public SceneObject
    {
        ECS_DECL(Rectangle, NX::SceneObject);

    public:
        ~Rectangle() override = default;
        Rectangle(const Rectangle&) = default;
        Rectangle(Rectangle&&) noexcept = default;
        Rectangle& operator=(const Rectangle&) = default;
        Rectangle& operator=(Rectangle&&) noexcept = default;

        [[nodiscard]] Core::StringAtom getTextureName() const { return _textureNameInAtlas; }
        void setTexture(const Core::StringAtom& value);
        void setTextureUV(glm::vec2 offset, glm::vec2 size);
        void resetTextureUV() noexcept;
        [[nodiscard]] glm::vec2 getTextureUVOffset() const noexcept { return _textureUVOffset; }
        [[nodiscard]] glm::vec2 getTextureUVSize() const noexcept { return _textureUVSize; }

        [[nodiscard]] bool isBlendingEnabled() const noexcept { return _blendingEnabled; }
        void setBlendingEnabled(bool value) noexcept { _blendingEnabled = value; }

        [[nodiscard]] nlohmann::json getTypeSpecificSceneDataAsJson() const override;
        void applyTypeSpecificSceneData(const nlohmann::json& data) override;

        [[nodiscard]] constexpr static float GetDefaultDrawRectSize() noexcept { return 100.f; }
        [[nodiscard]] Core::FSize2 getDrawRectSize() const noexcept;

        /// World-space corners of the drawn quad (bottom-left, bottom-right, top-right,
        /// top-left), i.e. the unit rectangle transformed by the current model matrix.
        /// Recalculates the matrix when it is dirty.
        [[nodiscard]] std::array<glm::vec3, 4> getWorldCorners();

        [[nodiscard]] Core::StringAtom getAtlasName() const { return _atlasName; }
        void setAtlas(const Core::StringAtom& value) { _atlasName = value; }

        [[nodiscard]] Core::FRect getBounds() const override;

    protected:
        void tryDrawOutline(BaseCamera& camera);
        void onDraw(BaseCamera& camera) override;

    protected:
        // The texture is chosen among the textures of `_atlasName`.
        FIELD(R::Meta(DisplayName = "Texture", Setter = setTexture, Editor = AssetRef,
                      AssetType = AtlasFrame, DependsOn = _atlasName));
        Core::StringAtom _textureNameInAtlas = "red.png"_atom;

        FIELD(R::Meta(DisplayName = "Atlas", Setter = setAtlas, Editor = AssetRef,
                      AssetType = Atlas));
        Core::StringAtom _atlasName = "default"_atom;

        glm::vec2 _textureUVOffset{ 0.f, 0.f };
        glm::vec2 _textureUVSize{ 1.f, 1.f };

        FIELD(R::Meta(DisplayName = "Blending", Category = Rendering, Setter = setBlendingEnabled));
        bool _blendingEnabled = true;
    };

} // namespace NX::SceneObj

#include "Rectangle.generated.h"
