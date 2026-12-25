// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/List.h"
#include "ImGuiFrameFixture.h"

#include "gtest/gtest.h"
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace NX::Gui;

namespace
{
    constexpr std::size_t gHuge = std::numeric_limits<std::size_t>::max();

    /// The four selection widgets behind one interface. Item `i` is named "item i".
    template<class WidgetT>
    class Selector
    {
    public:
        Selector()
        {
            if constexpr (isModelBased)
            {
                widget.setSizeProvider([this] { return _items.size(); });
                widget.setDataProvider(
                    [this](std::size_t i, Core::StringAtom& out) -> const void*
                    {
                        ++providerCalls;
                        out = _items.at(i); // throws for a wrong index, like the real providers
                        return &_items.at(i);
                    });
            }
        }

        void setCount(std::size_t count)
        {
            _items.clear();
            for (std::size_t i = 0; i < count; ++i)
            {
                _items.push_back("item "_atom + Core::StringAtom::MakeFrom(i));
            }
            if constexpr (!isModelBased)
            {
                widget.setData(_items);
            }
        }

        [[nodiscard]] std::string selected() const
        {
            if constexpr (isModelBased)
            {
                return widget.tryGetCurrentDataAsString().toStdString();
            }
            else if constexpr (std::is_same_v<WidgetT, ListView>)
            {
                return widget.getCurrentData().toStdString();
            }
            else
            {
                return widget.getSelectedString().toStdString();
            }
        }

        static constexpr bool isModelBased = requires(WidgetT& w) { w.setSizeProvider({}); };

        WidgetT widget;
        int providerCalls = 0;

    private:
        std::vector<Core::StringAtom> _items;
    };

    template<class WidgetT>
    class ListSelectionTests : public EditorTestUtils::ImGuiFrameTest
    {
    protected:
        void SetUp() override
        {
            ImGuiFrameTest::SetUp();
            selector.widget.initialize(); // measures text, so it needs the ImGui context
        }

        Selector<WidgetT> selector;
    };

    using SelectionWidgets = ::testing::Types<ListView, ListModelBased, ComboView, ComboModelBased>;
    TYPED_TEST_SUITE(ListSelectionTests, SelectionWidgets);

    TYPED_TEST(ListSelectionTests, SelectingInAnEmptyListSelectsTheZeroIndex)
    {
        for (const std::size_t index :
             { std::size_t{ 0 }, std::size_t{ 1 }, std::size_t{ 5 }, gHuge })
        {
            SCOPED_TRACE(index);
            EXPECT_NO_THROW(this->selector.widget.setCurrentIndex(index));
            EXPECT_EQ(this->selector.widget.getCurrentIndex(), 0U);
        }
    }

    TYPED_TEST(ListSelectionTests, SelectionMadeWhileEmptyIsValidOnceItemsArrive)
    {
        this->selector.widget.setCurrentIndex(5);

        this->selector.setCount(3);

        EXPECT_EQ(this->selector.widget.getCurrentIndex(), 0U);
        EXPECT_EQ(this->selector.selected(), "item 0");
    }

    TYPED_TEST(ListSelectionTests, IndexIsClampedToTheLastItem)
    {
        this->selector.setCount(3);
        for (const auto& [requested, expected] : { std::pair<std::size_t, std::size_t>{ 0, 0 },
                                                   { 1, 1 },
                                                   { 2, 2 },
                                                   { 3, 2 },
                                                   { 100, 2 },
                                                   { gHuge, 2 } })
        {
            SCOPED_TRACE(requested);
            this->selector.widget.setCurrentIndex(requested);
            EXPECT_EQ(this->selector.widget.getCurrentIndex(), expected);
            EXPECT_EQ(this->selector.selected(), "item " + std::to_string(expected));
        }
    }

    TYPED_TEST(ListSelectionTests, ReselectingAfterTheListBecameEmptyResetsTheIndex)
    {
        this->selector.setCount(3);
        this->selector.widget.setCurrentIndex(2);

        this->selector.setCount(0);
        EXPECT_NO_THROW(this->selector.widget.setCurrentIndex(2));

        EXPECT_EQ(this->selector.widget.getCurrentIndex(), 0U);
    }

    TYPED_TEST(ListSelectionTests, AnEmptyListDraws)
    {
        this->selector.widget.setCurrentIndex(3);
        EXPECT_NO_THROW(this->selector.widget.tick(0.f));
        this->nextFrame();
        this->selector.setCount(2);
        EXPECT_NO_THROW(this->selector.widget.tick(0.f));
    }

    using ComboViewSelectionTests = ListSelectionTests<ComboView>;

    TEST_F(ComboViewSelectionTests, AStringSelectsItsItem)
    {
        selector.setCount(3);
        selector.widget.setSelectedString("item 2"_atom);
        EXPECT_EQ(selector.widget.getCurrentIndex(), 2U);
        EXPECT_EQ(selector.selected(), "item 2");
    }

    // A value can outlive its item, e.g. when the texture file was renamed. Showing another item
    // instead would hide that.
    TEST_F(ComboViewSelectionTests, AStringThatIsNotListedIsShownButSelectsNoItem)
    {
        const auto shownText = [this]
        {
            nextFrame();
            ImGui::LogToBuffer();
            selector.widget.tick(0.f);
            const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            return text;
        };

        for (const std::size_t count : { std::size_t{ 0 }, std::size_t{ 3 } })
        {
            SCOPED_TRACE(count);
            selector.setCount(count);
            selector.widget.setSelectedString("missing"_atom);
            EXPECT_EQ(selector.selected(), "missing");
            EXPECT_GE(selector.widget.getCurrentIndex(), count);
            EXPECT_TRUE(shownText().contains("missing"));
        }

        selector.widget.setCurrentIndex(1);
        EXPECT_EQ(selector.selected(), "item 1");
        EXPECT_FALSE(shownText().contains("missing"));
    }

    template<class WidgetT>
    class ListFilterTests : public ListSelectionTests<WidgetT>
    {
    };

    using FilteredWidgets = ::testing::Types<ListView, ListModelBased>;
    TYPED_TEST_SUITE(ListFilterTests, FilteredWidgets);

    // The filter is typed by hand, so every unfinished state of a pattern is drawn.
    TYPED_TEST(ListFilterTests, AnUnfinishedPatternIsHarmless)
    {
        this->selector.setCount(3);
        for (const char* pattern : { "[", "(", "item [", "*", "(?i", "\\", "item 1", "" })
        {
            SCOPED_TRACE(pattern);
            this->selector.widget.setRegexFilter(pattern);
            EXPECT_NO_THROW(this->selector.widget.tick(0.f));
            this->nextFrame();
        }
        EXPECT_EQ(this->selector.selected(), "item 0");
    }

    template<class WidgetT>
    class ModelSelectionTests : public ListSelectionTests<WidgetT>
    {
    };

    using ModelWidgets = ::testing::Types<ListModelBased, ComboModelBased>;
    TYPED_TEST_SUITE(ModelSelectionTests, ModelWidgets);

    TYPED_TEST(ModelSelectionTests, TheProviderIsNotAskedForItemsThatDoNotExist)
    {
        this->selector.widget.setCurrentIndex(0);
        this->selector.widget.setCurrentIndex(4);
        EXPECT_EQ(this->selector.providerCalls, 0);
        EXPECT_EQ(this->selector.widget.getCurrentData(), nullptr);
    }

    TYPED_TEST(ModelSelectionTests, CurrentDataFollowsTheSelection)
    {
        this->selector.setCount(3);
        this->selector.widget.setCurrentIndex(1);
        const auto* data
            = static_cast<const Core::StringAtom*>(this->selector.widget.getCurrentData());
        ASSERT_NE(data, nullptr);
        EXPECT_EQ(*data, "item 1"_atom);

        this->selector.setCount(0);
        this->selector.widget.setCurrentIndex(1);
        EXPECT_EQ(this->selector.widget.getCurrentData(), nullptr);
    }
} // namespace
