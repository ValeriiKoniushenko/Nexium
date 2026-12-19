// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "BaseWindow.h"

#include "Foundation/Configs.h"
#include "ImGui/imgui.h"
#include "NxFundamental/ITagHolder.h"
#include "NxFundamental/ResourceManagement/DataStream.h"
#include "NxFundamental/Utils/Stringifier.h"

using namespace NX;

namespace NX
{
    ECS_IMPL(BaseEWC);
    ECS_IMPL(BaseFloatEWC);
    ECS_IMPL(BaseMenuBarEWC);
    ECS_IMPL(BaseModalPopUp);

    const StringAtom& BaseEWC::getWindowTitle() const
    {
        return _windowTitle.isEmpty() ? getComponentName() : _windowTitle;
    }

    StringAtom BaseEWC::getWindowTitleWithIcon()
    {
        if (getIcon())
        {
            return getIcon() + (" " + getWindowTitle());
        }
        return getWindowTitle();
    }

    void BaseEWC::openWindow(const StringAtom& args)
    {
        initialize();

        setEnabled(true);
        if (!_isOpen)
        {
            _isOpen = true;
            onOpen();
        }
        requestFocus();
        if (!args.isEmpty())
        {
            putArguments(args);
        }
    }

    void BaseEWC::closeWindow()
    {
        setEnabled(false);
        if (_isOpen)
        {
            if (_isDrawing)
            {
                _hasCloseRequest = true;
                return;
            }
            _isOpen = false;
            onClose();
        }
    }

    void BaseEWC::requestFocus() noexcept
    {
        _wasFocusRequested = true;
    }

    void BaseEWC::onTick(float delta)
    {
        _isDrawing = true;
        if (beginWindowDraw())
        {
            onUpdate(); // in the future maybe will be called not every tick
            onDraw();
            preOpenedEndWindowDraw();
        }
        endWindowDraw();
        _isDrawing = false;

        if (_hasCloseRequest)
        {
            _hasCloseRequest = false;
            _isOpen = false;
            onClose();
        }
    }

    StringAtom BaseEWC::getCacheHash() const
    {
        StringAtom normName;
        for (unsigned char c : getComponentName())
        {
            if (c == '_' || std::isalnum(c))
            {
                normName += c;
            }
        }

        if (normName.isEmpty())
        {
            normName = Stringify::gcDefaultNoneString.data();
        }

        return getComponentType() + "_" + normName;
    }

    Tag BaseEWC::getTags() const
    {
        return BaseComponent::getTags() | Tag_EditorWindow;
    }

    void BaseEWC::onPostDeserialize(AbstractComponent* obj, const RLogsCollector& logs)
    {
        BaseComponent::onPostDeserialize(obj, logs);
        if (_isEnabled && !_isOpen)
        {
            _isOpen = true;
            onOpen();
        }
    }

    void BaseEWC::onClose()
    {
        _subscriptionPool.clearAndReleaseAll();
    }

    void BaseFloatEWC::setFitContent(bool v)
    {
        _isFitContent = v;
        if (v)
        {
            _windowFlags |= ImGuiWindowFlags_AlwaysAutoResize;
        }
        else
        {
            _windowFlags &= ~ImGuiWindowFlags_AlwaysAutoResize;
        }
    }

    void BaseFloatEWC::onUpdate()
    {
        const glm::vec2 size = ImGui::GetWindowSize();
        _size = FSize2{ size.x, size.y };

        _isFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        _isHovered = ImGui::IsWindowHovered(ImGuiFocusedFlags_RootAndChildWindows);

        auto pos = ImGui::GetWindowPos();
        _position = glm::vec2(pos.x, pos.y);
        pos = ImGui::GetWindowContentRegionMin();
        _innerPosition = _position + glm::vec2(pos.x, pos.y);

        if (_size != _oldSize)
        {
            const auto regionMax = ImGui::GetContentRegionMax();
            const auto regionMin = ImGui::GetWindowContentRegionMin();
            _innerSize = FSize2(regionMax.x - regionMin.x, regionMax.y - regionMin.y);
            onSizeChanged->trigger(_size, _innerSize);
            _oldSize = _size;
        }
    }

    bool BaseFloatEWC::beginWindowDraw()
    {
        if (_windowTitle.isEmpty())
        {
            _windowTitle = getComponentName();
            debugLog("Window title for window '{}' wasn't set. Restored from the component name."_f
                     << getComponentName());
        }

        ImGui::SetNextWindowSizeConstraints(glm::vec2(_minWindowSize.width, _minWindowSize.height),
                                            glm::vec2(FLT_MAX, FLT_MAX));

        if (_isFitContent)
        {
            ImGui::SetNextWindowSize(glm::vec2(0, 0), ImGuiCond_Always);
        }

        for (auto [style, val] : _styles)
        {
            ImGui::PushStyleVar(style, val);
        }

        bool prevEnabledState = _isEnabled;
        const auto res = ImGui::Begin(getWindowTitleWithIcon().c_str(), &_isEnabled, _windowFlags);
        if (_wasFocusRequested)
        {
            ImGui::SetWindowFocus(getWindowTitleWithIcon().c_str());
            _wasFocusRequested = false;
        }
        if (prevEnabledState != _isEnabled)
        {
            if (!_isEnabled)
            {
                // emulate closing logic
                closeWindow();
            }
        }

        ImGui::PopStyleVar(static_cast<int>(_styles.size()));

        return res;
    }

    void BaseFloatEWC::endWindowDraw()
    {
        ImGui::End();
    }

    void BaseFloatEWC::onPreInitialize()
    {
        BaseEWC::onPreInitialize();
    }

    void BaseFloatEWC::onInitialize()
    {
        BaseComponent::onInitialize();

        GetCacheSystem().tryRead(*this);
    }

    void BaseMenuBarEWC::onInitialize()
    {
        BaseEWC::onInitialize();
    }

    bool BaseMenuBarEWC::beginWindowDraw()
    {
        return ImGui::BeginMainMenuBar();
    }

    void BaseMenuBarEWC::endWindowDraw()
    {
        ImGui::EndMainMenuBar();
    }

    void BaseModalPopUp::open(StringAtom text)
    {
        if (_hasOpenRequest)
        {
            warnLog("Can't open second time BaseModalPopUp. It's already processing the request.");
            return;
        }
        _caption = std::move(text);
        _hasOpenRequest = true;
        openWindow();
    }

    void BaseModalPopUp::onInitialize()
    {
        BaseFloatEWC::onInitialize();
    }

    void BaseModalPopUp::onDraw()
    {
    }

    bool BaseModalPopUp::beginWindowDraw()
    {
        if (_caption.isEmpty())
        {
            // Enabled without open(): the cache restores a pop-up that was open on exit.
            closeWindow();
            return false;
        }

        if (_hasOpenRequest)
        {
            ImGui::OpenPopup(_caption.c_str());
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                                    glm::vec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(getInitialPopupSize(), ImGuiCond_Appearing);
            _hasOpenRequest = false;
        }
        const bool isDrawn = ImGui::BeginPopupModal(_caption.c_str(), nullptr,
                                                    _windowFlags | ImGuiWindowFlags_NoCollapse);
        if (!isDrawn && !ImGui::IsPopupOpen(_caption.c_str()))
        {
            // ImGui closed the popup itself, e.g. because another one was opened over it.
            closeWindow();
        }
        return isDrawn;
    }

    bool BaseModalPopUp::isConfirmedByKey() const
    {
        return isWaitingForAnswer()
               && (ImGui::IsKeyPressed(ImGuiKey_Enter, false)
                   || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
    }

    bool BaseModalPopUp::isCancelledByKey() const
    {
        return isWaitingForAnswer() && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    }

    bool BaseModalPopUp::isWaitingForAnswer() const
    {
        return !_hasCloseRequest && !ImGui::IsWindowAppearing();
    }

    void BaseModalPopUp::onClose()
    {
        BaseFloatEWC::onClose();
    }

    void BaseModalPopUp::onOpen()
    {
        BaseFloatEWC::onOpen();
    }

    void BaseModalPopUp::preOpenedEndWindowDraw()
    {
        // Unlike ImGui::End(), EndPopup() is allowed only when the popup was begun.
        ImGui::EndPopup();
    }

    void BaseModalPopUp::endWindowDraw()
    {
        // BaseFloatEWC::endWindowDraw(); // - don't call it.
    }

} // namespace NX
