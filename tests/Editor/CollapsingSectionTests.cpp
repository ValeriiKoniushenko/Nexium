// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/CollapsingSection.h"
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/Misc.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <array>

using namespace NX::Gui;

namespace
{
    /// A row that records where and how often it was drawn.
    class Row : public Widget
    {
    public:
        Row()
            : Widget("Row"_atom)
        {
        }

        [[nodiscard]] float getWidth() const override { return 10.f; }
        [[nodiscard]] float getHeight() const override { return 20.f; }
        void setWidth(float /*newWidth*/) override {}
        void setHeight(float /*newHeight*/) override {}

        glm::vec2 position = glm::vec2(-1.f);
        int draws = 0;

    protected:
        void onDraw() override
        {
            position = ImGui::GetCursorPos();
            ++draws;
            ImGui::Dummy(glm::vec2(10.f, 20.f));
        }
    };

    class CollapsingSectionTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        /// Draws the widget the way the editor windows do; returns the height it took.
        static float draw(Widget& widget)
        {
            const float before = ImGui::GetCursorPosY();
            widget.tick(0.f);
            return ImGui::GetCursorPosY() - before;
        }

        /// Clicks the header of the section that is drawn at `top`.
        static void clickHeader(Widget& root, float top)
        {
            const float header = top + ImGui::GetStyle().ItemSpacing.y * 2.f;
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(100.f, header + ImGui::GetFrameHeight() / 2.f);
            for (const bool isDown : { false, true, false })
            {
                io.AddMouseButtonEvent(ImGuiMouseButton_Left, isDown);
                nextFrame();
                root.tick(0.f);
            }
            nextFrame();
        }
    };

    TEST_F(CollapsingSectionTests, IsOpenByDefaultAndDrawsItsRows)
    {
        CollapsingSection section("Global"_atom);
        const auto* row = section.addChildComponent<Row>();

        draw(section);

        EXPECT_TRUE(section.isOpen());
        EXPECT_EQ(row->draws, 1);
        EXPECT_EQ(section.getTitle(), "Global");
    }

    TEST_F(CollapsingSectionTests, StartsClosedWithoutTheDefaultOpenFlag)
    {
        CollapsingSection section("Global"_atom, ImGuiTreeNodeFlags_None);
        const auto* row = section.addChildComponent<Row>();
        EXPECT_FALSE(section.isOpen());

        draw(section);

        EXPECT_FALSE(section.isOpen());
        EXPECT_EQ(row->draws, 0);
    }

    TEST_F(CollapsingSectionTests, ClickingTheHeaderClosesAndOpensIt)
    {
        CollapsingSection section("Global"_atom);
        const auto* row = section.addChildComponent<Row>();
        const float top = ImGui::GetCursorPosY();
        draw(section);

        clickHeader(section, top);
        const int draws = row->draws;
        draw(section);
        EXPECT_FALSE(section.isOpen());
        EXPECT_EQ(row->draws, draws);
        nextFrame();

        clickHeader(section, top);
        draw(section);
        EXPECT_TRUE(section.isOpen());
        EXPECT_GT(row->draws, draws);
    }

    // Editor windows clear their layouts in onClose() and fill them again in onOpen().
    TEST_F(CollapsingSectionTests, StaysClosedWhenItsRowsAreReplaced)
    {
        CollapsingSection section("Global"_atom);
        section.addChildComponent<Row>();
        const float top = ImGui::GetCursorPosY();
        draw(section);
        clickHeader(section, top);

        section.removeAllChildren();
        const auto* row = section.addChildComponent<Row>();
        draw(section);

        EXPECT_FALSE(section.isOpen());
        EXPECT_EQ(row->draws, 0);
    }

    // The asset editor creates its adapters, and so their sections, every time it opens.
    TEST_F(CollapsingSectionTests, StaysClosedWhenItIsCreatedAgain)
    {
        const float top = ImGui::GetCursorPosY();
        {
            CollapsingSection section("Global"_atom);
            section.addChildComponent<Row>();
            draw(section);
            clickHeader(section, top);
            ASSERT_FALSE(section.isOpen());
        }

        CollapsingSection section("Global"_atom);
        const auto* row = section.addChildComponent<Row>();
        draw(section);

        EXPECT_FALSE(section.isOpen());
        EXPECT_EQ(row->draws, 0);
    }

    TEST_F(CollapsingSectionTests, AnIdSuffixTellsSectionsWithTheSameTitleApart)
    {
        VerticalLayout root;
        auto* first = root.addChildComponent<CollapsingSection>("Global##first"_atom);
        auto* second = root.addChildComponent<CollapsingSection>("Global##second"_atom);
        first->addChildComponent<Row>();
        second->addChildComponent<Row>();
        const float top = ImGui::GetCursorPosY();
        draw(root);

        clickHeader(root, top);

        EXPECT_FALSE(first->isOpen());
        EXPECT_TRUE(second->isOpen());
    }

    TEST_F(CollapsingSectionTests, HeightIsTheSpaceItTakes)
    {
        const float spacing = ImGui::GetStyle().ItemSpacing.y;
        for (const auto flags : { ImGuiTreeNodeFlags_DefaultOpen, ImGuiTreeNodeFlags_None })
        {
            for (const int rows : { 0, 1, 3 })
            {
                for (const auto align : { Align::Top, Align::Center, Align::Bottom })
                {
                    CollapsingSection section("Global"_atom, flags);
                    section.setPaddings(3.f, 3.f, 5.f, 7.f);
                    section.setVerticalAlign(align);
                    for (int i = 0; i < rows; ++i)
                    {
                        section.addChildComponent<Row>();
                    }

                    const float taken = draw(section);

                    EXPECT_FLOAT_EQ(taken, section.getHeight() + spacing)
                        << "flags=" << flags << " rows=" << rows
                        << " align=" << static_cast<int>(align);
                    nextFrame();
                }
            }
        }
    }

    TEST_F(CollapsingSectionTests, HiddenRowsTakeNoSpace)
    {
        CollapsingSection empty("Global"_atom);
        CollapsingSection hidden("Global"_atom);
        hidden.addChildComponent<Row>()->setEnabled(false);

        EXPECT_FLOAT_EQ(draw(hidden), draw(empty));
        EXPECT_FLOAT_EQ(hidden.getHeight(), empty.getHeight());
    }

    TEST_F(CollapsingSectionTests, FlexHeightRowFillsTheHeightOfTheRowsOnly)
    {
        CollapsingSection section("Global"_atom);
        section.setHeight(100.f);
        section.addChildComponent<Row>();
        auto* filler = section.addChildComponent<VerticalLayout>();
        filler->setFlex(Flex::FlexWidthAndHeight);

        draw(section);

        EXPECT_FLOAT_EQ(filler->getHeight(), 100.f - 20.f - ImGui::GetStyle().ItemSpacing.y);
    }

    // The replacement for `if (Gui::CollapsingHeader(...)) { layout.tick(delta); }`.
    TEST_F(CollapsingSectionTests, LooksLikeAHeaderFollowedByALayout)
    {
        std::array<const Row*, 2> expected{};
        VerticalLayout layout;
        for (auto& row : expected)
        {
            row = layout.addChildComponent<Row>();
        }
        const float top = ImGui::GetCursorPosY();
        if (CollapsingHeader("Global", ImGuiTreeNodeFlags_DefaultOpen))
        {
            layout.tick(0.f);
        }
        const float expectedHeight = ImGui::GetCursorPosY() - top;
        nextFrame();

        std::array<const Row*, 2> actual{};
        CollapsingSection section("Global"_atom);
        for (auto& row : actual)
        {
            row = section.addChildComponent<Row>();
        }
        const float height = draw(section);

        EXPECT_FLOAT_EQ(height, expectedHeight);
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            EXPECT_EQ(actual[i]->position, expected[i]->position) << "row " << i;
        }
    }

    TEST_F(CollapsingSectionTests, NestsInALayoutAndPushesTheNextWidgetDown)
    {
        VerticalLayout root;
        auto* outer = root.addChildComponent<CollapsingSection>("Outer"_atom);
        auto* inner = outer->addChildComponent<CollapsingSection>("Inner"_atom);
        const auto* row = inner->addChildComponent<Row>();
        const auto* next = root.addChildComponent<Row>();
        const float spacing = ImGui::GetStyle().ItemSpacing.y;
        const float top = ImGui::GetCursorPosY();

        draw(root);

        EXPECT_EQ(row->draws, 1);
        EXPECT_TRUE(inner->isOpen());
        EXPECT_FLOAT_EQ(next->position.y, top + outer->getHeight() + spacing);
        EXPECT_FLOAT_EQ(next->position.y, row->position.y + 20.f + spacing);
    }

    // attachChild() stores a copy of the widget.
    TEST_F(CollapsingSectionTests, ACopyKeepsTheTitleTheStateAndItsOwnRows)
    {
        auto* section = new CollapsingSection("Global"_atom, ImGuiTreeNodeFlags_None);
        const CollapsingSection::Ptr original(section);
        section->addChildComponent<Label>()->setText("Row"_atom);
        VerticalLayout root;

        auto* copy = root.attachChild(original)->castTo<CollapsingSection>();
        section->removeAllChildren();
        draw(root);

        EXPECT_EQ(copy->getTitle(), "Global");
        EXPECT_FALSE(copy->isOpen());
        EXPECT_EQ(copy->getChildrenCount(), 1u);
    }
} // namespace
