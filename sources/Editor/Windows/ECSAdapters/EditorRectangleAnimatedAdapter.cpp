// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorRectangleAnimatedAdapter.h"

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/Image.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

using namespace NX::Gui;
using namespace NX;

namespace NX
{

    ECS_IMPL(ECSEditorRectangleAnimatedAdapter);

    StringAtom ECSEditorRectangleAnimatedAdapter::getProcessedAssetType() const
    {
        return SceneObj::RectangleAnimated::componentType;
    }

    bool ECSEditorRectangleAnimatedAdapter::canWorkWith(BaseComponent* component) const
    {
        return dynamic_cast<SceneObj::RectangleAnimated*>(component) != nullptr;
    }

    void ECSEditorRectangleAnimatedAdapter::onApplyAssetData(const nlohmann::json&)
    {
        _previewState = {};
    }

    void ECSEditorRectangleAnimatedAdapter::onInitialize()
    {
        ECSEditorMimeAdapter::onInitialize();

        constexpr float labelWidth = 120.0f;

        _animationLayout.setPaddings(glm::vec4{ ImGui::GetStyle().ItemSpacing.x });

        _animationEnabled
            = _animationLayout.addChildComponent<LabelRow<CheckBox>>("Animate", labelWidth);
        _subscriptionPool << _animationEnabled->input->onChange->subscribeAndGetID(
            [this](bool value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<SceneObj::RectangleAnimated*>(getTargetComponent()))
                {
                    comp->setAnimationEnabled(value);
                }
            });

        _animationName
            = _animationLayout.addChildComponent<LabelRow<ComboView>>("Animation", labelWidth);
        _animationName->input->setFlex(Flex::FlexWidth);
        _subscriptionPool << _animationName->input->onSelect->subscribeAndGetID(
            [this](const StringAtom& name)
            {
                makeParentDirty();
                _previewState = {};
                auto* comp = dynamic_cast<SceneObj::RectangleAnimated*>(getTargetComponent());
                auto* animator
                    = comp ? comp->findFirstChildOf<Animation::FrameByFrameAnimator>() : nullptr;
                if (animator)
                {
                    animator->startAnimation(name);
                }
            });
    }

    void ECSEditorRectangleAnimatedAdapter::onDraw(float dt)
    {
        const auto* comp = dynamic_cast<SceneObj::RectangleAnimated*>(getTargetComponent());
        if (comp && Gui::CollapsingHeader("Animation properties", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const auto* animator = comp->findFirstChildOf<Animation::FrameByFrameAnimator>();
            const bool hasAnimations = animator && !animator->getAnimations().empty();
            const bool animationEnabled = hasAnimations && comp->isAnimationEnabled();

            _animationEnabled->input->disableWidget(!hasAnimations);
            _animationEnabled->input->setValue(animationEnabled);

            _animationName->input->disableWidget(!animationEnabled);
            _animationName->input->setData(animator ? animator->getAnimationsAsVector()
                                                    : std::vector<StringAtom>{});
            _animationName->input->setSelectedString(animator ? animator->getActiveAnimationName()
                                                              : ""_atom);

            _animationLayout.tick(dt);
        }
    }

    void ECSEditorRectangleAnimatedAdapter::onDrawPreview(float dt)
    {
        const auto* comp = dynamic_cast<SceneObj::RectangleAnimated*>(getTargetComponent());
        if (const auto* animation = comp ? comp->getPlayedAnimation() : nullptr)
        {
            auto region = ImGui::GetContentRegionAvail();
            region.x -= ImGui::CalcTextSize(" 00 / 00").x; // the frame number next to the image
            const auto size = Image::FitSize(region, glm::abs(comp->getDrawRectSize().toGlm()));
            ImGui::SetCursorPos(ImGui::GetCursorPos() + (region - size) / 2.f);
            FrameByFrameAnimationEditor::drawPreview(*animation, dt, size, _previewState);
        }
    }
} // namespace NX
