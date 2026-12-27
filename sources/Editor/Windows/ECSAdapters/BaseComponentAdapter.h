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

#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/CollapsingSection.h"
#include "Editor/Windows/NxECSBasedEditor.h"
#include "NxFundamental/ECS/BaseComponent.h"

namespace NX
{
    CLASS();
    class ECSBaseComponentAdapter : public ECSEditorMimeAdapter
    {
        ECS_DECL(ECSBaseComponentAdapter, NX::ECSEditorMimeAdapter);

    public:
        [[nodiscard]] bool canWorkWith(BaseComponent* component) const override { return true; }
        [[nodiscard]] StringAtom getProcessedAssetType() const override
        {
            return BaseComponent::componentType;
        }

    protected:
        void onApplyAssetData(const nlohmann::json& json) override;
        void onInitialize() override;
        void onDraw(float dt) override;

    protected:
        Gui::CollapsingSection _baseEcsLayout{ "Base ECS properties"_atom };
        Gui::LabelRow<Gui::TextInput>* _ecsName = nullptr;
        Gui::LabelRow<Gui::TextInput>* _ecsType = nullptr;
        Gui::LabelRow<Gui::CheckBox>* _ecsDisableTicks = nullptr;
        Gui::LabelRow<Gui::CheckBox>* _ecsEnabledComponent = nullptr;
        Gui::LabelRow<Gui::TextInput>* _ecsParent = nullptr;
        Gui::LabelRow<Gui::StringArray>* _ecsChildren = nullptr;
    };

} // namespace NX

#include "BaseComponentAdapter.generated.h" // added by the code generator. Better don't move it.
