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

namespace NX
{
    CLASS();
    class ECSEditorActorAdapter : public ECSEditorMimeAdapter
    {
        ECS_DECL(ECSEditorActorAdapter, NX::ECSEditorMimeAdapter);

    public:
        [[nodiscard]] bool canWorkWith(BaseComponent* component) const override;
        [[nodiscard]] StringAtom getProcessedAssetType() const override;

    protected:
        void onApplyAssetData(const nlohmann::json& json) override;
        void onInitialize() override;
        void onDraw(float dt) override;

    protected:
        Gui::CollapsingSection _actorLayout{ "Actor properties"_atom };

        Gui::LabelRow<Gui::CheckBox>* _actorPostDraw = nullptr;
    };

} // namespace NX

#include "EditorActorAdapter.generated.h" // added by the code generator. Better don't move it.
