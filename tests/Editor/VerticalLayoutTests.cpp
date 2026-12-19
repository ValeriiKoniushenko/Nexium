// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <array>
#include <cfenv>
#include <cmath>
#include <numeric>
#include <optional>
#include <vector>

using namespace NX::Gui;

namespace
{
    constexpr float gSpacing = 6.f; // ItemSpacing.y of ImGuiFrameTest
    constexpr float gTolerance = 0.01f;

    /// A box of a fixed size that records where it was drawn.
    class Box : public Widget
    {
    public:
        explicit Box(float height = 20.f, Flex flex = Flex::Fixed)
            : Widget("Box"_atom),
              _size(10.f, height)
        {
            setFlex(flex);
        }

        [[nodiscard]] float getWidth() const override { return _size.x; }
        [[nodiscard]] float getHeight() const override { return _size.y; }
        void setWidth(float value) override { _size.x = value; }
        void setHeight(float value) override { _size.y = value; }

        float left = -1.f;
        float top = -1.f;
        int draws = 0;

        [[nodiscard]] float right() const { return left + _size.x; }
        [[nodiscard]] float bottom() const { return top + _size.y; }

    protected:
        void onDraw() override
        {
            left = ImGui::GetCursorPosX();
            top = ImGui::GetCursorPosY();
            ++draws;
            ImGui::Dummy(_size);
        }

    private:
        glm::vec2 _size;
    };

    /// Reports "as wide as the window", like Gui::Separator.
    class Line : public Box
    {
    public:
        using Box::Box;
        [[nodiscard]] float getWidth() const override { return -1.f; }
    };

    struct Paddings
    {
        float left = 0.f;
        float right = 0.f;
        float top = 0.f;
        float bottom = 0.f;
    };

    class VerticalLayoutTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        static void setPaddings(Layout& layout, const Paddings& p)
        {
            layout.setPaddings(p.left, p.right, p.top, p.bottom);
        }

        static Box* addFlex(VerticalLayout& column)
        {
            return column.addChildComponent<Box>(20.f, Flex::FlexHeight);
        }

        /// Draws the column at the current cursor and returns the cursor's y before the draw.
        static float draw(VerticalLayout& column)
        {
            column.initialize();
            const float origin = ImGui::GetCursorPosY();
            column.unhandledDraw();
            return origin;
        }

        /// Children may touch or have gaps, but never overlap.
        static void expectNoOverlap(const std::vector<Box*>& boxes)
        {
            for (std::size_t i = 1; i < boxes.size(); ++i)
            {
                EXPECT_GE(boxes[i]->top, boxes[i - 1]->bottom() - gTolerance) << "child " << i;
            }
        }
    };

    // ============================================================================
    //  Pins: layouts that were right before the padding/SpaceBetween fixes and must
    //  stay as they were.
    // ============================================================================

    TEST_F(VerticalLayoutTests, TopAlignedChildrenAreStackedWithItemSpacing)
    {
        VerticalLayout column;
        auto* first = column.addChildComponent<Box>(20.f);
        auto* second = column.addChildComponent<Box>(30.f);
        auto* third = column.addChildComponent<Box>(40.f);

        const float origin = draw(column);

        EXPECT_FLOAT_EQ(first->top, origin);
        EXPECT_FLOAT_EQ(second->top, origin + 20 + gSpacing);
        EXPECT_FLOAT_EQ(third->top, origin + 50 + (2 * gSpacing));
        EXPECT_FLOAT_EQ(column.getHeight(), 90 + (2 * gSpacing));
    }

    TEST_F(VerticalLayoutTests, PaddingIsAddedAroundContentOfAutoHeight)
    {
        VerticalLayout column;
        setPaddings(column, { .left = 1, .right = 2, .top = 10, .bottom = 25 });
        auto* first = column.addChildComponent<Box>(20.f);
        auto* last = column.addChildComponent<Box>(30.f);

        const float origin = draw(column);

        EXPECT_FLOAT_EQ(column.getHeight(), 10 + 20 + gSpacing + 30 + 25);
        EXPECT_FLOAT_EQ(first->top, origin + 10);
        EXPECT_FLOAT_EQ(last->bottom(), origin + column.getHeight() - 25);
    }

    TEST_F(VerticalLayoutTests, UnpaddedFlexChildrenFillTheHeightLeftByFixedOnes)
    {
        for (int fixedCount = 1; fixedCount <= 4; ++fixedCount)
        {
            for (int flexCount = 1; flexCount <= 3; ++flexCount)
            {
                SCOPED_TRACE(::testing::Message()
                             << fixedCount << " fixed, " << flexCount << " flex");
                const float gaps = gSpacing * static_cast<float>(fixedCount + flexCount - 1);
                const float height = (20.f * static_cast<float>(fixedCount)) + gaps
                                     + (40.f * static_cast<float>(flexCount));
                VerticalLayout column;
                column.setHeight(height);
                std::vector<Box*> boxes;
                for (int i = 0; i < fixedCount; ++i)
                {
                    boxes.push_back(column.addChildComponent<Box>(20.f));
                }
                for (int i = 0; i < flexCount; ++i)
                {
                    boxes.push_back(addFlex(column));
                }

                const float origin = draw(column);

                for (int i = 0; i < flexCount; ++i)
                {
                    EXPECT_NEAR(boxes[fixedCount + i]->getHeight(), 40, gTolerance);
                }
                EXPECT_NEAR(boxes.front()->top, origin, gTolerance);
                EXPECT_NEAR(boxes.back()->bottom(), origin + height, gTolerance);
                expectNoOverlap(boxes);
            }
        }
    }

    // ImGui moves the cursor to a whole pixel after every item, so fractional heights lose less
    // than a pixel per child. They never reach past the end of the column.
    TEST_F(VerticalLayoutTests, FractionalFlexHeightsLoseLessThanAPixelPerChild)
    {
        for (int flexCount = 1; flexCount <= 7; ++flexCount)
        {
            SCOPED_TRACE(flexCount);
            VerticalLayout column;
            column.setHeight(401);
            std::vector<Box*> boxes = { column.addChildComponent<Box>(20.f) };
            for (int i = 0; i < flexCount; ++i)
            {
                boxes.push_back(addFlex(column));
            }

            const float origin = draw(column);

            EXPECT_LE(boxes.back()->bottom(), origin + 401 + gTolerance);
            EXPECT_GT(boxes.back()->bottom(), origin + 401 - static_cast<float>(flexCount));
            expectNoOverlap(boxes);
        }
    }

    // The three search pop-ups: a root column that fills the window, without padding, with a
    // list taking the height left by the rows around it.
    TEST_F(VerticalLayoutTests, SearchPopUpShapeKeepsItsListHeight)
    {
        VerticalLayout column;
        column.setHorizontalAlign(Align::Center);
        column.setFlex(Flex::FlexWidthAndHeight);
        auto* name = column.addChildComponent<Box>(19.f);
        auto* filter = column.addChildComponent<Box>(19.f);
        auto* list = column.addChildComponent<Box>(150.f, Flex::FlexWidthAndHeight);
        auto* separator = column.addChildComponent<Box>(1.f);
        auto* buttons = column.addChildComponent<Box>(19.f);
        const float available = ImGui::GetContentRegionAvail().y;

        const float origin = draw(column);

        EXPECT_NEAR(list->getHeight(), available - 58 - (4 * gSpacing), gTolerance);
        EXPECT_NEAR(name->top, origin, gTolerance);
        EXPECT_NEAR(buttons->bottom(), origin + available, gTolerance);
        expectNoOverlap({ name, filter, list, separator, buttons });
    }

    // Equal paddings on all sides hid the wrong padding term, so they must not move.
    TEST_F(VerticalLayoutTests, UniformPaddingKeepsFlexHeight)
    {
        VerticalLayout column;
        column.setHeight(300);
        setPaddings(column, { .left = 8, .right = 8, .top = 8, .bottom = 8 });
        auto* fixed = column.addChildComponent<Box>(20.f);
        auto* flex = addFlex(column);

        const float origin = draw(column);

        EXPECT_NEAR(flex->getHeight(), 300 - 20 - gSpacing, gTolerance);
        EXPECT_NEAR(fixed->top, origin + 8, gTolerance);
        EXPECT_NEAR(flex->bottom(), origin + 8 + 300, gTolerance);
    }

    TEST_F(VerticalLayoutTests, DisabledChildrenDoNotReserveFlexHeight)
    {
        VerticalLayout column;
        column.setHeight(300);
        column.addChildComponent<Box>(50.f)->setEnabled(false);
        auto* fixed = column.addChildComponent<Box>(20.f);
        column.addChildComponent<Box>(50.f, Flex::FlexHeight)->setEnabled(false);
        auto* flex = addFlex(column);
        column.addChildComponent<Box>(50.f)->setEnabled(false);

        const float origin = draw(column);

        EXPECT_NEAR(fixed->top, origin, gTolerance);
        EXPECT_NEAR(flex->getHeight(), 300 - 20 - gSpacing, gTolerance);
        EXPECT_NEAR(flex->bottom(), origin + 300, gTolerance);
    }

    TEST_F(VerticalLayoutTests, FlexHeightIsNeverNegative)
    {
        VerticalLayout column;
        column.setHeight(30);
        column.addChildComponent<Box>(100.f);
        auto* flex = addFlex(column);

        draw(column);

        EXPECT_FLOAT_EQ(flex->getHeight(), 0);
    }

    TEST_F(VerticalLayoutTests, WidthFlexDoesNotChangeHeights)
    {
        VerticalLayout column;
        column.setWidth(200);
        column.setHeight(300);
        setPaddings(column, { .left = 10, .right = 20, .top = 3, .bottom = 4 });
        auto* wide = column.addChildComponent<Box>(20.f, Flex::FlexWidth);

        draw(column);

        EXPECT_FLOAT_EQ(wide->getWidth(), 170);
        EXPECT_FLOAT_EQ(wide->getHeight(), 20);
    }

    TEST_F(VerticalLayoutTests, BottomAndCenterAlignmentOffsetTheWholeStack)
    {
        for (auto align : { Align::Bottom, Align::Center })
        {
            VerticalLayout column;
            column.setHeight(200);
            column.setVerticalAlign(align);
            auto* first = column.addChildComponent<Box>(20.f);
            auto* last = column.addChildComponent<Box>(30.f);

            const float origin = draw(column);

            const float free = 200 - 50 - gSpacing;
            EXPECT_NEAR(first->top, origin + (align == Align::Bottom ? free : free / 2),
                        gTolerance);
            EXPECT_NEAR(last->top, first->bottom() + gSpacing, gTolerance);
        }
    }

    TEST_F(VerticalLayoutTests, CustomSpacingSeparatesChildren)
    {
        VerticalLayout column;
        column.setSpacing(15);
        auto* first = column.addChildComponent<Box>(20.f);
        auto* last = column.addChildComponent<Box>(20.f);

        draw(column);

        EXPECT_NEAR(last->top, first->bottom() + 15, gTolerance);
        EXPECT_FLOAT_EQ(column.getHeight(), 55);
    }

    TEST_F(VerticalLayoutTests, SpaceBetweenSpreadsVisibleChildrenOverTheHeight)
    {
        for (int count = 2; count <= 5; ++count)
        {
            SCOPED_TRACE(count);
            constexpr float gap = 35.f;
            const float height
                = (20.f * static_cast<float>(count)) + (gap * static_cast<float>(count - 1));
            VerticalLayout column;
            column.setHeight(height);
            column.setVerticalAlign(Align::SpaceBetween);
            std::vector<Box*> boxes;
            for (int i = 0; i < count; ++i)
            {
                boxes.push_back(column.addChildComponent<Box>(20.f));
            }

            const float origin = draw(column);

            for (int i = 0; i < count; ++i)
            {
                EXPECT_NEAR(boxes[i]->top, origin + (static_cast<float>(i) * (20 + gap)),
                            gTolerance);
            }
            EXPECT_NEAR(boxes.back()->bottom(), origin + height, gTolerance);
        }
    }

    TEST_F(VerticalLayoutTests, TheCursorEndsBelowTheColumn)
    {
        for (auto align : { Align::Top, Align::Bottom, Align::Center, Align::SpaceBetween })
        {
            VerticalLayout column;
            column.setHeight(100);
            column.setVerticalAlign(align);
            setPaddings(column, { .top = 5, .bottom = 7 });
            column.addChildComponent<Box>(20.f);
            column.addChildComponent<Box>(20.f);

            const float origin = draw(column);

            EXPECT_NEAR(ImGui::GetCursorPosY(), origin + 112 + gSpacing, gTolerance);
        }
    }

    // ============================================================================
    //  Flex height and padding
    // ============================================================================

    TEST_F(VerticalLayoutTests, FlexHeightSubtractsTopAndBottomPadding)
    {
        VerticalLayout column;
        column.setFlex(Flex::FlexWidthAndHeight);
        setPaddings(column, { .top = 10, .bottom = 30 });
        auto* fixed = column.addChildComponent<Box>(20.f);
        auto* flex = addFlex(column);
        const float available = ImGui::GetContentRegionAvail().y;

        const float origin = draw(column);

        EXPECT_NEAR(flex->getHeight(), available - 40 - 20 - gSpacing, gTolerance);
        EXPECT_NEAR(fixed->top, origin + 10, gTolerance);
        EXPECT_NEAR(flex->bottom(), origin + available - 30, gTolerance);
    }

    TEST_F(VerticalLayoutTests, LeftAndRightPaddingDoNotChangeFlexHeight)
    {
        for (const auto& p : { Paddings{ .left = 50 }, Paddings{ .right = 50 },
                               Paddings{ .left = 20, .right = 70 } })
        {
            SCOPED_TRACE(::testing::Message() << "left " << p.left << ", right " << p.right);
            VerticalLayout column;
            column.setHeight(300);
            setPaddings(column, p);
            column.addChildComponent<Box>(20.f);
            auto* flex = addFlex(column);

            const float origin = draw(column);

            EXPECT_NEAR(flex->getHeight(), 300 - 20 - gSpacing, gTolerance);
            EXPECT_NEAR(flex->bottom(), origin + 300, gTolerance);
        }
    }

    // Whatever the paddings and the mix of children are, the stack fills exactly the area inside
    // the paddings.
    TEST_F(VerticalLayoutTests, FlexColumnFillsTheAreaInsideAnyPadding)
    {
        constexpr std::array<float, 4> values = { 0.f, 3.f, 11.f, 40.f };
        for (const float left : values)
        {
            for (const float right : values)
            {
                for (const float top : values)
                {
                    for (const float bottom : values)
                    {
                        for (int flexCount = 1; flexCount <= 3; ++flexCount)
                        {
                            SCOPED_TRACE(::testing::Message()
                                         << "l" << left << " r" << right << " t" << top << " b"
                                         << bottom << " flex " << flexCount);
                            ImGui::SetCursorPosY(20);
                            // 20 and 15 are the fixed children; 40 is what each flex one gets.
                            const float height = 35 + (gSpacing * static_cast<float>(flexCount + 1))
                                                 + (40.f * static_cast<float>(flexCount));
                            VerticalLayout column;
                            column.setHeight(height);
                            setPaddings(column, { left, right, top, bottom });
                            std::vector<Box*> boxes = { column.addChildComponent<Box>(20.f) };
                            for (int i = 0; i < flexCount; ++i)
                            {
                                boxes.push_back(addFlex(column));
                            }
                            boxes.push_back(column.addChildComponent<Box>(15.f));

                            const float origin = draw(column);

                            ASSERT_NEAR(boxes.front()->top, origin + top, gTolerance);
                            for (int i = 1; i <= flexCount; ++i)
                            {
                                ASSERT_NEAR(boxes[i]->getHeight(), 40, gTolerance);
                            }
                            ASSERT_NEAR(boxes.back()->bottom(), origin + top + height, gTolerance);
                            ASSERT_NEAR(column.getHeight(), height + top + bottom, gTolerance);
                            expectNoOverlap(boxes);
                        }
                    }
                }
            }
        }
    }

    // A nested column without its own height measures its children, then gives them that height
    // back. A padding that is added but not subtracted makes it grow (or shrink) every frame.
    TEST_F(VerticalLayoutTests, AutoHeightFlexColumnKeepsItsHeightAcrossFrames)
    {
        for (const auto& p : { Paddings{}, Paddings{ .left = 9, .right = 9, .top = 9, .bottom = 9 },
                               Paddings{ .top = 12 }, Paddings{ .bottom = 12 },
                               Paddings{ .left = 12 }, Paddings{ .right = 12 } })
        {
            SCOPED_TRACE(::testing::Message()
                         << "l" << p.left << " r" << p.right << " t" << p.top << " b" << p.bottom);
            VerticalLayout outer;
            auto* inner = outer.addChildComponent<VerticalLayout>();
            setPaddings(*inner, p);
            inner->addChildComponent<Box>(20.f);
            auto* flex = inner->addChildComponent<Box>(60.f, Flex::FlexHeight);

            draw(outer);
            const float height = inner->getHeight();
            for (int frame = 0; frame < 5; ++frame)
            {
                nextFrame();
                draw(outer);
            }

            EXPECT_NEAR(flex->getHeight(), 60, gTolerance);
            EXPECT_NEAR(inner->getHeight(), height, gTolerance);
        }
    }

    // ============================================================================
    //  SpaceBetween
    // ============================================================================

    class SpaceBetweenTests : public VerticalLayoutTests
    {
    protected:
        static void makeSpaceBetween(VerticalLayout& column, float height)
        {
            column.setHeight(height);
            column.setVerticalAlign(Align::SpaceBetween);
        }

        /// Draws and reports whether the layout code divided by zero or produced a NaN.
        static float drawCheckingMath(VerticalLayout& column)
        {
            column.initialize();
            std::feclearexcept(FE_ALL_EXCEPT);
            const float origin = draw(column);
#if !defined(__clang__) || !defined(__OPTIMIZE__)
            // An optimizing Clang divides before the check that guards the division and drops the
            // result. That raises the flags too, so there they tell nothing.
            EXPECT_EQ(std::fetestexcept(FE_DIVBYZERO | FE_INVALID), 0);
#endif
            EXPECT_TRUE(std::isfinite(ImGui::GetCursorPosY()));
            return origin;
        }
    };

    TEST_F(SpaceBetweenTests, OneChildStaysAtTheTopWithoutDividingByZero)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 300);
        auto* only = column.addChildComponent<Box>(20.f);

        const float origin = drawCheckingMath(column);

        EXPECT_FLOAT_EQ(only->top, origin);
        EXPECT_NEAR(ImGui::GetCursorPosY(), origin + 300 + gSpacing, gTolerance);
    }

    // A column that fills its window measures itself from the cursor. An infinite gap used to
    // move the cursor, and everything drawn after the column, out of the window.
    TEST_F(SpaceBetweenTests, OneChildInAWindowFillingColumnKeepsTheCursorInTheWindow)
    {
        std::array<float, 2> cursors = {};
        std::size_t i = 0;
        for (auto align : { Align::Top, Align::SpaceBetween })
        {
            nextFrame();
            VerticalLayout column;
            column.setFlex(Flex::FlexWidthAndHeight);
            column.setVerticalAlign(align);
            column.addChildComponent<Box>(20.f);
            draw(column);
            cursors.at(i++) = ImGui::GetCursorPosY();
        }

        EXPECT_FLOAT_EQ(cursors[1], cursors[0]);
    }

    TEST_F(SpaceBetweenTests, OneChildFillingTheHeightDoesNotProduceNaN)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 20);
        auto* only = column.addChildComponent<Box>(20.f);

        const float origin = drawCheckingMath(column);

        EXPECT_FLOAT_EQ(only->top, origin);
    }

    TEST_F(SpaceBetweenTests, OneVisibleChildAmongDisabledOnesStaysAtTheTop)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 300);
        column.addChildComponent<Box>(20.f)->setEnabled(false);
        auto* only = column.addChildComponent<Box>(20.f);
        column.addChildComponent<Box>(20.f)->setEnabled(false);

        const float origin = drawCheckingMath(column);

        EXPECT_FLOAT_EQ(only->top, origin);
    }

    TEST_F(SpaceBetweenTests, ColumnsWithNothingVisibleDrawNothing)
    {
        VerticalLayout empty;
        makeSpaceBetween(empty, 300);
        drawCheckingMath(empty);

        VerticalLayout disabled;
        makeSpaceBetween(disabled, 300);
        auto* hidden = disabled.addChildComponent<Box>(20.f);
        hidden->setEnabled(false);
        drawCheckingMath(disabled);
        EXPECT_EQ(hidden->draws, 0);
    }

    TEST_F(SpaceBetweenTests, DisabledChildrenDoNotTakeAGap)
    {
        // Every position of the disabled child, the first and the last included.
        for (std::size_t disabled = 0; disabled < 4; ++disabled)
        {
            SCOPED_TRACE(disabled);
            VerticalLayout column;
            makeSpaceBetween(column, 300);
            std::vector<Box*> visible;
            for (std::size_t i = 0; i < 4; ++i)
            {
                auto* box = column.addChildComponent<Box>(20.f);
                if (i == disabled)
                {
                    box->setEnabled(false);
                }
                else
                {
                    visible.push_back(box);
                }
            }

            const float origin = drawCheckingMath(column);

            EXPECT_NEAR(visible[0]->top, origin, gTolerance);
            EXPECT_NEAR(visible[1]->top, origin + 140, gTolerance);
            EXPECT_NEAR(visible[2]->bottom(), origin + 300, gTolerance);
        }
    }

    TEST_F(SpaceBetweenTests, ChildrenStayInsideThePadding)
    {
        for (const auto& p : { Paddings{ .top = 10 }, Paddings{ .bottom = 30 },
                               Paddings{ .left = 5, .right = 15, .top = 10, .bottom = 30 } })
        {
            SCOPED_TRACE(::testing::Message() << "t" << p.top << " b" << p.bottom);
            VerticalLayout column;
            makeSpaceBetween(column, 300);
            setPaddings(column, p);
            auto* first = column.addChildComponent<Box>(20.f);
            auto* middle = column.addChildComponent<Box>(20.f);
            auto* last = column.addChildComponent<Box>(20.f);

            const float origin = drawCheckingMath(column);

            EXPECT_NEAR(first->top, origin + p.top, gTolerance);
            EXPECT_NEAR(middle->top, origin + p.top + 140, gTolerance);
            EXPECT_NEAR(last->bottom(), origin + p.top + 300, gTolerance);
            EXPECT_NEAR(last->bottom(), origin + column.getHeight() - p.bottom, gTolerance);
        }
    }

    TEST_F(SpaceBetweenTests, ChildrenThatFillTheHeightExactlyTouch)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 60);
        auto* first = column.addChildComponent<Box>(20.f);
        auto* middle = column.addChildComponent<Box>(20.f);
        auto* last = column.addChildComponent<Box>(20.f);

        const float origin = drawCheckingMath(column);

        EXPECT_NEAR(first->top, origin, gTolerance);
        EXPECT_NEAR(middle->top, origin + 20, gTolerance);
        EXPECT_NEAR(last->top, origin + 40, gTolerance);
    }

    TEST_F(SpaceBetweenTests, AutoHeightLooksLikeATopAlignedStack)
    {
        VerticalLayout column;
        column.setVerticalAlign(Align::SpaceBetween);
        setPaddings(column, { .top = 10, .bottom = 30 });
        auto* first = column.addChildComponent<Box>(20.f);
        auto* middle = column.addChildComponent<Box>(20.f);
        auto* last = column.addChildComponent<Box>(20.f);

        const float origin = drawCheckingMath(column);

        EXPECT_NEAR(first->top, origin + 10, gTolerance);
        EXPECT_NEAR(middle->top, first->bottom() + gSpacing, gTolerance);
        EXPECT_NEAR(last->top, middle->bottom() + gSpacing, gTolerance);
    }

    TEST_F(SpaceBetweenTests, FlexChildTakesTheFreeHeightInstead)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 300);
        setPaddings(column, { .left = 4, .right = 25, .top = 10, .bottom = 30 });
        auto* first = column.addChildComponent<Box>(20.f);
        auto* flex = addFlex(column);
        auto* last = column.addChildComponent<Box>(20.f);

        const float origin = drawCheckingMath(column);

        EXPECT_NEAR(first->top, origin + 10, gTolerance);
        EXPECT_NEAR(flex->top, first->bottom() + gSpacing, gTolerance);
        EXPECT_NEAR(flex->getHeight(), 300 - 40 - (2 * gSpacing), gTolerance);
        EXPECT_NEAR(last->bottom(), origin + 310, gTolerance);
    }

    TEST_F(SpaceBetweenTests, PositionsFollowChildrenBeingToggledBetweenFrames)
    {
        VerticalLayout column;
        makeSpaceBetween(column, 300);
        std::array<Box*, 3> boxes
            = { column.addChildComponent<Box>(20.f), column.addChildComponent<Box>(20.f),
                column.addChildComponent<Box>(20.f) };
        for (const int visibleCount : { 3, 2, 1, 2, 3 })
        {
            SCOPED_TRACE(visibleCount);
            for (int i = 0; i < 3; ++i)
            {
                boxes[i]->setEnabled(i < visibleCount);
            }
            nextFrame();

            const float origin = drawCheckingMath(column);

            EXPECT_NEAR(boxes[0]->top, origin, gTolerance);
            if (visibleCount > 1)
            {
                EXPECT_NEAR(boxes[visibleCount - 1]->bottom(), origin + 300, gTolerance);
            }
        }
    }

    // ============================================================================
    //  Rule 1: fixed heights, flex heights and the gaps add up to the content height
    // ============================================================================

    TEST_F(VerticalLayoutTests, OnlyFlexChildrenFillTheWholeHeight)
    {
        for (int flexCount = 1; flexCount <= 4; ++flexCount)
        {
            for (const auto& p : { Paddings{}, Paddings{ .top = 11, .bottom = 40 } })
            {
                SCOPED_TRACE(::testing::Message() << flexCount << " flex, top padding " << p.top);
                const float height = (40.f * static_cast<float>(flexCount))
                                     + (gSpacing * static_cast<float>(flexCount - 1));
                VerticalLayout column;
                column.setHeight(height);
                setPaddings(column, p);
                std::vector<Box*> boxes;
                for (int i = 0; i < flexCount; ++i)
                {
                    boxes.push_back(addFlex(column));
                }

                const float origin = draw(column);

                for (const auto* box : boxes)
                {
                    EXPECT_NEAR(box->getHeight(), 40, gTolerance);
                }
                EXPECT_NEAR(boxes.front()->top, origin + p.top, gTolerance);
                EXPECT_NEAR(boxes.back()->bottom(), origin + p.top + height, gTolerance);
            }
        }
    }

    TEST_F(VerticalLayoutTests, OneFlexChildFillsAWindowFillingColumn)
    {
        VerticalLayout column;
        column.setFlex(Flex::FlexWidthAndHeight);
        auto* flex = addFlex(column);
        const float available = ImGui::GetContentRegionAvail().y;

        draw(column);

        EXPECT_NEAR(flex->getHeight(), available, gTolerance);
    }

    TEST_F(VerticalLayoutTests, TheOnlyVisibleFlexChildFillsTheHeight)
    {
        VerticalLayout column;
        column.setHeight(300);
        column.addChildComponent<Box>(50.f)->setEnabled(false);
        auto* flex = addFlex(column);
        addFlex(column)->setEnabled(false);

        const float origin = draw(column);

        EXPECT_NEAR(flex->top, origin, gTolerance);
        EXPECT_NEAR(flex->getHeight(), 300, gTolerance);
    }

    TEST_F(VerticalLayoutTests, FlexHeightsFollowChildrenBeingToggledBetweenFrames)
    {
        VerticalLayout column;
        column.setHeight(132);
        const std::array<Box*, 3> boxes = { addFlex(column), addFlex(column), addFlex(column) };
        for (const int visibleCount : { 3, 2, 1, 2, 3 })
        {
            SCOPED_TRACE(visibleCount);
            for (int i = 0; i < 3; ++i)
            {
                boxes[i]->setEnabled(i < visibleCount);
            }
            nextFrame();

            const float origin = draw(column);

            const float expected = (132 - (gSpacing * static_cast<float>(visibleCount - 1)))
                                   / static_cast<float>(visibleCount);
            for (int i = 0; i < visibleCount; ++i)
            {
                EXPECT_NEAR(boxes[i]->getHeight(), expected, gTolerance);
            }
            EXPECT_NEAR(boxes[visibleCount - 1]->bottom(), origin + 132, gTolerance);
        }
    }

    // Such a column measures its children and gives them the measured height back. It used to
    // lose a gap on every frame until nothing was left.
    TEST_F(VerticalLayoutTests, AutoHeightColumnOfFlexChildrenDoesNotShrink)
    {
        for (const auto& heights : { std::vector<float>{ 60 }, std::vector<float>{ 30, 90 },
                                     std::vector<float>{ 20, 60, 100 } })
        {
            SCOPED_TRACE(heights.size());
            VerticalLayout outer;
            auto* inner = outer.addChildComponent<VerticalLayout>();
            setPaddings(*inner, { .top = 5, .bottom = 9 });
            std::vector<Box*> boxes;
            for (const float height : heights)
            {
                boxes.push_back(inner->addChildComponent<Box>(height, Flex::FlexHeight));
            }
            const float expected = (60.f * static_cast<float>(heights.size()))
                                   + (gSpacing * static_cast<float>(heights.size() - 1)) + 14;

            for (int frame = 0; frame < 20; ++frame)
            {
                nextFrame();
                draw(outer);
                ASSERT_NEAR(inner->getHeight(), expected, gTolerance) << "frame " << frame;
                for (const auto* box : boxes)
                {
                    ASSERT_NEAR(box->getHeight(), 60, gTolerance) << "frame " << frame;
                }
            }
        }
    }

    // ============================================================================
    //  Rule 2: one spacing for measuring, flex heights and drawing
    // ============================================================================

    TEST_F(VerticalLayoutTests, FlexHeightUsesTheCustomSpacing)
    {
        for (const float spacing : { 0.f, 1.f, 15.f, 40.f })
        {
            for (int fixedCount = 0; fixedCount <= 2; ++fixedCount)
            {
                for (int flexCount = 1; flexCount <= 3; ++flexCount)
                {
                    SCOPED_TRACE(::testing::Message() << "spacing " << spacing << ", " << fixedCount
                                                      << " fixed, " << flexCount << " flex");
                    const float height
                        = (20.f * static_cast<float>(fixedCount))
                          + (40.f * static_cast<float>(flexCount))
                          + (spacing * static_cast<float>(fixedCount + flexCount - 1));
                    VerticalLayout column;
                    column.setHeight(height);
                    column.setSpacing(spacing);
                    std::vector<Box*> boxes;
                    for (int i = 0; i < fixedCount; ++i)
                    {
                        boxes.push_back(column.addChildComponent<Box>(20.f));
                    }
                    for (int i = 0; i < flexCount; ++i)
                    {
                        boxes.push_back(addFlex(column));
                    }

                    const float origin = draw(column);

                    for (int i = 0; i < flexCount; ++i)
                    {
                        EXPECT_NEAR(boxes[fixedCount + i]->getHeight(), 40, gTolerance);
                    }
                    for (std::size_t i = 1; i < boxes.size(); ++i)
                    {
                        EXPECT_NEAR(boxes[i]->top, boxes[i - 1]->bottom() + spacing, gTolerance);
                    }
                    EXPECT_NEAR(boxes.back()->bottom(), origin + height, gTolerance);
                }
            }
        }
    }

    TEST_F(VerticalLayoutTests, ZeroSpacingMakesChildrenTouch)
    {
        VerticalLayout column;
        column.setSpacing(0);
        auto* first = column.addChildComponent<Box>(20.f);
        auto* second = column.addChildComponent<Box>(30.f);
        auto* third = column.addChildComponent<Box>(40.f);

        const float origin = draw(column);

        EXPECT_FLOAT_EQ(column.getSpacing(), 0);
        EXPECT_FLOAT_EQ(column.getHeight(), 90);
        EXPECT_NEAR(first->top, origin, gTolerance);
        EXPECT_NEAR(second->top, origin + 20, gTolerance);
        EXPECT_NEAR(third->top, origin + 50, gTolerance);
        EXPECT_NEAR(ImGui::GetCursorPosY(), origin + 90 + gSpacing, gTolerance);
    }

    TEST_F(VerticalLayoutTests, ResetSpacingGoesBackToTheStyle)
    {
        VerticalLayout column;
        column.setSpacing(0);
        column.resetSpacing();
        auto* first = column.addChildComponent<Box>(20.f);
        auto* last = column.addChildComponent<Box>(20.f);

        draw(column);

        EXPECT_FLOAT_EQ(column.getSpacing(), gSpacing);
        EXPECT_NEAR(last->top, first->bottom() + gSpacing, gTolerance);
        EXPECT_FLOAT_EQ(column.getHeight(), 46);
    }

    TEST_F(VerticalLayoutTests, AutoHeightFlexColumnWithCustomSpacingKeepsItsHeight)
    {
        for (const float spacing : { 0.f, 20.f })
        {
            for (const bool hasFixed : { false, true })
            {
                SCOPED_TRACE(::testing::Message()
                             << "spacing " << spacing << " fixed " << hasFixed);
                VerticalLayout outer;
                auto* inner = outer.addChildComponent<VerticalLayout>();
                inner->setSpacing(spacing);
                if (hasFixed)
                {
                    inner->addChildComponent<Box>(25.f);
                }
                auto* flex = inner->addChildComponent<Box>(60.f, Flex::FlexHeight);
                inner->addChildComponent<Box>(60.f, Flex::FlexHeight);
                const float expected = 120 + spacing + (hasFixed ? 25 + spacing : 0);

                for (int frame = 0; frame < 20; ++frame)
                {
                    nextFrame();
                    draw(outer);
                    ASSERT_NEAR(flex->getHeight(), 60, gTolerance) << "frame " << frame;
                    ASSERT_NEAR(inner->getHeight(), expected, gTolerance) << "frame " << frame;
                }
            }
        }
    }

    // ============================================================================
    //  Rule 3: horizontal alignment inside the left and right padding
    // ============================================================================

    TEST_F(VerticalLayoutTests, HorizontalAlignmentWithoutPadding)
    {
        for (const auto& [align, offset] :
             { std::pair{ Align::Left, 0.f }, std::pair{ Align::Center, 145.5f },
               std::pair{ Align::Right, 291.f } })
        {
            VerticalLayout column;
            column.setWidth(301);
            column.setHorizontalAlign(align);
            auto* box = column.addChildComponent<Box>();
            const float originX = ImGui::GetCursorPosX();

            draw(column);

            EXPECT_FLOAT_EQ(box->left, originX + offset);
        }
    }

    TEST_F(VerticalLayoutTests, HorizontalAlignmentStaysInsideThePadding)
    {
        for (const auto& p :
             { Paddings{ .left = 20 }, Paddings{ .right = 50 }, Paddings{ .left = 20, .right = 50 },
               Paddings{ .left = 50, .right = 20 }, Paddings{ .left = 30, .right = 30 } })
        {
            const float free = 300 - 10 - p.left - p.right;
            for (const auto& [align, offset] : { std::pair{ Align::Left, p.left },
                                                 std::pair{ Align::Center, p.left + (free / 2) },
                                                 std::pair{ Align::Right, p.left + free } })
            {
                SCOPED_TRACE(::testing::Message() << "l" << p.left << " r" << p.right << " align "
                                                  << static_cast<int>(align));
                VerticalLayout column;
                column.setWidth(300);
                column.setHorizontalAlign(align);
                setPaddings(column, p);
                auto* box = column.addChildComponent<Box>();
                const float originX = ImGui::GetCursorPosX();

                draw(column);

                EXPECT_NEAR(box->left, originX + offset, gTolerance);
            }
        }
    }

    TEST_F(VerticalLayoutTests, WidthFlexChildFillsTheAreaBetweenThePaddings)
    {
        for (auto align : { Align::Left, Align::Center, Align::Right })
        {
            for (const auto& p :
                 { Paddings{}, Paddings{ .left = 15 }, Paddings{ .right = 15 },
                   Paddings{ .left = 20, .right = 50 }, Paddings{ .left = 8, .right = 8 } })
            {
                SCOPED_TRACE(::testing::Message() << "l" << p.left << " r" << p.right << " align "
                                                  << static_cast<int>(align));
                VerticalLayout column;
                column.setWidth(300);
                column.setHorizontalAlign(align);
                setPaddings(column, p);
                auto* box = column.addChildComponent<Box>(20.f, Flex::FlexWidth);
                const float originX = ImGui::GetCursorPosX();

                draw(column);

                EXPECT_NEAR(box->left, originX + p.left, gTolerance);
                EXPECT_NEAR(box->right(), originX + 300 - p.right, gTolerance);
            }
        }
    }

    TEST_F(VerticalLayoutTests, WindowWideColumnAlignsToTheWindowsEdge)
    {
        VerticalLayout column;
        column.setHorizontalAlign(Align::Right);
        setPaddings(column, { .left = 5, .right = 25 });
        auto* box = column.addChildComponent<Box>();
        const float originX = ImGui::GetCursorPosX();
        const float available = ImGui::GetContentRegionAvail().x;

        draw(column);

        EXPECT_NEAR(box->right(), originX + available - 25, gTolerance);
    }

    TEST_F(VerticalLayoutTests, DisabledChildrenDoNotShiftTheAlignmentOfOthers)
    {
        VerticalLayout column;
        column.setWidth(300);
        column.setHorizontalAlign(Align::Right);
        auto* hidden = column.addChildComponent<Box>();
        hidden->setWidth(200);
        hidden->setEnabled(false);
        auto* narrow = column.addChildComponent<Box>();
        auto* wide = column.addChildComponent<Box>();
        wide->setWidth(100);
        const float originX = ImGui::GetCursorPosX();

        draw(column);

        EXPECT_FLOAT_EQ(narrow->left, originX + 290);
        EXPECT_FLOAT_EQ(wide->left, originX + 200);
    }

    // The settings pages: equal side paddings, rows as wide as the column and separators, which
    // start at the column's edge whatever the paddings and the alignment are.
    TEST_F(VerticalLayoutTests, SettingsPageShapeStaysAsItIs)
    {
        VerticalLayout column;
        setPaddings(column, { .left = 8, .right = 8 });
        auto* title = column.addChildComponent<Box>(13.f, Flex::FlexWidth);
        auto* line = column.addChildComponent<Line>(1.f);
        auto* row = column.addChildComponent<Box>(19.f, Flex::FlexWidth);
        const float originX = ImGui::GetCursorPosX();
        const float available = ImGui::GetContentRegionAvail().x;

        const float origin = draw(column);

        EXPECT_FLOAT_EQ(title->left, originX + 8);
        EXPECT_FLOAT_EQ(title->getWidth(), available - 16);
        EXPECT_FLOAT_EQ(line->left, originX);
        EXPECT_FLOAT_EQ(row->left, originX + 8);
        EXPECT_FLOAT_EQ(title->top, origin);
        EXPECT_FLOAT_EQ(line->top, origin + 19);
        EXPECT_FLOAT_EQ(row->top, origin + 26);
    }

    TEST_F(VerticalLayoutTests, WindowWideChildrenIgnoreAlignmentAndPadding)
    {
        for (auto align : { Align::Left, Align::Center, Align::Right })
        {
            VerticalLayout column;
            column.setWidth(300);
            column.setHorizontalAlign(align);
            setPaddings(column, { .left = 20, .right = 50 });
            auto* line = column.addChildComponent<Line>(1.f);
            const float originX = ImGui::GetCursorPosX();

            draw(column);

            EXPECT_FLOAT_EQ(line->left, originX);
        }
    }

    // ============================================================================
    //  Rule 4: vertical alignment inside the top and bottom padding
    // ============================================================================

    TEST_F(VerticalLayoutTests, BottomAndCenterAlignmentStayInsideThePadding)
    {
        for (const auto& p : { Paddings{ .top = 10 }, Paddings{ .bottom = 30 },
                               Paddings{ .top = 10, .bottom = 30 } })
        {
            SCOPED_TRACE(::testing::Message() << "t" << p.top << " b" << p.bottom);
            for (auto align : { Align::Bottom, Align::Center })
            {
                VerticalLayout column;
                column.setHeight(200);
                column.setVerticalAlign(align);
                setPaddings(column, p);
                auto* first = column.addChildComponent<Box>(20.f);
                auto* last = column.addChildComponent<Box>(30.f);

                const float origin = draw(column);

                const float above = first->top - (origin + p.top);
                const float below = (origin + column.getHeight() - p.bottom) - last->bottom();
                EXPECT_NEAR(below, align == Align::Bottom ? 0 : above, gTolerance);
                EXPECT_NEAR(above + below, 200 - 50 - gSpacing, gTolerance);
            }
        }
    }

    TEST_F(VerticalLayoutTests, VerticalAlignmentDoesNotMatterWithoutFreeHeight)
    {
        for (auto align : { Align::Top, Align::Bottom, Align::Center, Align::SpaceBetween })
        {
            SCOPED_TRACE(static_cast<int>(align));
            VerticalLayout column;
            column.setVerticalAlign(align);
            setPaddings(column, { .top = 10, .bottom = 30 });
            auto* first = column.addChildComponent<Box>(20.f);
            auto* last = column.addChildComponent<Box>(30.f);

            const float origin = draw(column);

            EXPECT_NEAR(first->top, origin + 10, gTolerance);
            EXPECT_NEAR(last->top, origin + 30 + gSpacing, gTolerance);
        }
    }

    // ============================================================================
    //  Rule 5: a flex child gets exactly its share, paddings included
    // ============================================================================

    TEST_F(VerticalLayoutTests, PaddedNestedColumnTakesExactlyItsShare)
    {
        VerticalLayout outer;
        outer.setHeight(300);
        auto* first = outer.addChildComponent<Box>(20.f);
        auto* inner = outer.addChildComponent<VerticalLayout>();
        inner->setFlex(Flex::FlexWidthAndHeight);
        setPaddings(*inner, { .top = 10, .bottom = 30 });
        auto* content = addFlex(*inner);
        auto* last = outer.addChildComponent<Box>(20.f);

        for (int frame = 0; frame < 3; ++frame)
        {
            nextFrame();
            const float origin = draw(outer);

            ASSERT_NEAR(inner->getHeight(), 300 - 40 - (2 * gSpacing), gTolerance);
            ASSERT_NEAR(content->top, first->bottom() + gSpacing + 10, gTolerance);
            ASSERT_NEAR(content->getHeight(), inner->getHeight() - 40, gTolerance);
            ASSERT_NEAR(last->bottom(), origin + 300, gTolerance);
        }
    }

    TEST_F(VerticalLayoutTests, PaddedNestedRowTakesExactlyItsShare)
    {
        VerticalLayout outer;
        outer.setHeight(300);
        outer.addChildComponent<Box>(20.f);
        auto* inner = outer.addChildComponent<HorizontalLayout>();
        inner->setFlex(Flex::FlexWidthAndHeight);
        inner->setPaddings(0, 0, 10, 30);
        inner->addChildComponent<Box>(20.f);
        auto* last = outer.addChildComponent<Box>(20.f);

        const float origin = draw(outer);

        EXPECT_NEAR(inner->getHeight(), 300 - 40 - (2 * gSpacing), gTolerance);
        EXPECT_NEAR(last->bottom(), origin + 300, gTolerance);
    }

    TEST_F(VerticalLayoutTests, PaddedNestedColumnDoesNotGrowInAnAutoHeightOne)
    {
        VerticalLayout outer;
        auto* middle = outer.addChildComponent<VerticalLayout>();
        middle->addChildComponent<Box>(20.f);
        auto* inner = middle->addChildComponent<VerticalLayout>();
        inner->setFlex(Flex::FlexWidthAndHeight);
        setPaddings(*inner, { .top = 10, .bottom = 30 });
        auto* content = inner->addChildComponent<Box>(50.f);

        for (int frame = 0; frame < 20; ++frame)
        {
            nextFrame();
            draw(outer);
            ASSERT_NEAR(inner->getHeight(), 90, gTolerance) << "frame " << frame;
            ASSERT_NEAR(middle->getHeight(), 110 + gSpacing, gTolerance) << "frame " << frame;
            ASSERT_NEAR(content->getHeight(), 50, gTolerance) << "frame " << frame;
        }
    }

    TEST_F(VerticalLayoutTests, AShareSmallerThanThePaddingLeavesNoContentHeight)
    {
        VerticalLayout outer;
        outer.setHeight(40);
        outer.addChildComponent<Box>(20.f);
        auto* inner = outer.addChildComponent<VerticalLayout>();
        inner->setFlex(Flex::FlexWidthAndHeight);
        setPaddings(*inner, { .top = 10, .bottom = 30 });
        auto* content = addFlex(*inner);

        draw(outer);

        EXPECT_NEAR(inner->getHeight(), 40, gTolerance);
        EXPECT_NEAR(content->getHeight(), 0, gTolerance);
    }

    // ============================================================================
    //  Rule 6: the paddings belong to every column with a visible child
    // ============================================================================

    TEST_F(VerticalLayoutTests, HeightWithNothingToShow)
    {
        VerticalLayout column;
        setPaddings(column, { .top = 10, .bottom = 25 });
        column.initialize();
        EXPECT_FLOAT_EQ(column.getHeight(), 0);

        auto* box = column.addChildComponent<Box>(20.f);
        box->setEnabled(false);
        EXPECT_FLOAT_EQ(column.getHeight(), 0);

        box->setEnabled(true);
        EXPECT_FLOAT_EQ(column.getHeight(), 55);
    }

    TEST_F(VerticalLayoutTests, ZeroHeightChildrenDoNotDropThePadding)
    {
        for (const float spacing : { 0.f, 4.f })
        {
            VerticalLayout column;
            column.setSpacing(spacing);
            setPaddings(column, { .top = 10, .bottom = 25 });
            column.addChildComponent<Box>(0.f);
            column.addChildComponent<Box>(0.f);

            EXPECT_FLOAT_EQ(column.getHeight(), 35 + spacing);
        }
    }

    // ============================================================================
    //  All rules together
    // ============================================================================

    // Every vertical alignment, spacing, padding and mix of children: the stack stays inside the
    // paddings, its gaps are equal, and the free height is where the alignment puts it.
    TEST_F(VerticalLayoutTests, EveryCombinationPlacesTheStackInsideTheContentArea)
    {
        constexpr float slack = 100.f; // free height when nothing takes it
        int checked = 0;
        for (auto align : { Align::Top, Align::Bottom, Align::Center, Align::SpaceBetween })
        {
            for (const std::optional<float> spacing :
                 { std::optional<float>{}, std::optional{ 0.f }, std::optional{ 4.f },
                   std::optional{ 16.f } })
            {
                for (const auto& p : { Paddings{}, Paddings{ .top = 10, .bottom = 30 },
                                       Paddings{ .left = 7, .right = 1, .top = 25 } })
                {
                    for (int fixedCount = 0; fixedCount <= 2; ++fixedCount)
                    {
                        for (int flexCount = 0; flexCount <= 2; ++flexCount)
                        {
                            const int count = fixedCount + flexCount;
                            if (count == 0)
                            {
                                continue;
                            }
                            SCOPED_TRACE(::testing::Message()
                                         << "align " << static_cast<int>(align) << " spacing "
                                         << spacing.value_or(-1) << " t" << p.top << " b"
                                         << p.bottom << " fixed " << fixedCount << " flex "
                                         << flexCount);
                            const float gap = spacing.value_or(gSpacing);
                            const float free = flexCount == 0 ? slack : 0;
                            const float content = (20.f * static_cast<float>(fixedCount))
                                                  + (40.f * static_cast<float>(flexCount))
                                                  + (gap * static_cast<float>(count - 1));

                            ImGui::SetCursorPosY(20);
                            VerticalLayout column;
                            column.setHeight(content + free);
                            column.setVerticalAlign(align);
                            setPaddings(column, p);
                            if (spacing)
                            {
                                column.setSpacing(*spacing);
                            }
                            std::vector<Box*> boxes;
                            for (int i = 0; i < fixedCount; ++i)
                            {
                                boxes.push_back(column.addChildComponent<Box>(20.f));
                            }
                            for (int i = 0; i < flexCount; ++i)
                            {
                                boxes.push_back(addFlex(column));
                            }

                            const float origin = draw(column);

                            const bool spread = align == Align::SpaceBetween && count > 1;
                            const float above = align == Align::Bottom   ? free
                                                : align == Align::Center ? free / 2
                                                                         : 0;
                            const float shownGap
                                = spread ? gap + (free / static_cast<float>(count - 1)) : gap;
                            float expectedTop = origin + p.top + above;
                            for (const auto* box : boxes)
                            {
                                ASSERT_NEAR(box->top, expectedTop, gTolerance);
                                expectedTop = box->bottom() + shownGap;
                            }
                            ASSERT_NEAR(ImGui::GetCursorPosY(),
                                        origin + p.top + content + free + p.bottom + gSpacing,
                                        gTolerance);
                            ++checked;
                        }
                    }
                }
            }
        }
        EXPECT_EQ(checked, 4 * 4 * 3 * 8);
    }
} // namespace
