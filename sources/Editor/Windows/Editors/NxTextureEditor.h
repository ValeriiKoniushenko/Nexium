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
#include "Editor/Windows/Editors/NxEditorBaseEditor.h"
#include "NxSubsystems/AssetsManager/TextureAsset.h"

namespace NX
{
    CLASS();
    class NxTextureEditorEWC : public NxEditorBaseEditorEWC
    {
        ECS_DECL_NO_CNSTR(NxTextureEditorEWC, NX::NxEditorBaseEditorEWC);

    public:
        explicit NxTextureEditorEWC(const StringAtom& name = ""_atom);

        [[nodiscard]] const char* getIcon() override;

        void requestResetViewportZoomAndOffset();

    protected:
        void updateGuiBasedOnAsset() override;
        void onInitialize() override;
        void onOpen() override;
        void onClose() override;
        void onDrawProperties() override;
        void onDrawPreview() override;
        void onDiscardChanges() override;
        void onSave() override;
        void onPostDraw() override;
        bool onOpenFromPath(const std::filesystem::path& path) override;

    private:
        void resetViewportZoomAndOffset();

    protected:
        Gui::CollapsingSection _layout{ "General"_atom };

        Gui::LabelRow<Gui::Int2Input>* _imageSize = nullptr;
        Gui::LabelRow<Gui::TextInput>* _imageChannelType = nullptr;
        Gui::LabelRow<Gui::TextInput>* _logicalPathToImage = nullptr;
        Gui::LabelRow<Gui::TextInput>* _absolutePathToImage = nullptr;
        Gui::LabelRow<Gui::CheckBox>* _isFlipVertical = nullptr;
        Gui::Button* _resetViewportZoomAndOffsetButton = nullptr;

        float _zoom = 1.f;
        glm::vec2 _offset = {};

        glm::vec2 _lastPreviewRegionSize = {};

        NX::NXTexture _targetAsset;

    private:
        bool _requestResetViewportZoomAndOffset = false;
    };
} // namespace NX

#include "NxTextureEditor.generated.h" // added by the code generator. Better don't move it.
