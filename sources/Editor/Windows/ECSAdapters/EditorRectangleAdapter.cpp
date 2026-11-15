// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorRectangleAdapter.h"

#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimation.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

using namespace NX;

namespace
{
    [[nodiscard]] const Animation::FrameByFrameAnimation* GetPlayedAnimation(
        const SceneObj::Rectangle& rectangle)
    {
        const auto* animated = dynamic_cast<const SceneObj::RectangleAnimated*>(&rectangle);
        return animated ? animated->getPlayedAnimation() : nullptr;
    }
} // namespace

namespace NX
{

    ECS_IMPL(ECSEditorRectangleAdapter);

    StringAtom ECSEditorRectangleAdapter::getProcessedAssetType() const
    {
        return SceneObj::Rectangle::componentType;
    }

    bool ECSEditorRectangleAdapter::canWorkWith(BaseComponent* component) const
    {
        return dynamic_cast<SceneObj::Rectangle*>(component) != nullptr;
    }

    void ECSEditorRectangleAdapter::onApplyAssetData(const nlohmann::json&)
    {
        _rectPreview.resetView();
        _previewState = {};
    }

    void ECSEditorRectangleAdapter::onInitialize()
    {
        ECSEditorMimeAdapter::onInitialize();

        _rectPreview.initialize();
    }

    void ECSEditorRectangleAdapter::onDrawPreview(float dt)
    {
        const auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent());
        if (!comp)
        {
            return;
        }

        const auto* animation = GetPlayedAnimation(*comp);
        const auto* frame
            = animation ? FrameByFrameAnimationEditor::advancePreview(*animation, dt, _previewState)
                        : nullptr;

        const auto atlasName = frame ? animation->getAtlasName() : comp->getAtlasName();
        const auto* atlas = GetAssetsManager()->findAtlas(atlasName);
        if (!atlas || !atlas->getTexture().isValid())
        {
            ImGui::TextDisabled("Preview unavailable (atlas '%s' is not loaded)",
                                atlasName.c_str());
            return;
        }

        if (frame)
        {
            _rectPreview.setAtlasTexture(*atlas,
                                         frame->textureName.value_or(animation->getTextureName()),
                                         frame->uvOffset, frame->uvSize);
        }
        else
        {
            _rectPreview.setAtlasTexture(*atlas, comp->getTextureName(), comp->getTextureUVOffset(),
                                         comp->getTextureUVSize());
        }

        const auto cursor = ImGui::GetCursorPos();
        _rectPreview.setSize(ImGui::GetContentRegionAvail());
        _rectPreview.setImageSize(glm::abs(comp->getDrawRectSize().toGlm()));
        _rectPreview.tick(dt);

        if (frame)
        {
            ImGui::SetCursorPos(cursor + ImGui::GetStyle().ItemSpacing);
            ImGui::Text("%zu / %zu", _previewState.frame + 1, animation->getFramesCount());
        }
    }
} // namespace NX
