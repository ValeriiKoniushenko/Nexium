// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/VecInput.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>

using namespace NX::Gui;

namespace
{
    class InputTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        /// What the user sees: the text ImGui renders while `widget` is drawn.
        static std::string renderedText(Widget& widget)
        {
            ImGui::LogToBuffer();
            widget.tick(0.f);
            std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            return text;
        }

        /// Presses on the widget's left part and drags the mouse to the right.
        static void drag(Widget& widget, float distance)
        {
            auto& io = ImGui::GetIO();
            widget.tick(0.f);
            const glm::vec2 start = glm::vec2(ImGui::GetItemRectMin()) + glm::vec2(5.f);

            io.AddMousePosEvent(start.x, start.y);
            nextFrame();
            widget.tick(0.f);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            nextFrame();
            widget.tick(0.f);
            io.AddMousePosEvent(start.x + distance, start.y);
            nextFrame();
            widget.tick(0.f);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            nextFrame();
            widget.tick(0.f);
        }

        /// Gives the input the keyboard. ImGui takes it back from an item that skips a frame, so
        /// the input must be drawn in every frame from here on.
        static void focus(TextInput& input)
        {
            input.requestFocus();
            for (int frame = 0; frame < 3; ++frame)
            {
                input.tick(0.f);
                nextFrame();
            }
        }

        static void type(TextInput& input, char character)
        {
            focus(input);
            input.tick(0.f);
            ASSERT_TRUE(ImGui::IsItemActive());
            ImGui::GetIO().AddInputCharacter(static_cast<unsigned int>(character));
            nextFrame();
            input.tick(0.f);
            nextFrame();
        }
    };

    // ===================== NumInput: precision =====================

    TEST_F(InputTests, PrecisionIsTwoDigitsByDefault)
    {
        FloatInput input;
        input.initialize();
        input.setInputtedData(3.14159265f);

        EXPECT_EQ(input.getPrecision(), 2);
        EXPECT_NE(renderedText(input).find("3.14"), std::string::npos);
        EXPECT_EQ(renderedText(input).find("3.141"), std::string::npos);
    }

    TEST_F(InputTests, PrecisionSetsTheNumberOfShownDigits)
    {
        const std::array<std::string, 8> expected
            = { "3", "3.1", "3.14", "3.142", "3.1416", "3.14159", "3.141593", "3.1415927" };
        for (int precision = 0; precision <= 7; ++precision)
        {
            SCOPED_TRACE(precision);
            FloatInput input;
            input.initialize();
            input.setInputtedData(3.14159265f);

            input.setPrecision(precision);

            EXPECT_EQ(input.getPrecision(), precision);
            EXPECT_NE(renderedText(input).find(expected.at(precision)), std::string::npos)
                << renderedText(input);
            nextFrame();
        }
    }

    TEST_F(InputTests, PrecisionIsClampedToTheSupportedRange)
    {
        FloatInput input;
        input.setPrecision(-5);
        EXPECT_EQ(input.getPrecision(), 0);
        input.setPrecision(100);
        EXPECT_EQ(input.getPrecision(), 7);
    }

    TEST_F(InputTests, PrecisionOfOneInputDoesNotLeakIntoAnother)
    {
        FloatInput first;
        FloatInput second;

        first.setPrecision(5);

        EXPECT_EQ(first.getPrecision(), 5);
        EXPECT_EQ(second.getPrecision(), 2);
        EXPECT_EQ(FloatInput{}.getPrecision(), 2);
    }

    // ===================== NumInput: every number type =====================

    template<class T>
    class NumInputTests : public InputTests
    {
    };

    using NumberTypes
        = ::testing::Types<float, double, int, std::int64_t, std::uint64_t, std::uint8_t>;
    TYPED_TEST_SUITE(NumInputTests, NumberTypes);

    TYPED_TEST(NumInputTests, DrawsItsValue)
    {
        NumInput<TypeParam> input;
        input.initialize();
        input.setInputtedData(static_cast<TypeParam>(42));

        TestFixture::resetLastItem();
        const auto text = TestFixture::renderedText(input);

        EXPECT_NE(TestFixture::lastItemId(), 0U);
        EXPECT_NE(text.find("42"), std::string::npos) << text;
        EXPECT_EQ(input.getInputtedData(), static_cast<TypeParam>(42));
    }

    TYPED_TEST(NumInputTests, ShowsTheWholeRangeOfAnIntegerType)
    {
        if constexpr (std::is_integral_v<TypeParam>)
        {
            using Limits = std::numeric_limits<TypeParam>;
            for (const TypeParam value : { Limits::min(), Limits::max() })
            {
                NumInput<TypeParam> input;
                input.initialize();
                input.setInputtedData(value);
                EXPECT_NE(TestFixture::renderedText(input).find(std::to_string(value)),
                          std::string::npos)
                    << std::to_string(value);
                EXPECT_EQ(input.getInputtedData(), value);
            }
        }
    }

    TYPED_TEST(NumInputTests, DraggingChangesTheValueAndNotifies)
    {
        NumInput<TypeParam> input;
        input.initialize();
        input.setStep(static_cast<TypeParam>(1));
        input.setInputtedData(static_cast<TypeParam>(10));
        int notifications = 0;
        TypeParam notified = {};
        Core::DelegateSubscriberPoolGuard subscriptions;
        subscriptions << input.onInput->subscribeAndGetID(
            [&](TypeParam value)
            {
                ++notifications;
                notified = value;
            });

        TestFixture::drag(input, 20.f);

        EXPECT_GT(input.getInputtedData(), static_cast<TypeParam>(10));
        EXPECT_GT(notifications, 0);
        EXPECT_EQ(notified, input.getInputtedData());
    }

    TYPED_TEST(NumInputTests, DraggingStopsAtTheMaximum)
    {
        NumInput<TypeParam> input;
        input.initialize();
        input.setStep(static_cast<TypeParam>(1));
        input.setMin(static_cast<TypeParam>(0));
        input.setMax(static_cast<TypeParam>(12));
        input.setInputtedData(static_cast<TypeParam>(10));

        TestFixture::drag(input, 50.f);

        EXPECT_EQ(input.getInputtedData(), static_cast<TypeParam>(12));
    }

    TYPED_TEST(NumInputTests, DraggingStopsAtTheMinimum)
    {
        NumInput<TypeParam> input;
        input.initialize();
        input.setStep(static_cast<TypeParam>(1));
        input.setMin(static_cast<TypeParam>(8));
        input.setMax(static_cast<TypeParam>(100));
        input.setInputtedData(static_cast<TypeParam>(10));

        TestFixture::drag(input, -50.f);

        EXPECT_EQ(input.getInputtedData(), static_cast<TypeParam>(8));
    }

    TYPED_TEST(NumInputTests, DrawingAloneDoesNotNotify)
    {
        NumInput<TypeParam> input;
        input.initialize();
        int notifications = 0;
        Core::DelegateSubscriberPoolGuard subscriptions;
        subscriptions << input.onInput->subscribeAndGetID([&](TypeParam) { ++notifications; });

        for (int frame = 0; frame < 3; ++frame)
        {
            input.tick(0.f);
            TestFixture::nextFrame();
        }

        EXPECT_EQ(notifications, 0);
    }

    TEST_F(InputTests, DoubleKeepsMoreDigitsThanAFloatCan)
    {
        DoubleInput input;
        input.initialize();
        constexpr double value = 123456789.125;
        input.setInputtedData(value);
        input.setPrecision(3);

        EXPECT_NE(renderedText(input).find("123456789.125"), std::string::npos);
        EXPECT_EQ(input.getInputtedData(), value);
    }

    TEST_F(InputTests, DoubleVectorDrawsEveryComponent)
    {
        Double3Input input;
        input.initialize();
        input.setWidth(400);
        input.setInputtedData({ 11.0, 22.0, 33.0 });

        const auto text = renderedText(input);

        for (const char* number : { "11.00", "22.00", "33.00" })
        {
            EXPECT_NE(text.find(number), std::string::npos) << text;
        }
        EXPECT_EQ(input.getInputtedData(), glm::dvec3(11.0, 22.0, 33.0));
    }

    // ===================== TextInput: read-only =====================

    class FlagsTextInput : public TextInput
    {
    public:
        using TextInput::_flags;
    };

    TEST_F(InputTests, ReadOnlyCanBeSwitchedOnAndOff)
    {
        TextInput input;
        EXPECT_FALSE(input.isReadOnly());
        input.setReadOnly(false);
        EXPECT_FALSE(input.isReadOnly());
        input.setReadOnly(true);
        EXPECT_TRUE(input.isReadOnly());
        input.setReadOnly(true);
        EXPECT_TRUE(input.isReadOnly());
        input.setReadOnly(false);
        EXPECT_FALSE(input.isReadOnly());
    }

    TEST_F(InputTests, ReadOnlyLeavesOtherFlagsAlone)
    {
        FlagsTextInput input;
        input._flags = ImGuiInputTextFlags_CharsUppercase;

        input.setReadOnly(true);
        EXPECT_EQ(input._flags, ImGuiInputTextFlags_CharsUppercase | ImGuiInputTextFlags_ReadOnly);
        input.setReadOnly(false);
        EXPECT_EQ(input._flags, ImGuiInputTextFlags_CharsUppercase);
    }

    TEST_F(InputTests, TypingWorksOnlyWhileNotReadOnly)
    {
        TextInput input;
        input.initialize();
        int notifications = 0;
        Core::DelegateSubscriberPoolGuard subscriptions;
        subscriptions << input.onInput->subscribeAndGetID([&](const char*) { ++notifications; });

        input.setReadOnly(true);
        type(input, 'a');
        EXPECT_EQ(input.getInputtedData(), "");
        EXPECT_EQ(notifications, 0);

        input.setReadOnly(false);
        type(input, 'b');
        EXPECT_EQ(input.getInputtedData(), "b");
        EXPECT_EQ(notifications, 1);
    }

    // ImGui has no editable copy of a read-only text and crashes when a focused one becomes
    // writable.
    TEST_F(InputTests, AFocusedInputCanBecomeWritable)
    {
        TextInput input;
        input.initialize();
        input.setInputtedData("text");
        input.setReadOnly(true);
        focus(input);
        input.tick(0.f);
        ASSERT_TRUE(ImGui::IsItemActive());
        nextFrame();

        input.setReadOnly(false);
        for (int frame = 0; frame < 3; ++frame)
        {
            input.tick(0.f);
            nextFrame();
        }

        EXPECT_EQ(input.getInputtedData(), "text");
        type(input, 'b');
        EXPECT_EQ(input.getInputtedData(), "b"); // focusing selects the whole text
    }

    // The editable copy is shared by all inputs: it may still hold another input's text.
    TEST_F(InputTests, BecomingWritableDoesNotTakeAnotherInputsText)
    {
        TextInput other;
        other.initialize();
        type(other, 'z');
        ASSERT_EQ(other.getInputtedData(), "z");

        TextInput input;
        input.initialize();
        input.setInputtedData("text");
        int notifications = 0;
        Core::DelegateSubscriberPoolGuard subscriptions;
        subscriptions << input.onInput->subscribeAndGetID([&](const char*) { ++notifications; });
        input.setReadOnly(true);
        focus(input);
        input.setReadOnly(false);
        for (int frame = 0; frame < 3; ++frame)
        {
            input.tick(0.f);
            nextFrame();
        }

        EXPECT_EQ(input.getInputtedData(), "text");
        EXPECT_EQ(notifications, 0);
    }

    TEST_F(InputTests, BecomingWritableDoesNotTakeTheFocusFromAnotherInput)
    {
        TextInput focused;
        focused.initialize();
        TextInput other;
        other.initialize();
        other.setReadOnly(true);
        focused.requestFocus();
        const auto drawBoth = [&]
        {
            focused.tick(0.f);
            const bool isActive = ImGui::IsItemActive();
            other.tick(0.f);
            nextFrame();
            return isActive;
        };
        for (int frame = 0; frame < 3; ++frame)
        {
            drawBoth();
        }
        ASSERT_TRUE(drawBoth());

        other.setReadOnly(false);

        EXPECT_TRUE(drawBoth());
        ImGui::GetIO().AddInputCharacter('a');
        EXPECT_TRUE(drawBoth());
        EXPECT_TRUE(drawBoth());
        EXPECT_EQ(focused.getInputtedData(), "a");
        EXPECT_EQ(other.getInputtedData(), "");
    }

    TEST_F(InputTests, AFocusedInputCanBecomeReadOnlyAndKeepsItsText)
    {
        TextInput input;
        input.initialize();
        type(input, 'a');
        ASSERT_EQ(input.getInputtedData(), "a");

        input.setReadOnly(true);
        type(input, 'b');

        EXPECT_EQ(input.getInputtedData(), "a");
    }
} // namespace
