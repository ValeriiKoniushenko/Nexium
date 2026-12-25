// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorActorAdapter.h"

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "NxWorld/Entities/Actor.h"

using namespace NX::Gui;
using namespace NX;

namespace NX
{

    ECS_IMPL(ECSEditorActorAdapter);

    StringAtom ECSEditorActorAdapter::getProcessedAssetType() const
    {
        return Actor::componentType;
    }

    bool ECSEditorActorAdapter::canWorkWith(BaseComponent* component) const
    {
        return dynamic_cast<Actor*>(component) != nullptr;
    }

    void ECSEditorActorAdapter::onApplyAssetData(const nlohmann::json&)
    {
        auto* comp = getTargetComponent()->tryCastTo<Actor>();
        if (!Verify(comp)) [[unlikely]]
        {
            warnLog("Can't cast component to Actor, but it must be cast!");
            return;
        }

        _actorPostDraw->input->setValue(comp->isPostDraw());
    }

    void ECSEditorActorAdapter::onInitialize()
    {
        ECSEditorMimeAdapter::onInitialize();

        constexpr float labelWidth = 120.0f;

        _actorLayout.setPaddings(glm::vec4{ ImGui::GetStyle().ItemSpacing.x });

        _actorPostDraw
            = _actorLayout.addChildComponent<LabelRow<CheckBox>>("Post draw", labelWidth);
        _subscriptionPool << _actorPostDraw->input->onChange->subscribeAndGetID(
            [this](bool value)
            {
                makeParentDirty();
                if (auto* comp = dynamic_cast<Actor*>(getTargetComponent()))
                {
                    comp->setIsPostDraw(value);
                }
            });
    }

    void ECSEditorActorAdapter::onDraw(float dt)
    {
        if (Gui::CollapsingHeader("Actor properties", ImGuiTreeNodeFlags_DefaultOpen))
        {
            _actorLayout.tick(dt);
        }
    }
} // namespace NX
