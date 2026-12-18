// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Button.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <array>

using namespace NX::Gui;

namespace
{
    /// Records the colours ImGui would use to draw the button.
    template<class ButtonT>
    class Recording : public ButtonT
    {
    public:
        glm::vec4 color = glm::vec4(-1.f);
        glm::vec4 hovered = glm::vec4(-1.f);
        glm::vec4 active = glm::vec4(-1.f);
        glm::vec4 text = glm::vec4(-1.f);

    protected:
        void onButtonDraw() override
        {
            color = ImGui::GetStyleColorVec4(ImGuiCol_Button);
            hovered = ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered);
            active = ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
            text = ImGui::GetStyleColorVec4(ImGuiCol_Text);
            ButtonT::onButtonDraw();
        }
    };

    void ExpectColor(const glm::vec4& actual, const glm::vec4& expected)
    {
        for (int i = 0; i < 4; ++i)
        {
            EXPECT_NEAR(actual[i], expected[i], 0.005f) << "component " << i;
        }
    }

    class ButtonTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        static constexpr glm::vec4 gTransparent = glm::vec4(0.f);
        static constexpr glm::vec4 gRed = glm::vec4(1.f, 0.f, 0.f, 1.f);
        static constexpr glm::vec4 gGreen = glm::vec4(0.f, 1.f, 0.f, 1.f);
        static constexpr glm::vec4 gBlue = glm::vec4(0.f, 0.f, 1.f, 1.f);
        inline static const Core::Color4 red{ 255, 0, 0, 255 };
        inline static const Core::Color4 green{ 0, 255, 0, 255 };
        inline static const Core::Color4 blue{ 0, 0, 255, 255 };

        static glm::vec4 themeColor() { return ImGui::GetStyle().Colors[ImGuiCol_Button]; }

        static void drawFrame(Widget& widget)
        {
            nextFrame();
            widget.tick(0.f);
        }

        static void moveMouseTo(const glm::vec2& position)
        {
            ImGui::GetIO().AddMousePosEvent(position.x, position.y);
        }

        static glm::vec2 centerOfLastItem()
        {
            return (glm::vec2(ImGui::GetItemRectMin()) + glm::vec2(ImGui::GetItemRectMax())) / 2.f;
        }

        static void click(Widget& widget)
        {
            drawFrame(widget);
            moveMouseTo(centerOfLastItem());
            drawFrame(widget);
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            drawFrame(widget);
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            drawFrame(widget);
        }
    };

    // ===================== ToggleButton =====================

    TEST_F(ButtonTests, PlainButtonUsesItsOwnColorOrTheTheme)
    {
        Recording<Button> button;
        button.initialize();
        button.tick(0.f);
        ExpectColor(button.color, themeColor());

        button.setButtonColor(red);
        drawFrame(button);
        ExpectColor(button.color, gRed);

        button.resetButtonColor();
        drawFrame(button);
        ExpectColor(button.color, themeColor());
    }

    TEST_F(ButtonTests, ToggleWithoutAColorIsThemedWhenActiveAndTransparentWhenNot)
    {
        Recording<ToggleButton> button;
        button.initialize();

        button.setActive(true);
        drawFrame(button);
        ExpectColor(button.color, themeColor());

        button.setActive(false);
        drawFrame(button);
        ExpectColor(button.color, gTransparent);
    }

    TEST_F(ButtonTests, ToggleWithAColorIsColoredOnlyWhenActive)
    {
        Recording<ToggleButton> button;
        button.setButtonColor(red);
        button.initialize();

        for (const bool active : { true, false, true, false })
        {
            button.setActive(active);
            drawFrame(button);
            ExpectColor(button.color, active ? gRed : gTransparent);
            ASSERT_TRUE(button.getButtonColor().has_value());
            EXPECT_EQ(*button.getButtonColor(), red);
        }
    }

    TEST_F(ButtonTests, ToggleStateDoesNotAffectTheOtherColors)
    {
        Recording<ToggleButton> button;
        button.setButtonColor(red);
        button.setButtonHoverColor(green);
        button.setButtonActiveColor(blue);
        button.setTextColor(green);
        button.initialize();

        for (const bool active : { true, false })
        {
            button.setActive(active);
            drawFrame(button);
            ExpectColor(button.hovered, gGreen);
            ExpectColor(button.active, gBlue);
            ExpectColor(button.text, gGreen);
        }
    }

    TEST_F(ButtonTests, ClickingAToggleFlipsItsColorAndNotifies)
    {
        Recording<ToggleButton> button;
        button.setButtonColor(red);
        button.setActive(true);
        button.initialize();
        std::vector<bool> states;
        Core::DelegateSubscriberPoolGuard subscriptions;
        subscriptions << button.onToggle->subscribeAndGetID([&](bool state)
                                                            { states.push_back(state); });

        click(button);
        drawFrame(button);
        EXPECT_FALSE(button.isActive());
        ExpectColor(button.color, gTransparent);

        click(button);
        drawFrame(button);
        EXPECT_TRUE(button.isActive());
        ExpectColor(button.color, gRed);

        EXPECT_EQ(states, (std::vector<bool>{ false, true }));
    }

    TEST_F(ButtonTests, DrawingLeavesTheStyleStacksBalanced)
    {
        const auto& g = *ImGui::GetCurrentContext();
        const int colors = g.ColorStack.Size;
        const int vars = g.StyleVarStack.Size;
        for (const bool active : { true, false })
        {
            for (const bool colored : { true, false })
            {
                ToggleButton button;
                if (colored)
                {
                    button.setButtonColor(red);
                    button.setBorderWidth(2.f);
                }
                button.setActive(active);
                button.initialize();
                button.tick(0.f);
                EXPECT_EQ(g.ColorStack.Size, colors);
                EXPECT_EQ(g.StyleVarStack.Size, vars);
            }
        }
    }

    // ===================== ImageButton =====================

    /// A texture without a file or a GL name behind it.
    class FakeTexture : public NX::TextureAsset
    {
    public:
        FakeTexture()
            : TextureAsset("fake"_atom)
        {
        }

    protected:
        void onLoadRequest() override {}
        void onUnloadRequest() override {}
    };

    class TestImageButton : public ImageButton
    {
    public:
        using Widget::_id;
    };

    class ImageButtonTests : public ButtonTests
    {
    protected:
        void prepare(TestImageButton& button)
        {
            button.initialize();
            button.setImage(_texture);
            button.setSize(glm::vec2(30));
        }

        static ImGuiID drawAndGetId(Widget& widget)
        {
            resetLastItem();
            widget.tick(0.f);
            return lastItemId();
        }

        NX::NXTexture _texture{ new FakeTexture };
    };

    TEST_F(ImageButtonTests, TheFirstCreatedWidgetStillHasAnImGuiId)
    {
        TestImageButton button;
        prepare(button);
        button._id = 0; // what the very first widget of the editor gets

        EXPECT_NE(drawAndGetId(button), 0U);
    }

    TEST_F(ImageButtonTests, IdIsHashedFromTheIdStackNotTheRawCounter)
    {
        TestImageButton button;
        prepare(button);

        const auto id = drawAndGetId(button);
        EXPECT_NE(id, static_cast<ImGuiID>(button._id));

        ImGui::PushID("another scope");
        EXPECT_NE(drawAndGetId(button), id);
        ImGui::PopID();
    }

    TEST_F(ImageButtonTests, IdsAreUniquePerButtonAndStableAcrossFrames)
    {
        std::array<TestImageButton, 3> buttons;
        std::array<ImGuiID, 3> ids = {};
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            prepare(buttons.at(i));
            ids.at(i) = drawAndGetId(buttons.at(i));
        }
        EXPECT_NE(ids[0], ids[1]);
        EXPECT_NE(ids[1], ids[2]);
        EXPECT_NE(ids[0], ids[2]);

        nextFrame();
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            EXPECT_EQ(drawAndGetId(buttons.at(i)), ids.at(i));
        }
    }

    TEST_F(ImageButtonTests, IsClickedOncePerClickAndNeverByHovering)
    {
        for (const int rawId : { 0, 7 })
        {
            SCOPED_TRACE(rawId);
            TestImageButton button;
            prepare(button);
            button._id = rawId;
            int clicks = 0;
            Core::DelegateSubscriberPoolGuard subscriptions;
            subscriptions << button.onClick->subscribeAndGetID([&] { ++clicks; });

            drawFrame(button);
            moveMouseTo(centerOfLastItem());
            for (int frame = 0; frame < 5; ++frame)
            {
                drawFrame(button);
            }
            EXPECT_EQ(clicks, 0);

            click(button);
            EXPECT_EQ(clicks, 1);
            click(button);
            EXPECT_EQ(clicks, 2);
        }
    }
} // namespace
