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
#include "Editor/GuiComponents/CollapsingSection.h"
#include "Editor/GuiComponents/ImageCanvas.h"
#include "Editor/Windows/NxECSBasedEditor.h"

namespace NX
{
    CLASS();
    class ECSEditorRectangleAdapter : public ECSEditorMimeAdapter
    {
        ECS_DECL(ECSEditorRectangleAdapter, NX::ECSEditorMimeAdapter);

    public:
        [[nodiscard]] bool canWorkWith(BaseComponent* component) const override;
        [[nodiscard]] StringAtom getProcessedAssetType() const override;

    protected:
        /// Only resets the preview. The values are read on every draw: choosing an animation
        /// changes them too.
        void onApplyAssetData(const nlohmann::json& json) override;
        void onInitialize() override;
        void onDraw(float dt) override;
        void onDrawPreview(float dt) override;

    protected:
        Gui::CollapsingSection _rectLayout{ "Rectangle properties"_atom };

        Gui::LabelRow<Gui::ComboView>* _rectAtlas = nullptr;
        Gui::LabelRow<Gui::ComboView>* _rectTexture = nullptr;
        Gui::LabelRow<Gui::CheckBox>* _rectBlending = nullptr;

        Gui::ImageCanvas _rectPreview;
        FrameByFrameAnimationEditor::PreviewState _previewState;
    };

} // namespace NX

#include "EditorRectangleAdapter.generated.h" // added by the code generator. Better don't move it.
