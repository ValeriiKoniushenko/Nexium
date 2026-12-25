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

#include "Animation/FrameByFrameAnimationEditor.h"
#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "Editor/Windows/NxECSBasedEditor.h"

namespace NX
{
    /// Chooses the animation that new objects start with. The animations themselves are edited in
    /// the animator child, see ECSEditorFrameByFrameAnimationAdapter.
    CLASS();
    class ECSEditorRectangleAnimatedAdapter : public ECSEditorMimeAdapter
    {
        ECS_DECL(ECSEditorRectangleAnimatedAdapter, NX::ECSEditorMimeAdapter);

    public:
        [[nodiscard]] bool canWorkWith(BaseComponent* component) const override;
        [[nodiscard]] StringAtom getProcessedAssetType() const override;

    protected:
        void onApplyAssetData(const nlohmann::json& json) override;
        void onInitialize() override;
        void onDraw(float dt) override;
        void onDrawPreview(float dt) override;

    protected:
        Gui::VerticalLayout _animationLayout;

        Gui::LabelRow<Gui::CheckBox>* _animationEnabled = nullptr;
        Gui::LabelRow<Gui::ComboView>* _animationName = nullptr;

        FrameByFrameAnimationEditor::PreviewState _previewState;
    };

} // namespace NX

#include "EditorRectangleAnimatedAdapter.generated.h" // added by the code generator. Better don't move it.
