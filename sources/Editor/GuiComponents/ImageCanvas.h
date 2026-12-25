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

#include "Button.h"
#include "Image.h"

namespace NX::Gui
{
    /// An image inside a bigger area: drag it with the left mouse button to move it, turn the wheel
    /// to zoom at the cursor. The size of the widget is the size of that area.
    CLASS();
    class ImageCanvas : public Image
    {
        ECS_DECL(ImageCanvas, NX::Gui::Image);

    public:
        /// The size of the image at zoom 1.
        void setImageSize(glm::vec2 size) noexcept;

        /// Centers the image on the next draw and shows it in its own size, or smaller if it
        /// doesn't fit. The button in the corner does the same.
        void resetView() noexcept { _isViewResetRequested = true; }

        [[nodiscard]] float getZoom() const noexcept { return _zoom; }

        /// How far the image is moved from the center of the canvas.
        [[nodiscard]] glm::vec2 getOffset() const noexcept { return _offset; }

    protected:
        void onDraw() override;

        void onInitialize() override;

    private:
        void zoomAt(glm::vec2 positionFromCenter, float wheel, float fitZoom);

    protected:
        DelegateSubscriberPoolGuard _subscriptionPool;

        glm::vec2 _imageSize = glm::vec2(0.f);
        glm::vec2 _offset = glm::vec2(0.f);
        float _zoom = 1.f;
        bool _isViewResetRequested = true;

        Button _resetViewButton;
    };
} // namespace NX::Gui

#include "ImageCanvas.generated.h" // added by the code generator. Better don't move it.
