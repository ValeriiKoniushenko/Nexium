// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "VerticalLayout.h"

#include <algorithm>

namespace NX::Gui
{
    namespace
    {
        /// Gives `child` the outer height `height`. A layout adds its paddings to the height it is
        /// set to, so it is set to what is left inside them.
        void setOuterHeight(Widget& child, float height)
        {
            if (const auto* layout = child.tryCastTo<Layout>())
            {
                const auto& paddings = layout->getPaddings();
                height = std::max(0.f, height - (paddings.z + paddings.w));
            }
            child.setHeight(height);
        }
    } // namespace

    ECS_IMPL(VerticalLayout);

    VerticalLayout::VerticalLayout(const StringAtom& name)
        : Layout(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("VerticalLayout"_atom);
        }
        setFlex(Flex::FlexWidth);
        setVerticalAlign(Align::Top);
        setHorizontalAlign(Align::Center);
    }

    float VerticalLayout::getWidth() const
    {
        if (_width)
        {
            return *_width;
        }

        if (hasParent())
        {
            return getParent()->unsafeCastTo<Widget>()->getWidth();
        }
        return ImGui::GetContentRegionAvail().x;
    }

    float VerticalLayout::getHeight() const
    {
        if (_height)
        {
            return *_height + (_paddings.z + _paddings.w);
        }

        if (!hasParent() && (static_cast<int>(_flex) & static_cast<int>(Flex::FlexHeight)) != 0)
        {
            return ImGui::GetContentRegionAvail().y;
        }

        const float spacing = getSpacing();

        float height = 0;
        bool hasVisibleChild = false;
        for (auto&& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            height += child->unsafeCastTo<Widget>()->getHeight();
            height += spacing;
            hasVisibleChild = true;
        }

        if (hasVisibleChild)
        {
            return height - spacing + (_paddings.z + _paddings.w);
        }

        return 0;
    }

    void VerticalLayout::setSpacing(float value)
    {
        _spacing = value;
    }

    void VerticalLayout::resetSpacing()
    {
        _spacing.reset();
    }

    float VerticalLayout::getSpacing() const
    {
        return _spacing.value_or(style().ItemSpacing.y);
    }

    void VerticalLayout::onAddChild(BaseComponent* newChild)
    {
        Widget::onAddChild(newChild);

        newChild->unsafeCastTo<Widget>()->setIsAutoDraw(false);
    }

    void VerticalLayout::recalcFlexChildren()
    {
        recalcFlexWidthChildren();
        recalcFlexHeightChildren();
    }

    void VerticalLayout::onTick(float delta)
    {
        Widget::onTick(delta);
    }

    void VerticalLayout::onDraw()
    {
        recalcFlexChildren();

        const auto originalCursor = ImGui::GetCursorPos();

        calcXOffsets();

        if (_secondAlign == Align::Top)
        {
            prepareAlignTop();
        }
        else if (_secondAlign == Align::Bottom)
        {
            prepareAlignBottom();
        }
        else if (_secondAlign == Align::SpaceBetween)
        {
            prepareAlignSpaceBetween();
        }
        else if (_secondAlign == Align::Center)
        {
            prepareAlignCenter();
        }
        else
        {
            Assert(false);
            prepareAlignTop();
        }

        directDraw();

        if (_width)
        {
            ImGui::SetCursorPosX(originalCursor.x + *_width);
        }
        ImGui::SetCursorPosY(originalCursor.y + getHeight());

        ImGui::Dummy(glm::vec2(0, 0));
    }

    void VerticalLayout::onInitialize()
    {
        Layout::onInitialize();
    }

    void VerticalLayout::prepareAlignSpaceBetween()
    {
        // do nothing
    }

    void VerticalLayout::prepareAlignTop()
    {
        // do nothing
    }

    void VerticalLayout::prepareAlignBottom()
    {
        const float defaultSpacing = style().ItemSpacing.y;

        if (hasChildren())
        {
            float spacing = getHeight() - (_paddings.z + _paddings.w);
            for (const auto& child : _children)
            {
                if (!child->isEnabled())
                {
                    continue;
                }
                spacing -= child->unsafeCastTo<Widget>()->getHeight();
                spacing -= _spacing.value_or(defaultSpacing);
            }
            spacing += _spacing.value_or(defaultSpacing);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spacing);
        }
    }

    void VerticalLayout::prepareAlignCenter()
    {
        const float defaultSpacing = style().ItemSpacing.y;

        if (hasChildren())
        {
            float spacing = getHeight() - (_paddings.z + _paddings.w);
            for (const auto& child : _children)
            {
                if (!child->isEnabled())
                {
                    continue;
                }
                spacing -= child->unsafeCastTo<Widget>()->getHeight();
                spacing -= _spacing.value_or(defaultSpacing);
            }
            spacing += _spacing.value_or(defaultSpacing);
            spacing /= 2.f;

            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + spacing);
        }
    }

    void VerticalLayout::directDraw()
    {
        const auto originalXCursor = ImGui::GetCursorPosX();

        // Without a value the children keep ImGui's own item spacing.
        const std::optional<float> space
            = _secondAlign == Align::SpaceBetween ? calcSpaceBetweenGap() : _spacing;

        if (_paddings.z != 0.f)
        {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + _paddings.z);
        }

        std::size_t i = 0;

        const float defaultSpacing = style().ItemSpacing.y;
        for (auto&& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            ImGui::SetCursorPosX(originalXCursor + _xOffsets.at(i));

            child->unsafeCastTo<Widget>()->unhandledDraw();
            if (space)
            {
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + *space - defaultSpacing);
            }

            ++i;
        }

        if (_paddings.w != 0.f)
        {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + _paddings.w);
        }
    }

    std::optional<float> VerticalLayout::calcSpaceBetweenGap() const
    {
        float freeHeight = getHeight() - (_paddings.z + _paddings.w);
        std::size_t visibleCount = 0;
        for (const auto& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            freeHeight -= child->unsafeCastTo<Widget>()->getHeight();
            ++visibleCount;
        }

        if (visibleCount < 2)
        {
            return std::nullopt;
        }
        return freeHeight / static_cast<float>(visibleCount - 1);
    }

    void VerticalLayout::calcXOffsets()
    {
        const auto ownWidth = getWidth();

        _xOffsets.resize(getChildrenCount());
        std::size_t i = 0;
        for (auto&& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            _xOffsets.at(i) = 0;
            const auto w = child->unsafeCastTo<Widget>()->getWidth();
            if (w != -1.f)
            {
                if (_align == Align::Left)
                {
                    _xOffsets.at(i) = _paddings.x;
                }
                else if (_align == Align::Right)
                {
                    _xOffsets.at(i) = ownWidth - _paddings.y - w;
                }
                else if (_align == Align::Center)
                {
                    // Equal paddings add exactly 0 here, so they can't move a child by a rounding.
                    _xOffsets.at(i) = (ownWidth - w) / 2.f + (_paddings.x - _paddings.y) / 2.f;
                }
            }
            ++i;
        }

        Assert(_xOffsets.size() == _children.size());
    }

    void VerticalLayout::recalcFlexWidthChildren()
    {
        const auto ownWidth = getWidth() - (_paddings.x + _paddings.y);
        for (auto&& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            const auto w = child->unsafeCastTo<Widget>();
            if ((static_cast<int>(w->getFlex()) & static_cast<int>(Flex::FlexWidth)) != 0)
            {
                w->setWidth(ownWidth);
            }
        }
    }

    void VerticalLayout::recalcFlexHeightChildren()
    {
        if (!atLeastOne(Flex::FlexHeight))
        {
            return;
        }

        // Every visible child takes its height and a gap. There is no gap after the last one, so
        // together they take one gap more than the content height.
        const float spacing = getSpacing();
        float height = getHeight() - (_paddings.z + _paddings.w);

        int flexCount = 0;
        for (auto&& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            const auto w = child->unsafeCastTo<Widget>();
            const auto type = static_cast<int>(w->getFlex());
            if ((type & static_cast<int>(Flex::FlexHeight)) != 0)
            {
                ++flexCount;
            }
            else
            {
                height -= w->getHeight();
                height -= spacing;
            }
        }
        height += spacing;

        const float flexHeight = std::max(0.f, height / static_cast<float>(flexCount) - spacing);
        for (auto& child : _children)
        {
            if (!child->isEnabled())
            {
                continue;
            }
            auto* w = child->unsafeCastTo<Widget>();
            if ((static_cast<int>(w->getFlex()) & static_cast<int>(Flex::FlexHeight)) != 0)
            {
                setOuterHeight(*w, flexHeight);
            }
        }
    }
} // namespace NX::Gui