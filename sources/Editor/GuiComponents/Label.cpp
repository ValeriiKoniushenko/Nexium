// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Label.h"

#include "ImGui/imgui_internal.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace NX::Gui
{
    ECS_IMPL(Label);

    void Label::setWidth(float newWidth)
    {
        _width = newWidth;
        invalidateTextCache();
    }

    void Label::setHeight(float newHeight)
    {
        _height = newHeight;
    }

    void Label::setTextColor(const Color4& value)
    {
        _textColor = value;
    }

    void Label::resetTextColor()
    {
        _textColor.reset();
    }

    std::optional<Color4> Label::getTextColor() const
    {
        return _textColor;
    }

    void Label::setText(const StringAtom& string)
    {
        setComponentName(string);
        invalidateTextCache();
    }

    const StringAtom& Label::getText() const noexcept
    {
        return getComponentName();
    }

    glm::vec2 Label::getRealSize() const
    {
        auto out = _textSize;

        if (_width != -1.0f)
        {
            out.x = _width;
        }

        if (_height != -1.0f)
        {
            out.y = _height;
        }

        return out;
    }

    void Label::onDraw()
    {
        int pushedStyles = 0;

        pushedStyles += ImGui::OptPushStyleColor(ImGuiCol_Text, _textColor);

        const auto defaultCursor = ImGui::GetCursorPos();
        if (_width != -1.0f)
        {
            float offset = 0;
            if (_align == Align::Left)
            {
                // do nothing
            }
            else if (_align == Align::Center)
            {
                offset = (_width - _textSize.x) / 2.f;
            }
            else if (_align == Align::Right)
            {
                offset = _width - _textSize.x;
            }
            ImGui::SetCursorPosX(defaultCursor.x + offset);
        }

        ImGui::TextEx(_cachedText.c_str(), nullptr, ImGuiTextFlags_None);

        if (_width != -1.0f)
        {
            ImGui::SetCursorPosX(defaultCursor.x + _width);
            ImGui::Dummy(glm::vec2(0, 0));
        }

        ImGui::PopStyleColor(pushedStyles);
    }

    void Label::onInitialize()
    {
        Widget::onInitialize();
        // if (_name.isEmpty())
        // {
        //     setText("Label"_atom);
        // }

        if (_textSize.x == 0.f && _textSize.y == 0.f)
        {
            setText(getComponentName());
        }
    }

    void Label::invalidateTextCache()
    {
        auto originalSize = ImGui::CalcTextSize(_name.c_str());

        if (_isTruncateLongText && _width != -1.0f && originalSize.x > _width)
        {
            _textSize = { _width, originalSize.y };
            const char* ellipsis = "..";
            float finalWidth = ImGui::CalcTextSize(ellipsis).x;

            // Whole UTF-8 characters: a part of one is not text (icons take three bytes).
            const std::string_view text = _name.toStdStringView();
            std::string shown;
            while (shown.size() < text.size())
            {
                const char* character = text.data() + shown.size();
                const char* textEnd = text.data() + text.size();
                unsigned int codepoint = 0;
                const int length = std::max(1, ImTextCharFromUtf8(&codepoint, character, textEnd));
                finalWidth += ImGui::CalcTextSize(character, character + length).x;
                shown.append(character, static_cast<std::size_t>(length));
                if (finalWidth >= _width + style().ItemSpacing.x)
                {
                    break;
                }
            }
            _cachedText = StringAtom(std::string_view(shown + ellipsis));
        }
        else
        {
            _textSize = originalSize;
            _cachedText = _name;
        }
    }
} // namespace NX::Gui