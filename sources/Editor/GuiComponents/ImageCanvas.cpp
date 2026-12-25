// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ImageCanvas.h"

#include "Editor/IconsFontAwesome.h"

#include <algorithm>
#include <cmath>

namespace NX::Gui
{
    ECS_IMPL(ImageCanvas);

    void ImageCanvas::setImageSize(glm::vec2 size) noexcept
    {
        _imageSize = glm::max(size, glm::vec2(0.f));
    }

    void ImageCanvas::zoomAt(glm::vec2 positionFromCenter, float wheel, float fitZoom)
    {
        constexpr float zoomStep = 1.15f;
        constexpr float minZoom = 0.1f;
        constexpr float maxZoom = 50.f;

        const float oldZoom = _zoom;
        _zoom = std::clamp(_zoom * std::pow(zoomStep, wheel), std::min(minZoom, fitZoom), maxZoom);
        // The point under the cursor stays where it is.
        _offset = positionFromCenter - (positionFromCenter - _offset) * (_zoom / oldZoom);
    }

    void ImageCanvas::onDraw()
    {
        if (_size.x <= 0.f || _size.y <= 0.f)
        {
            return;
        }

        const glm::vec2 fittedSize = FitSize(_size, _imageSize);
        const float fitZoom = fittedSize.x > 0.f ? std::min(1.f, fittedSize.x / _imageSize.x) : 1.f;
        if (_isViewResetRequested)
        {
            _zoom = fitZoom;
            _offset = glm::vec2(0.f);
            _isViewResetRequested = false;
        }

        const glm::vec2 topLeft = ImGui::GetCursorScreenPos();
        const glm::vec2 center = topLeft + _size / 2.f;

        ImGui::BeginGroup();
        ImGui::SetNextItemAllowOverlap(); // by the button
        ImGui::InvisibleButton("Canvas", _size, ImGuiButtonFlags_MouseButtonLeft);
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY); // a window around doesn't scroll
        if (ImGui::IsItemActive())
        {
            _offset += glm::vec2(ImGui::GetIO().MouseDelta);
        }
        if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0.f)
        {
            zoomAt(glm::vec2(ImGui::GetMousePos()) - center, ImGui::GetIO().MouseWheel, fitZoom);
        }

        if (hasTexture())
        {
            const glm::vec2 halfSize = _imageSize * _zoom / 2.f;
            auto* drawList = ImGui::GetWindowDrawList();
            drawList->PushClipRect(topLeft, topLeft + _size, true);
            drawList->AddImage(_texture, center + _offset - halfSize, center + _offset + halfSize,
                               _uvTopLeft, _uvBottomRight);
            drawList->PopClipRect();
        }

        const float gap = style().ItemSpacing.x;
        ImGui::SetCursorScreenPos(topLeft
                                  + glm::vec2(_size.x - _resetViewButton.getWidth() - gap, gap));
        _resetViewButton.tick(0.f);
        ImGui::EndGroup();
    }

    void ImageCanvas::onInitialize()
    {
        if (_name.isEmpty())
        {
            setComponentName("ImageCanvas"_atom);
        }
        Image::onInitialize();

        _resetViewButton.initialize();
        _resetViewButton.setText(ICON_FA_CROSSHAIRS);
        _subscriptionPool << _resetViewButton.onClick->subscribeAndGetID([this] { resetView(); });
    }
} // namespace NX::Gui
