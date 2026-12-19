// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Label.h"
#include "Editor/IconsFontAwesome.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <string>
#include <string_view>

using namespace NX::Gui;

namespace
{
    constexpr std::string_view gEllipsis = "..";

    /// Strict enough for the tests: every lead byte is followed by exactly its tail bytes.
    bool IsValidUtf8(std::string_view text)
    {
        for (std::size_t i = 0; i < text.size();)
        {
            const auto lead = static_cast<unsigned char>(text[i]);
            const std::size_t length = lead < 0x80             ? 1
                                       : (lead & 0xE0) == 0xC0 ? 2
                                       : (lead & 0xF0) == 0xE0 ? 3
                                       : (lead & 0xF8) == 0xF0 ? 4
                                                               : 0;
            if (length == 0 || i + length > text.size())
            {
                return false;
            }
            for (std::size_t k = 1; k < length; ++k)
            {
                if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80)
                {
                    return false;
                }
            }
            i += length;
        }
        return true;
    }

    /// Truncation of one-byte text as it has always worked, to compare against.
    std::string TruncateAscii(std::string_view text, float width)
    {
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        float used = ImGui::CalcTextSize("..").x;
        std::string out;
        for (const char c : text)
        {
            used += ImGui::CalcTextSize(&c, &c + 1).x;
            out += c;
            if (used >= width + spacing)
            {
                break;
            }
        }
        return out + "..";
    }

    class TestLabel : public Label
    {
    public:
        [[nodiscard]] std::string shown() const { return _cachedText.toStdString(); }
    };

    class LabelTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        static std::string truncated(std::string_view text, float width)
        {
            TestLabel label;
            label.initialize();
            label.setText(Core::StringAtom(text));
            label.setWidth(width);
            return label.shown();
        }
    };

    TEST_F(LabelTests, TextThatFitsIsShownWhole)
    {
        const std::string text = ICON_FA_TRASH " D\xC3\xA9j\xC3\xA0";
        EXPECT_EQ(truncated(text, 500), text);
    }

    TEST_F(LabelTests, WithoutAWidthOrWithTruncationOffTextIsShownWhole)
    {
        const std::string text = "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 long text";
        TestLabel label;
        label.initialize();
        label.setText(Core::StringAtom(std::string_view(text)));
        EXPECT_EQ(label.shown(), text);

        label.setTruncateLongText(false);
        label.setWidth(20);
        EXPECT_EQ(label.shown(), text);
    }

    TEST_F(LabelTests, AsciiTextIsTruncatedExactlyAsBefore)
    {
        constexpr std::string_view text = "Outline shader name of a static mesh";
        const float full = ImGui::CalcTextSize(text.data()).x;
        for (float width = 1; width < full; width += 1)
        {
            ASSERT_EQ(truncated(text, width), TruncateAscii(text, width)) << "width " << width;
        }
    }

    TEST_F(LabelTests, MultiByteCharactersAreNeverCut)
    {
        const std::string text = ICON_FA_TRASH
            " D\xC3\xA9j\xC3\xA0 \xD0\x9F\xD1\x80\xD0\xB8\xD0"
            "\xB2\xD0\xB5\xD1\x82 \xE4\xBD\xA0\xE5\xA5\xBD \xF0\x9F\x98\x80 end";
        ASSERT_TRUE(IsValidUtf8(text));
        const float full = ImGui::CalcTextSize(text.c_str()).x;
        for (float width = 1; width < full; width += 1)
        {
            const auto shown = truncated(text, width);
            ASSERT_TRUE(IsValidUtf8(shown)) << "width " << width;
            ASSERT_TRUE(shown.ends_with(gEllipsis)) << "width " << width;
            const auto kept = shown.substr(0, shown.size() - gEllipsis.size());
            ASSERT_FALSE(kept.empty()) << "width " << width;
            ASSERT_TRUE(text.starts_with(kept)) << "width " << width;
        }
    }

    // Measured byte by byte, one character counted as several and was cut far too early.
    TEST_F(LabelTests, MultiByteCharactersTakeTheirRealWidth)
    {
        // U+00E9 is in ImGui's default font and is as wide as every other glyph of it.
        std::string accented;
        for (int i = 0; i < 30; ++i)
        {
            accented += "\xC3\xA9";
        }
        const std::string ascii(30, 'e');
        ASSERT_FLOAT_EQ(ImGui::CalcTextSize(accented.c_str()).x,
                        ImGui::CalcTextSize(ascii.c_str()).x);

        for (const float width : { 30.f, 60.f, 120.f })
        {
            const auto asciiKept = truncated(ascii, width).size() - gEllipsis.size();
            const auto accentedKept = (truncated(accented, width).size() - gEllipsis.size()) / 2;
            EXPECT_EQ(accentedKept, asciiKept) << "width " << width;
        }
    }

    TEST_F(LabelTests, AnIconIsKeptWholeInANarrowLabel)
    {
        EXPECT_EQ(truncated(ICON_FA_TRASH " Delete the selected object", 1),
                  std::string(ICON_FA_TRASH) + "..");
    }

    TEST_F(LabelTests, AZeroByteInsideTheTextDoesNotHang)
    {
        ImGui::GetStyle().ItemSpacing.x = 100; // makes the truncation run past the zero byte
        const std::string text = std::string("before") + '\0' + "after";
        const auto shown = truncated(text, 20);
        EXPECT_TRUE(shown.starts_with("before"));
    }

    TEST_F(LabelTests, BrokenUtf8DoesNotHangOrReadPastTheEnd)
    {
        for (const std::string_view text :
             { std::string_view("\xEF\x87 broken lead in the middle of a text"),
               std::string_view("\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80"),
               std::string_view("text that ends with a cut character \xEF\x87"),
               std::string_view("\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE\xFF\xFE") })
        {
            for (const float width : { 1.f, 20.f, 60.f })
            {
                const auto shown = truncated(text, width);
                if (shown.ends_with(gEllipsis))
                {
                    const auto kept = shown.substr(0, shown.size() - gEllipsis.size());
                    EXPECT_TRUE(text.starts_with(kept));
                }
                else
                {
                    EXPECT_EQ(shown, text);
                }
            }
        }
    }
} // namespace
