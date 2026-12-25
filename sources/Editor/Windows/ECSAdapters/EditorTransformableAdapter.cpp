// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorTransformableAdapter.h"

#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "Editor/GuiComponents/VecInput.h"
#include "NxFundamental/Transformable.h"

using namespace NX::Gui;
using namespace NX;

namespace NX
{

    ECS_IMPL(ECSEditorTransformableAdapter);

    bool ECSEditorTransformableAdapter::canWorkWith(BaseComponent* component) const
    {
        return dynamic_cast<Transformable*>(component) != nullptr;
    }

    void ECSEditorTransformableAdapter::onApplyAssetData(const nlohmann::json&)
    {
        auto* comp = dynamic_cast<Transformable*>(getTargetComponent());
        if (!Verify(comp)) [[unlikely]]
        {
            warnLog("Can't cast component to Transformable, but it must be cast!");
            return;
        }

        _position->input->setInputtedData(comp->getPosition());
        _rotation->input->setInputtedData(comp->getRotation());
        _scale->input->setInputtedData(comp->getScale());
        _origin->input->setInputtedData(comp->getOrigin());
    }

    void ECSEditorTransformableAdapter::onInitialize()
    {
        ECSEditorMimeAdapter::onInitialize();

        constexpr float labelWidth = 120.0f;
        constexpr float inputWidth = 250.0f;

        _layout.setPaddings(glm::vec4{ ImGui::GetStyle().ItemSpacing.x });

        _position = _layout.addChildComponent<LabelRow<Float3Input>>("Position", labelWidth);
        _position->input->setWidth(inputWidth);
        _position->input->setFlex(Flex::Fixed);
        _subscriptionPool << _position->input->onInput->subscribeAndGetID(
            [this](const glm::vec3& value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<Transformable*>(getTargetComponent()))
                {
                    comp->setPosition(GPos3(value));
                }
            });

        _rotation = _layout.addChildComponent<LabelRow<Float3Input>>("Rotation", labelWidth);
        _rotation->input->setWidth(inputWidth);
        _rotation->input->setFlex(Flex::Fixed);
        _subscriptionPool << _rotation->input->onInput->subscribeAndGetID(
            [this](const glm::vec3& value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<Transformable*>(getTargetComponent()))
                {
                    comp->setRotation(value);
                }
            });

        _scale = _layout.addChildComponent<LabelRow<Float3Input>>("Scale", labelWidth);
        _scale->input->setWidth(inputWidth);
        _scale->input->setFlex(Flex::Fixed);
        _subscriptionPool << _scale->input->onInput->subscribeAndGetID(
            [this](const glm::vec3& value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<Transformable*>(getTargetComponent()))
                {
                    comp->setScale(value);
                }
            });

        _origin = _layout.addChildComponent<LabelRow<Float3Input>>("Origin", labelWidth);
        _origin->input->setWidth(inputWidth);
        _origin->input->setFlex(Flex::Fixed);
        _subscriptionPool << _origin->input->onInput->subscribeAndGetID(
            [this](const glm::vec3& value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<Transformable*>(getTargetComponent()))
                {
                    comp->setOrigin(value);
                }
            });
    }

    void ECSEditorTransformableAdapter::onDraw(float dt)
    {
        if (Gui::CollapsingHeader("Transformable properties", ImGuiTreeNodeFlags_DefaultOpen))
        {
            _layout.tick(dt);
        }
    }
} // namespace NX
