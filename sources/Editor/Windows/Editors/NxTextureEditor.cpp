// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "NxTextureEditor.h"

#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/IconsFontAwesome.h"
#include "ImGui/imgui.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"

using namespace NX::Gui;
using namespace NX;

namespace NX
{
    ECS_IMPL(NxTextureEditorEWC);

    NxTextureEditorEWC::NxTextureEditorEWC(const StringAtom& name)
        : NxEditorBaseEditorEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("NX texture editor"_atom);
        }
    }

    const char* NxTextureEditorEWC::getIcon()
    {
        return ICON_FA_COG;
    }

    void NxTextureEditorEWC::resetViewportZoomAndOffset()
    {
        if (_targetAsset)
        {
            _offset = {};

            auto imageSize = static_cast<glm::vec2>(_targetAsset->getData().getSize().toGlm());
            auto ratio = _lastPreviewRegionSize / imageSize;

            _zoom = std::min(ratio.x, ratio.y);

            if (_zoom >= 2.f)
            {
                _zoom = 2.f;
                _offset = (_lastPreviewRegionSize - imageSize * _zoom) / 2.0f;
            }
        }
        _requestResetViewportZoomAndOffset = false;
    }

    void NxTextureEditorEWC::requestResetViewportZoomAndOffset()
    {
        _requestResetViewportZoomAndOffset = true;
    }

    void NxTextureEditorEWC::updateGuiBasedOnAsset()
    {
        if (!_targetAsset)
        {
            return;
        }

        _imageSize->input->setInputtedData(_targetAsset->getSize().toGlm());

        _imageChannelType->input->setInputtedData(
            R<RawBackend::Image::Channel>::ToString(_targetAsset->getChannels()).data());

        _logicalPathToImage->input->setInputtedData(
            _targetAsset->getLogicalFilePath().generic_string());

        _absolutePathToImage->input->setInputtedData(
            _targetAsset->getAbsolutePath().generic_string());

        _isFlipVertical->input->setValue(_targetAsset->isFlipVertically());
    }

    void NxTextureEditorEWC::onInitialize()
    {
        NxEditorBaseEditorEWC::onInitialize();
    }

    void NxTextureEditorEWC::onOpen()
    {
        NxEditorBaseEditorEWC::onOpen();

        setEnablePreview(true);
        _fileFilters.emplace(std::string("*") + NXTexture::AssetT::fileExtension);

        constexpr float defaultLabelWidth = 140.0f;

        const auto gap = ImGui::GetStyle().WindowPadding.x;

        _layout.setPaddings(glm::vec4(gap));

        /////////////////////
        _imageSize
            = _layout.addChildComponent<LabelRow<Gui::Int2Input>>("Image size", defaultLabelWidth);
        _imageSize->input->setReadOnly(true);
        _subscriptionPool << _imageSize->input->onInput->subscribeAndGetID([this](auto)
                                                                           { makeDirty(); });

        ///////////////////////
        _imageChannelType
            = _layout.addChildComponent<LabelRow<Gui::TextInput>>("Channels", defaultLabelWidth);
        _imageChannelType->input->setReadOnly(true);
        _imageChannelType->input->setFlex(Flex::FlexWidth);
        _subscriptionPool << _imageChannelType->input->onInput->subscribeAndGetID([this](auto)
                                                                                  { makeDirty(); });

        ///////////////////////
        _logicalPathToImage = _layout.addChildComponent<LabelRow<Gui::TextInput>>(
            "Logical path", defaultLabelWidth);
        _logicalPathToImage->input->setFlex(Flex::FlexWidth);
        _logicalPathToImage->input->setReadOnly(true);

        ///////////////////////
        _absolutePathToImage = _layout.addChildComponent<LabelRow<Gui::TextInput>>(
            "Absolute path", defaultLabelWidth);
        _absolutePathToImage->input->setFlex(Flex::FlexWidth);
        _absolutePathToImage->input->setReadOnly(true);

        ///////////////////////
        _isFlipVertical = _layout.addChildComponent<LabelRow<Gui::CheckBox>>("Flip vertical",
                                                                             defaultLabelWidth);
        _subscriptionPool << _isFlipVertical->input->onChange->subscribeAndGetID([this](auto)
                                                                                 { makeDirty(); });

        ///////////////////////
        _resetViewportZoomAndOffsetButton = addChildComponent<Gui::Button>();
        _subscriptionPool << _resetViewportZoomAndOffsetButton->onClick->subscribeAndGetID(
            [this]() { resetViewportZoomAndOffset(); });
        _resetViewportZoomAndOffsetButton->setText(ICON_FA_CROSSHAIRS);

        updateGuiBasedOnAsset();
    }

    void NxTextureEditorEWC::onClose()
    {
        NxEditorBaseEditorEWC::onClose();

        _resetViewportZoomAndOffsetButton->clear();
        _layout.removeAllChildren();

        _imageSize = nullptr;
        _imageChannelType = nullptr;
        _logicalPathToImage = nullptr;
        _absolutePathToImage = nullptr;
        _isFlipVertical = nullptr;
        _resetViewportZoomAndOffsetButton = nullptr;
        _targetAsset = {};
        _zoom = 1.f;
        _offset = {};
        _lastPreviewRegionSize = {};
        removeFileFilter(std::string("*") + NXTexture::AssetT::fileExtension);
    }

    void NxTextureEditorEWC::onDrawProperties()
    {
        const auto gap = ImGui::GetStyle().WindowPadding.x;

        if (Gui::CollapsingHeader("General", ImGuiTreeNodeFlags_DefaultOpen, gap))
        {
            _layout.tick(GetWorld()->getTimeDelta());
        }
    }

    void NxTextureEditorEWC::onDrawPreview()
    {
        NxEditorBaseEditorEWC::onDrawPreview();

        _lastPreviewRegionSize = ImGui::GetContentRegionAvail();

        if (!_targetAsset)
        {
            return;
        }

        if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f)
        {
            _zoom = std::max(0.1f, _zoom + (ImGui::GetIO().MouseWheel * 0.1f));
        }

        if (ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        {
            const auto drag = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
            ImGui::ResetMouseDragDelta(ImGuiMouseButton_Left);
            _offset.x += drag.x;
            _offset.y += drag.y;
        }

        auto& image = _targetAsset->getData();

        const auto displaySize
            = glm::vec2(image.getSize().width * _zoom, image.getSize().height * _zoom);
        ImGui::SetCursorPos(ImGui::GetCursorPos() + (_offset));

        const bool isTurnedOver
            = _isFlipVertical->input->getValue() != _targetAsset->isDataFlipped();
        ImGui::Image(image.getTextureId(), displaySize, glm::vec2(0.f, isTurnedOver ? 1.f : 0.f),
                     glm::vec2(1.f, isTurnedOver ? 0.f : 1.f));
        GetAssetsManager()->keepUntilRendered(_targetAsset);

        auto originalPos = ImGui::GetCursorPos();

        auto gap = ImGui::GetStyle().ItemSpacing.x;
        originalPos.x
            = _lastPreviewRegionSize.x - _resetViewportZoomAndOffsetButton->getWidth() - gap;
        originalPos.y = gap;
        ImGui::SetCursorPos(originalPos);
        _resetViewportZoomAndOffsetButton->tick(GetWorld()->getTimeDelta());
    }

    void NxTextureEditorEWC::onDiscardChanges()
    {
        _targetAsset
            = GetAssetsManager()->getTexture(StringAtom::Intern(_assetFilePath.generic_string()));
    }

    void NxTextureEditorEWC::onSave()
    {
        if (!_targetAsset)
        {
            return;
        }

        _targetAsset->setFlipVertically(_isFlipVertical->input->getValue());
        _targetAsset->writeToFile();
    }

    void NxTextureEditorEWC::onPostDraw()
    {
        if (_requestResetViewportZoomAndOffset)
        {
            resetViewportZoomAndOffset();
        }
    }

    bool NxTextureEditorEWC::onOpenFromPath(const std::filesystem::path& path)
    {
        _targetAsset
            = GetAssetsManager()->getTexture(StringAtom::Intern(path.generic_string()), true);

        updateGuiBasedOnAsset();

        requestResetViewportZoomAndOffset();

        return true;
    }

} // namespace NX
