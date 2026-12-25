// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Rectangle.h"

#include "Core/Assert.h"
#include "NxSubsystems/Graphics/Debug/Line.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"

using namespace Core;

namespace
{
    [[nodiscard]] NX::BaseGraphicsData GetDefaultGraphicsData(float defSize)
    {
        std::vector<NX::BaseGraphicsData::ModifierParam> modifiers = {
            {
                .value = RawBackend::GL::ModifiedValue::CullFace,
                .enable = false,
            },
        };

        const float w = defSize;
        const float h = defSize;

        int time = ::clock();

        if (time >= 1000)
        {
        }

        const std::vector<float> vert = {
            0, h, 0, // 0  top-left         | (0 , 64) * (0, 1)
            0, 0, 0, // 1  bottom-left      | (0 , 0 ) * (0, 0)
            w, 0, 0, // 2  bottom-right     | (64, 0 ) * (1, 0)
            w, h, 0, // 3  top-right        | (64, 64) * (1, 1)
        };

        const std::vector<GLuint> ind = {
            0, 1, 2, // triangle 1
            2, 3, 0, // triangle 2
        };

        NX::BaseGraphicsData data;
        data.generate();

        auto* shader = NX::GetShaderManager().getShaderProgram("2d_rect"_atom);
        if (!Verify(shader))
        {
            gGlobalLog.criticalLog("Can't get shader program '2d_rect'.");
            return {};
        }
        data.setShader(shader);

        data.setDrawModifiers(std::move(modifiers));

        data.setVertexBuffer(vert);
        data.setIndexBuffer(ind);
        shader->callSetEvent(NX::ShaderProgram::Event::OnSetIndexAndVertexBuffer);

        return data;
    }

} // namespace

namespace NX::SceneObj
{

    ECS_IMPL(Rectangle);

    FSize2 Rectangle::getDrawRectSize() const noexcept
    {
        return FSize2(GetDefaultDrawRectSize() * glm::vec2(_scale));
    }

    std::array<glm::vec3, 4> Rectangle::getWorldCorners()
    {
        constexpr float size = GetDefaultDrawRectSize();
        constexpr std::array<glm::vec3, 4> localCorners = {
            glm::vec3(0.0f, 0.0f, 0.0f), // bottom-left (pivot of the unit quad)
            glm::vec3(size, 0.0f, 0.0f), // bottom-right
            glm::vec3(size, size, 0.0f), // top-right
            glm::vec3(0.0f, size, 0.0f), // top-left
        };

        // Only a dirty root knows its parent chain is clean; a dirty child is recalculated by
        // its parent. Without a parent, recalculate against the identity like onDraw does.
        if (!getParent())
        {
            tryToRecalculateMatrices();
        }

        const auto& model = getModelMatrix();
        std::array<glm::vec3, 4> worldCorners{};
        for (std::size_t i = 0; i < worldCorners.size(); ++i)
        {
            worldCorners[i] = glm::vec3(model * glm::vec4(localCorners[i], 1.f));
        }
        return worldCorners;
    }

    Core::FRect Rectangle::getBounds() const
    {
        constexpr float size = GetDefaultDrawRectSize();
        return { 0.f, 0.f, size, size };
    }

    void Rectangle::tryDrawOutline(BaseCamera& camera)
    {
        if (!shouldDrawOutline())
        {
            return;
        }

        auto* shader = GetShaderManager().getShaderProgram("line"_atom);

        if (!shader) [[unlikely]]
        {
            LOG_ASSERT_CRITICAL_ONCE("Can't get shader program 'line'.");
            return;
        }

        // Same geometry the shader draws: the unit quad through the model matrix, so origin,
        // scale pivot and parent transforms are all respected.
        const auto worldCorners = getWorldCorners();

        Debug::Line::Draw(shader, camera.getMatrix(), worldCorners[0], worldCorners[1], 2.f);
        Debug::Line::Draw(shader, camera.getMatrix(), worldCorners[1], worldCorners[2], 2.f);
        Debug::Line::Draw(shader, camera.getMatrix(), worldCorners[2], worldCorners[3], 2.f);
        Debug::Line::Draw(shader, camera.getMatrix(), worldCorners[3], worldCorners[0], 2.f);
    }

    void Rectangle::onDraw(BaseCamera& camera)
    {
        static BaseGraphicsData gcd = GetDefaultGraphicsData(GetDefaultDrawRectSize());

        // Content may reference assets that no longer exist; the render loop must survive it.
        auto* atlasPtr = GetAssetsManager()->findAtlas(_atlasName);
        if (!atlasPtr) [[unlikely]]
        {
            LOG_CRITICAL_ONCE(("Atlas '{}' isn't generated. '{}' won't be drawn."_f
                               << _atlasName << getComponentName())
                                  .c_str());
            return;
        }
        auto& atlas = *atlasPtr;
        auto* shader = GetShaderManager().getShaderProgram("2d_rect"_atom);
        if (!shader) [[unlikely]]
        {
            AssertOnce(false);
            LOG_CRITICAL_ONCE("Can't get shader program '2d_rect'.");
            return;
        }

        // tag::rectangle_bind_shader[]
        shader->use();
        shader->setUniform("uTexture"_atom, 0);
        shader->setUniform("uProjAndView"_atom, camera.getMatrix());

        atlas.bind();
        // end::rectangle_bind_shader[]

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glm::vec2 textureOffset{ 0.f, 0.f };
        glm::vec2 textureSize{ 1.f, 1.f };
        if (!_textureNameInAtlas.isEmpty())
        {
            if (const auto* rect = atlas.findRect(_textureNameInAtlas)) [[likely]]
            {
                textureOffset = rect->getLeftTop();
                textureSize = rect->getRightBottom() - textureOffset;
            }
            else
            {
                // Keep the sprite visible (whole atlas) so it can be found and fixed in the
                // editor instead of taking the application down.
                LOG_CRITICAL_ONCE(("Texture '{}' isn't in atlas '{}'. '{}' is drawn with the "
                                   "whole atlas."_f
                                   << _textureNameInAtlas << _atlasName << getComponentName())
                                      .c_str());
            }
        }

        auto modelMatrix = getModelMatrix();

        // // Converting Left-Bottom origin -> Left-Top origin
        // modelMatrix[3][1] -= GetDefaultDrawRectSize();

        // tag::rectangle_draw_uniforms[]
        shader->setUniform("uUVOffset"_atom, textureOffset + textureSize * _textureUVOffset);
        shader->setUniform("uUVSize"_atom, textureSize * _textureUVSize);
        shader->setUniform("uModel"_atom, modelMatrix);
        shader->setUniform("uAlphaBlendingEnabled"_atom, static_cast<GLint>(_blendingEnabled));

        glBlendFunc(_blendingEnabled ? GL_SRC_ALPHA : GL_ONE,
                    _blendingEnabled ? GL_ONE_MINUS_SRC_ALPHA : GL_ZERO);
        gcd.directDraw();
        // end::rectangle_draw_uniforms[]

        tryDrawOutline(camera);
    }

    nlohmann::json Rectangle::getTypeSpecificSceneDataAsJson() const
    {
        auto out = SceneObject::getTypeSpecificSceneDataAsJson();

        out["_textureNameInAtlas"] = _textureNameInAtlas;
        out["_atlasName"] = _atlasName;
        out["_blendingEnabled"] = _blendingEnabled;
        return out;
    }

    void Rectangle::applyTypeSpecificSceneData(const nlohmann::json& data)
    {
        SceneObject::applyTypeSpecificSceneData(data);

        if (data.contains("_textureNameInAtlas"))
        {
            _textureNameInAtlas
                = StringAtom::Intern(data.at("_textureNameInAtlas").get<StringAtom>());
        }

        if (data.contains("_atlasName"))
        {
            _atlasName = StringAtom::Intern(data.at("_atlasName").get<StringAtom>());
        }

        _blendingEnabled = data.value("_blendingEnabled", _blendingEnabled);
    }

    void Rectangle::setTexture(const StringAtom& value)
    {
        _textureNameInAtlas = value;
        resetTextureUV();
    }

    void Rectangle::setTextureUV(glm::vec2 offset, glm::vec2 size)
    {
        _textureUVOffset = offset;
        _textureUVSize = size;
    }

    void Rectangle::resetTextureUV() noexcept
    {
        _textureUVOffset = { 0.f, 0.f };
        _textureUVSize = { 1.f, 1.f };
    }

} // namespace NX::SceneObj
