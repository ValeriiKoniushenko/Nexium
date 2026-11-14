// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Input.h"

#include "ImGui/imgui_internal.h"

namespace NX::Gui
{
    ECS_IMPL(BaseInput);
    ECS_IMPL(TextInput);
    ECS_IMPL(Color3Input);
    ECS_IMPL(Color4Input);
    ECS_IMPL(PathInput);

    void BaseInput::setTextColor(const Color4& value)
    {
        _textColor = value;
    }

    void BaseInput::resetTextColor()
    {
        _textColor.reset();
    }

    void BaseInput::setBorderColor(const Color4& value)
    {
        _borderColor = value;
    }

    void BaseInput::resetBorderColor()
    {
        _borderColor.reset();
    }

    std::optional<Color4> BaseInput::getTextColor() const
    {
        return _textColor;
    }

    glm::vec2 BaseInput::getRealSize() const
    {
        return _size;
    }

    void BaseInput::setWidth(float newWidth)
    {
        _size.x = newWidth;
    }

    void BaseInput::setHeight(float newHeight)
    {
        _size.y = newHeight;
    }

    void TextInput::setReadOnly(bool value)
    {
        if (value)
        {
            _flags |= ImGuiInputTextFlags_ReadOnly;
        }
        else
        {
            _flags &= ~ImGuiInputTextFlags_ReadOnly;
        }
    }

    bool TextInput::isReadOnly() const noexcept
    {
        return _flags & ImGuiInputTextFlags_ReadOnly;
    }

    void BaseInput::onInitialize()
    {
        Widget::onInitialize();
        if (_name.isEmpty())
        {
            setComponentName("Input"_atom);
        }
        if (_size == glm::vec2(0))
        {
            _size.x = 100.f;
            _size.y = ImGui::CalcTextSize("X").y + style().FramePadding.y * 2.0f;
        }
    }

    int TextInput::InputTextCallback(ImGuiInputTextCallbackData* data)
    {
        const auto* user_data = static_cast<InputTextCallback_UserData*>(data->UserData);
        if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
        {
            std::string* str = user_data->Str;
            IM_ASSERT(data->Buf == str->c_str());
            str->resize(data->BufTextLen);
            data->Buf = str->data();
        }
        else if (user_data->ChainCallback)
        {
            // Forward to user callback, if any
            data->UserData = user_data->ChainCallbackUserData;
            return user_data->ChainCallback(data);
        }
        return 0;
    }

    void TextInput::onDraw()
    {
        int pushedStyles = 0;

        pushedStyles += ImGui::OptPushStyleColor(ImGuiCol_Text, _textColor);
        pushedStyles += ImGui::OptPushStyleColor(ImGuiCol_Border, _borderColor);

        int flags = ImGuiInputTextFlags_CallbackResize | _flags;

        if (_needSelectAll)
        {
            flags |= ImGuiInputTextFlags_AutoSelectAll;
        }

        const bool isRO = isReadOnly();
        if (_wasDrawnReadOnly && !isRO && ImGui::GetActiveID() == ImGui::GetID(""))
        {
            // ImGui has no editable copy of a read-only text. Carrying on with a focused one would
            // crash or pick up another input's text, so the focus starts over.
            ImGui::ClearActiveID();
        }
        _wasDrawnReadOnly = isRO;
        if (isRO)
        {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
        }

        if (_needFocus)
        {
            ImGui::SetKeyboardFocusHere();
            _needFocus = false;
        }

        InputTextCallback_UserData cb_user_data;
        cb_user_data.Str = &_buffer;

        if (ImGui::InputTextEx("", _placeholder.c_str(), _buffer.data(),
                               static_cast<int>(_buffer.capacity() + 1), _size, flags,
                               InputTextCallback, &cb_user_data))
        {
            onInput->trigger(_buffer.c_str());
            onTextEdited();
        }

        _needSelectAll = false;

        if (isRO)
        {
            ImGui::PopStyleVar();
        }

        ImGui::PopStyleColor(pushedStyles);
    }

    void Color3Input::setInputtedData(const Color3& data)
    {
        _buffer = data.toNorm();
        _stringBuffer = "{} {} {}"_f << data.r << data.g << data.b;
    }

    void Color3Input::onDraw()
    {
        int pushedStyles = 3;

        _textColor = NormColor4(glm::vec4(glm::vec3(1.f) - _buffer.toGlm(), 1.f)).toColor();
        pushedStyles += ImGui::OptPushStyleColor(ImGuiCol_Text, _textColor);

        ImGui::PushStyleColor(ImGuiCol_Button, glm::vec4(_buffer.toGlm(), 1.f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, glm::vec4(_buffer.toGlm(), 1.f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, glm::vec4(_buffer.toGlm(), 1.f));

        if (ImGui::Button(_stringBuffer.c_str(), _size))
        {
            ImGui::OpenPopup("ColorPickerPopup");
        }

        if (ImGui::BeginPopup("ColorPickerPopup"))
        {
            glm::vec3 input = _buffer;
            ImGui::ColorPicker3("##picker", &input.x,
                                ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoSidePreview);

            if (input != _buffer)
            {
                setInputtedData(NormColor3(input));
                onInput->trigger(_buffer.toColor());
            }

            ImGui::EndPopup();
        }

        ImGui::PopStyleColor(pushedStyles);
    }

    void Color4Input::setInputtedData(const Color4& data)
    {
        _buffer = data.toNorm();
        _stringBuffer = "{} {} {} {}"_f << data.r << data.g << data.b << data.a;
    }

    void Color4Input::onDraw()
    {
        const glm::vec4 color = _buffer.toGlm();
        const glm::vec4 opaque(glm::vec3(color), 1.f);

        int pushedStyles = 3;
        _textColor = NormColor4(glm::vec4(glm::vec3(1.f) - glm::vec3(color), 1.f)).toColor();
        pushedStyles += ImGui::OptPushStyleColor(ImGuiCol_Text, _textColor);
        ImGui::PushStyleColor(ImGuiCol_Button, opaque);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, opaque);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, opaque);

        if (ImGui::Button(_stringBuffer.c_str(), _size))
        {
            ImGui::OpenPopup("ColorPickerPopup");
        }

        if (ImGui::BeginPopup("ColorPickerPopup"))
        {
            glm::vec4 input = color;
            ImGui::ColorPicker4("##picker", &input.x,
                                ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoSidePreview
                                    | ImGuiColorEditFlags_AlphaBar);

            if (input != color)
            {
                setInputtedData(NormColor4(input));
                onInput->trigger(_buffer.toColor());
            }

            ImGui::EndPopup();
        }

        ImGui::PopStyleColor(pushedStyles);
    }
} // namespace NX::Gui
