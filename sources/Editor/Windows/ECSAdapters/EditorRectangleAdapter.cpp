// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorRectangleAdapter.h"

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

#include <algorithm>

using namespace NX::Gui;
using namespace NX;

namespace
{
    [[nodiscard]] bool IsAnimated(const SceneObj::Rectangle& rectangle)
    {
        const auto* animated = dynamic_cast<const SceneObj::RectangleAnimated*>(&rectangle);
        return animated && animated->getPlayedAnimation();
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

    void ECSEditorRectangleAdapter::onInitialize()
    {
        ECSEditorMimeAdapter::onInitialize();

        constexpr float labelWidth = 120.0f;

        _rectLayout.setPaddings(glm::vec4{ ImGui::GetStyle().ItemSpacing.x });

        _rectAtlas = _rectLayout.addChildComponent<LabelRow<ComboView>>("Atlas", labelWidth);
        _rectAtlas->input->setFlex(Flex::FlexWidth);
        _subscriptionPool << _rectAtlas->input->onSelect->subscribeAndGetID(
            [this](const StringAtom& atlasName)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent()))
                {
                    comp->setAtlas(atlasName);

                    const auto textures
                        = GetAssetsManager()->getAtlas(atlasName).getRectsAsVector();
                    if (!textures.empty()
                        && !std::ranges::contains(textures, comp->getTextureName()))
                    {
                        comp->setTexture(textures.front());
                    }
                }
            });

        _rectTexture = _rectLayout.addChildComponent<LabelRow<ComboView>>("Texture", labelWidth);
        _rectTexture->input->setFlex(Flex::FlexWidth);
        _subscriptionPool << _rectTexture->input->onSelect->subscribeAndGetID(
            [this](const StringAtom& textureName)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent()))
                {
                    comp->setTexture(textureName);
                }
            });

        _rectBlending = _rectLayout.addChildComponent<LabelRow<CheckBox>>("Blending", labelWidth);
        _subscriptionPool << _rectBlending->input->onChange->subscribeAndGetID(
            [this](bool value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent()))
                {
                    comp->setBlendingEnabled(value);
                }
            });

        _rectPreview.initialize();
    }

    void ECSEditorRectangleAdapter::onDraw(float dt)
    {
        const auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent());
        if (comp && Gui::CollapsingHeader("Rectangle properties", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const auto* atlas = GetAssetsManager()->findAtlas(comp->getAtlasName());

            _rectAtlas->input->setData(GetAssetsManager()->getAtlasesAsVector());
            _rectAtlas->input->setSelectedString(comp->getAtlasName());
            _rectAtlas->input->disableWidget(IsAnimated(*comp));

            _rectTexture->input->setData(atlas ? atlas->getRectsAsVector()
                                               : std::vector<StringAtom>{});
            _rectTexture->input->setSelectedString(comp->getTextureName());
            _rectTexture->input->disableWidget(IsAnimated(*comp));

            _rectBlending->input->setValue(comp->isBlendingEnabled());

            _rectLayout.tick(dt);
        }
    }

    void ECSEditorRectangleAdapter::onDrawPreview(float dt)
    {
        const auto* comp = dynamic_cast<SceneObj::Rectangle*>(getTargetComponent());
        if (!comp || IsAnimated(*comp)) // ECSEditorRectangleAnimatedAdapter plays the animation.
        {
            return;
        }

        const auto* atlas = GetAssetsManager()->findAtlas(comp->getAtlasName());
        if (!atlas || !atlas->getTexture().isValid())
        {
            ImGui::TextDisabled("Preview unavailable (atlas '%s' is not loaded)",
                                comp->getAtlasName().c_str());
            return;
        }

        const auto region = ImGui::GetContentRegionAvail();
        const auto size = Image::FitSize(region, glm::abs(comp->getDrawRectSize().toGlm()));
        ImGui::SetCursorPos(ImGui::GetCursorPos() + (region - size) / 2.f);
        _rectPreview.setSize(size);
        _rectPreview.setAtlasTexture(*atlas, comp->getTextureName(), comp->getTextureUVOffset(),
                                     comp->getTextureUVSize());
        _rectPreview.tick(dt);
    }
} // namespace NX
