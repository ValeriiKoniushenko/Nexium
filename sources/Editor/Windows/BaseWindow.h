// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor

#pragma once

#include "Core/Delegate.h"
#include "Core/Size.h"
#include "Foundation/Interfaces/DataStream.h"
#include "NxFundamental/ECS/BaseComponent.h"
#include "NxFundamental/ResourceManagement/JsonAdapter.h"

namespace NX
{
    using NX::BaseComponent;

    /// BaseEditorWindowComponent or briefly BaseEWC
    CLASS();
    class BaseEWC : public NX::BaseComponent, public Foundation::IDataIO
    {
        ECS_DECL(BaseEWC, NX::BaseComponent);

    public:
        BaseEWC(const BaseEWC&) = default;
        BaseEWC(BaseEWC&&) = default;
        BaseEWC& operator=(const BaseEWC&) = default;
        BaseEWC& operator=(BaseEWC&&) = default;
        ~BaseEWC() override = default;

        [[nodiscard]] const StringAtom& getWindowTitle() const;

        virtual void putArguments(const StringAtom& args) {}

        [[nodiscard]] virtual const char* getIcon() { return nullptr; }

        [[nodiscard]] StringAtom getWindowTitleWithIcon();

        void openWindow(const StringAtom& args = ""_atom);

        void closeWindow();

        void requestFocus() noexcept;

        [[nodiscard]] StringAtom getCacheHash() const override;
        [[nodiscard]] Tag getTags() const override;
        void onPostDeserialize(AbstractComponent* obj, const RLogsCollector& logs) override;

    protected:
        virtual void onOpen() {}

        virtual void onClose();

        void onTick(float delta) final;

        virtual void onUpdate() {}

        virtual void onDraw() = 0;

        [[nodiscard]] virtual bool beginWindowDraw() = 0;

        virtual void endWindowDraw() = 0;

        virtual void preOpenedEndWindowDraw() {}

        [[nodiscard]] bool canBeShown() const { return _isEnabled; }

    protected:
        DelegateSubscriberPoolGuard _subscriptionPool;

        StringAtom _windowTitle;
        int /*ImGuiWindowFlags*/ _windowFlags = 0;
        bool _wasFocusRequested = false;
        bool _isOpen = false;
        bool _isDrawing = false;
        bool _hasCloseRequest = false;
    };

    template<class T>
    concept IsEditorWindowComponent
        = std::derived_from<std::remove_reference_t<T>, BaseEWC> && NX::IsComponent<T>;

    template<class T>
    concept IsEditorWindowComponentOrVoid = IsEditorWindowComponent<T> || std::is_void_v<T>;

    template<class T>
    concept IsEditorWindowComponentOrBase = IsEditorWindowComponent<T> || std::same_as<T, BaseEWC>;

    CLASS();
    class BaseFloatEWC : public BaseEWC
    {
        ECS_DECL(BaseFloatEWC, NX::BaseEWC);

    public:
        [[nodiscard]] FSize2 getWindowSize() const noexcept { return _size; }
        [[nodiscard]] FSize2 getInnerWindowSize() const noexcept { return _innerSize; }

        void setFitContent(bool v);

        [[nodiscard]] bool isFitContent() const noexcept { return _isFitContent; }

        [[nodiscard]] bool isFocused() const noexcept { return _isFocused; }
        [[nodiscard]] bool isHovered() const noexcept { return _isHovered; }

        [[nodiscard]] glm::vec2 getPosition() const noexcept { return _position; }
        [[nodiscard]] glm::vec2 getInnerPosition() const noexcept { return _innerPosition; }

        /// will be called while the window's size changing
        /// @param FSize2 new outer(full) size
        /// @param FSize2 new inner size
        Delegate<void(FSize2, FSize2)>::Ptr onSizeChanged
            = Delegate<void(FSize2, FSize2)>::Create();

    protected:
        void onPreInitialize() override;
        void onInitialize() override;

        void onUpdate() override;

        [[nodiscard]] bool beginWindowDraw() override;

        void endWindowDraw() override;

    protected:
        FIELD();
        Core::FSize2 _minWindowSize = Core::FSize2(200.f, 200.f);
        // Window geometry written by ImGui every frame and cached between runs.
        FIELD(R::Meta(ReadOnly));
        Core::FSize2 _size;
        FIELD(R::Meta(ReadOnly));
        Core::FSize2 _innerSize;
        FIELD(R::Meta(ReadOnly));
        Core::FSize2 _oldSize = Core::FSize2{ -1, -1 };
        FIELD(R::Meta(ReadOnly));
        glm::vec2 _position = glm::vec2{};
        FIELD();
        glm::vec2 _innerPosition = glm::vec2{};
        FIELD();
        bool _isFitContent = false;

        bool _isFocused = false;
        bool _isHovered = false;
        std::unordered_map<int /*ImGuiStyleVar_*/, float> _styles;
    };

    CLASS();
    class BaseMenuBarEWC : public BaseEWC
    {
        ECS_DECL(BaseMenuBarEWC, NX::BaseEWC);

    protected:
        void onInitialize() override;

    protected:
        [[nodiscard]] bool beginWindowDraw() override;

        void endWindowDraw() override;
    };

    CLASS();
    class BaseModalPopUp : public BaseFloatEWC
    {
        ECS_DECL(BaseModalPopUp, NX::BaseFloatEWC);

    public:
        void open(StringAtom text);

    protected:
        void onInitialize() override;
        void onDraw() override;
        void onOpen() override;
        void onClose() override;
        void preOpenedEndWindowDraw() override;
        void endWindowDraw() override;

        [[nodiscard]] bool beginWindowDraw() override;

    protected:
        [[nodiscard]] virtual glm::vec2 getInitialPopupSize() const
        {
            return glm::vec2(500.f, 600.f);
        }

        /// Enter or keypad Enter. Ask after ticking the buttons: Enter also presses the focused
        /// one, and once a button has closed the pop-up there is nothing left to confirm.
        [[nodiscard]] bool isConfirmedByKey() const;

        /// Escape. Ask after ticking the buttons, like isConfirmedByKey().
        [[nodiscard]] bool isCancelledByKey() const;

        /// False when a button has closed the pop-up, and in its first frame: a key pressed then
        /// is the one that opened it, e.g. Enter on a menu item.
        [[nodiscard]] bool isWaitingForAnswer() const;

        StringAtom _caption;

        bool _hasOpenRequest = false;
    };

} // namespace NX

#include "BaseWindow.generated.h" // added by the code generator. Better don't move it.
