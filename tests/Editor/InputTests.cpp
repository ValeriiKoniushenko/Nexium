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

        /// Gives the input the keyboard and types one character.
        static void type(TextInput& input, char character)
        {
            input.requestFocus();
            for (int frame = 0; frame < 3; ++frame)
            {
                input.tick(0.f);
                nextFrame();
            }
            ImGui::GetIO().AddInputCharacter(static_cast<unsigned int>(character));
            nextFrame();
            input.tick(0.f);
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

    TYPED_TEST(NumInputTests, DraggingChangesTheValueAndNotifies)
    {
        NumInput<TypeParam> input;
        input.initialize();
        input.setStep(static_cast<TypeParam>(1));
        input.setInputtedData(static_cast<TypeParam>(10));
        int notifications = 0;
        TypeParam notified = {};
        input.onInput->subscribe(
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

    TYPED_TEST(NumInputTests, DrawingAloneDoesNotNotify)
    {
        NumInput<TypeParam> input;
        input.initialize();
        int notifications = 0;
        input.onInput->subscribe([&](TypeParam) { ++notifications; });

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
        input.onInput->subscribe([&](const char*) { ++notifications; });

        input.setReadOnly(true);
        type(input, 'a');
        EXPECT_EQ(input.getInputtedData(), "");
        EXPECT_EQ(notifications, 0);

        input.setReadOnly(false);
        type(input, 'b');
        EXPECT_EQ(input.getInputtedData(), "b");
        EXPECT_EQ(notifications, 1);
    }
} // namespace
