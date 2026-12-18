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

#include "Core/BaseAssert.h"
#include "Core/IntrusivePtr.h"
#include "Editor/Gizmo/SceneGizmo.h"
#include "Foundation/BaseLog.h"
#include "NxWorld/Framework/Input/InputController.h"
#include "ObjectPicker.h"
#include "ToastNotifications.h"
#include "Windows/BaseWindow.h"

#include <set>

namespace NX
{
    class SceneManager;

    /// Core editor class managing GUI windows and editor lifecycle.
    ///
    /// Provides initialization, ticking, and management of editor windows.
    /// Also handles font configuration and ImGui setup.
    class GameEditor : public Foundation::BaseLog
    {
    public:
        static const int defaultEditorImGuiFlags;

    public:
        GameEditor() = default;
        GameEditor& operator=(const GameEditor&) = delete;
        GameEditor& operator=(GameEditor&&) = delete;
        GameEditor(const GameEditor&) = delete;
        GameEditor(GameEditor&&) = delete;
        ~GameEditor() override;

        void preInitialize();
        void initialize();

        void tick(float delta);

        [[nodiscard]] bool isEnabled() const noexcept { return _isEnabled; }
        void setIsEnabled(bool v) noexcept { _isEnabled = v; }

        /// Register a new editor window of type T.
        /// Initializes it and sets its initial enabled state.
        /// @tparam T Type of the editor window component.
        /// @param isEnabled Whether the window is enabled initially.
        /// @return Shared a pointer to the newly registered window.
        template<IsEditorWindowComponent T>
        T::Ptr registerNewWindow(bool isEnabled = false)
        {
            return IntrusivePtr<T>(
                static_cast<T*>(registerNewWindow(T::Create(), isEnabled).get()));
        }

        IntrusivePtr<BaseEWC> registerNewWindow(IntrusivePtr<BaseEWC> wnd, bool isEnabled = false);

        /// Find a window by type and optional name regex.
        /// @tparam WindowT Type of window to search for (default is BaseEWC).
        /// @param regexName Regular expression to match the window title.
        /// @return Pointer to the first matching window or nullptr if none found.
        template<IsEditorWindowComponentOrBase WindowT>
        [[nodiscard]] WindowT* getWindow(const StringAtom& regexName = "")
        {
            for (auto&& windowIntrusive : _windows)
            {
                auto* wnd = windowIntrusive.get();
                if (!Verify(wnd))
                {
                    continue;
                }

                if (auto* casted = dynamic_cast<WindowT*>(wnd))
                {
                    if (!regexName.isEmpty())
                    {
                        if (casted->getWindowTitle().regexMatch(regexName))
                        {
                            return casted;
                        }
                        continue;
                    }

                    return casted;
                }
            }

            return nullptr;
        }

        template<IsEditorWindowComponentOrBase WindowT>
        [[nodiscard]] const WindowT* getWindow(const StringAtom& regexName = "") const
        {
            return const_cast<GameEditor*>(this)->getWindow<WindowT>(regexName);
        }

        template<IsEditorWindowComponentOrBase WindowT, class... ArgsT>
        void tryToOpenWindow(const StringAtom& regexName = "", ArgsT&&... args)
        {
            auto* wnd = dynamic_cast<WindowT*>(getWindow<WindowT>(regexName));
            if (!wnd)
            {
                criticalLogAndAssert(
                    "Can't get a window '{}'. Probably, this window type wasn't registered"_f
                    << WindowT::componentType);
                return;
            }
            wnd->open(std::forward<ArgsT>(args)...);
        }

        /// Show and enable a window matching the type and regex name.
        /// Optionally, pass string arguments to the window.
        /// @tparam WindowT Type of window to show (default is BaseEWC).
        /// @param regexName Regular expression to match the window title.
        /// @param args Optional arguments to pass to the window.
        template<IsEditorWindowComponentOrBase WindowT = BaseEWC>
        void showWindow(const StringAtom& regexName = "", const StringAtom& args = ""_atom)
        {
            if (auto* wnd = getWindow<WindowT>(regexName))
            {
                wnd->openWindow(args);
            }
        }

        /// Totally destroy the object. Will call automatically at the destructor.
        void destroy();

        [[nodiscard]] spdlog::logger* getLogger() const override;

        void writeToCache();
        void readFromCache();

        /// What to tell the user after saving everything: scenes that are playing are not saved.
        [[nodiscard]] static Editor::NotificationPopUp MakeSaveNotification(
            const SceneManager& scenes);

    public:
        Editor::NotificationPopUpManager notifications;
        RawBackend::GL::RenderTargetToTexture sceneRenderTarget;

        [[nodiscard]] InputController* getInputController() const noexcept
        {
            return _inputController.get();
        }

    protected:
        void setupImGuiStyles();
        [[nodiscard]] bool needToDraw();
        void setupShortcuts();

    private:
        /// @param additive true for Shift+click: extend the selection instead of replacing it
        void handleMouseClick(bool additive);
        /// Draw the transform gizmo of the single selected object over the game viewport canvas.
        void drawGizmo();
        void responseOnPick(NX::Transformable* object, bool additive);

    protected:
        InputController::Ptr _inputController;
        DelegateSubscriberPoolGuard _subscriptionPool;
        std::vector<BaseEWC::Ptr> _windows;
        std::set<StringAtom> _windowTypes;
        SceneGizmo _gizmo;
        bool _gizmoBlocksPicking = false;
        bool _isInitImGui = false;
        bool _isEnabled = true;
    };
} // namespace NX
