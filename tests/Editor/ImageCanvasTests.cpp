// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/ImageCanvas.h"
#include "FakeAtlas.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"

using namespace EditorTestUtils;

namespace
{
    constexpr ImTextureID texture = 4321;
    constexpr glm::vec2 canvasPosition{ 100.f, 50.f };
    constexpr glm::vec2 canvasSize{ 400.f, 300.f };
    constexpr glm::vec2 canvasCenter = canvasPosition + canvasSize / 2.f;

    void ExpectNear(glm::vec2 actual, glm::vec2 expected)
    {
        EXPECT_NEAR(actual.x, expected.x, 1.e-2f);
        EXPECT_NEAR(actual.y, expected.y, 1.e-2f);
    }

    class TestCanvas : public NX::Gui::ImageCanvas
    {
    public:
        using ImageCanvas::_resetViewButton;
    };

    class ImageCanvasTests : public ImGuiFrameTest
    {
    protected:
        void SetUp() override
        {
            ImGuiFrameTest::SetUp();
            canvas.initialize();
            canvas.setTexture(texture);
            canvas.setSize(canvasSize);
            canvas.setImageSize({ 100.f, 50.f });
            // ImGui finds the hovered window and item from the frame before.
            draw();
            draw();
        }

        DrawnImage draw()
        {
            nextFrame();
            ImGui::SetCursorScreenPos(canvasPosition);
            canvas.tick(0.f);
            const auto images = GetDrawnImages(texture);
            EXPECT_EQ(images.size(), 1U);
            return images.empty() ? DrawnImage{} : images.front();
        }

        DrawnImage moveMouse(glm::vec2 position)
        {
            ImGui::GetIO().AddMousePosEvent(position.x, position.y);
            return draw();
        }

        DrawnImage pressMouse(bool isDown)
        {
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, isDown);
            return draw();
        }

        DrawnImage turnWheel(float steps)
        {
            ImGui::GetIO().AddMouseWheelEvent(0.f, steps);
            return draw();
        }

        TestCanvas canvas;
    };

    TEST_F(ImageCanvasTests, ASmallImageKeepsItsSizeInTheCenter)
    {
        const auto image = draw();
        ExpectNear(image.size, { 100.f, 50.f });
        ExpectNear(image.position, canvasCenter - glm::vec2(50.f, 25.f));
        ExpectNear(ImGui::GetItemRectSize(), canvasSize);
    }

    TEST_F(ImageCanvasTests, ABigImageIsMadeSmallerToFit)
    {
        canvas.setImageSize({ 8000.f, 1000.f });
        canvas.resetView();
        ExpectNear(draw().size, { 400.f, 50.f });

        // Such an image may be smaller than the usual limit, and still zooms from there.
        moveMouse(canvasCenter);
        EXPECT_GT(turnWheel(1.f).size.x, 400.f);
        ExpectNear(turnWheel(-5.f).size, { 400.f, 50.f });
    }

    TEST_F(ImageCanvasTests, DraggingMovesTheImage)
    {
        const auto start = moveMouse(canvasCenter);
        pressMouse(true);
        ExpectNear(moveMouse(canvasCenter + glm::vec2(30.f, -20.f)).position,
                   start.position + glm::vec2(30.f, -20.f));

        // The drag goes on outside of the canvas until the button is released.
        const glm::vec2 outside = canvasPosition - glm::vec2(20.f, 20.f);
        ExpectNear(moveMouse(outside).position, start.position + outside - canvasCenter);
        pressMouse(false);
        ExpectNear(moveMouse(canvasCenter).position, start.position + outside - canvasCenter);
        ExpectNear(draw().size, start.size);
    }

    TEST_F(ImageCanvasTests, ADragFromOutsideDoesNotMoveTheImage)
    {
        const auto start = moveMouse(canvasPosition - glm::vec2(20.f, 20.f));
        pressMouse(true);
        ExpectNear(moveMouse(canvasCenter).position, start.position);
    }

    TEST_F(ImageCanvasTests, TheWheelZoomsAtTheCursor)
    {
        // The left top corner of the image.
        const glm::vec2 corner = canvasCenter - glm::vec2(50.f, 25.f);
        moveMouse(corner);
        const auto zoomed = turnWheel(3.f);
        EXPECT_GT(zoomed.size.x, 140.f);
        EXPECT_NEAR(zoomed.size.x, zoomed.size.y * 2.f, 1.e-2f);
        ExpectNear(zoomed.position, corner);

        const auto back = turnWheel(-3.f);
        ExpectNear(back.size, { 100.f, 50.f });
        ExpectNear(back.position, corner);
    }

    TEST_F(ImageCanvasTests, TheWheelOutsideDoesNotZoom)
    {
        moveMouse(canvasPosition - glm::vec2(20.f, 20.f));
        ExpectNear(turnWheel(3.f).size, { 100.f, 50.f });
    }

    TEST_F(ImageCanvasTests, TheZoomHasLimits)
    {
        moveMouse(canvasCenter);
        EXPECT_GT(turnWheel(-1000.f).size.x, 1.f);
        EXPECT_LT(turnWheel(1000.f).size.x, 100000.f);
    }

    TEST_F(ImageCanvasTests, TheButtonResetsTheView)
    {
        moveMouse(canvasCenter + glm::vec2(10.f, 0.f));
        turnWheel(2.f);
        pressMouse(true);
        moveMouse(canvasCenter);
        pressMouse(false);
        ASSERT_NE(canvas.getZoom(), 1.f);
        ASSERT_NE(canvas.getOffset(), glm::vec2(0.f));

        const auto& style = ImGui::GetStyle();
        const glm::vec2 button = canvasPosition
                                 + glm::vec2(canvasSize.x - style.ItemSpacing.x
                                                 - canvas._resetViewButton.getWidth() / 2.f,
                                             style.ItemSpacing.x + 5.f);
        moveMouse(button);
        draw();
        pressMouse(true);
        pressMouse(false);
        ExpectNear(draw().size, { 100.f, 50.f });
        EXPECT_EQ(canvas.getOffset(), glm::vec2(0.f));
    }

    TEST_F(ImageCanvasTests, AnEmptyImageOrCanvasIsHarmless)
    {
        canvas.setImageSize({ 0.f, 0.f });
        canvas.resetView();
        EXPECT_EQ(draw().size, glm::vec2(0.f));
        EXPECT_EQ(canvas.getZoom(), 1.f);

        nextFrame();
        canvas.setSize({ 0.f, 0.f });
        canvas.tick(0.f);
        EXPECT_TRUE(GetDrawnImages(texture).empty());
    }
} // namespace
