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
#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "Editor/Windows/BaseWindow.h"
#include "JustReflectMe/Adapter.h"

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace NX
{
    CLASS();
    class RenamePopUpWindow : public BaseModalPopUp
    {
        ECS_DECL_NO_CNSTR(RenamePopUpWindow, NX::BaseModalPopUp);

    public:
        explicit RenamePopUpWindow(const StringAtom& name = ""_atom);

        using RenameCallbackT = std::function<void(const std::filesystem::path& oldPath,
                                                   const std::filesystem::path& newPath)>;

        struct ToastNotification
        {
            std::string text;
            float lifetime = 3.f;
            float elapsed = 0.f;
        };

    public:
        void open(const StringAtom& text, const std::filesystem::path& path,
                  RenameCallbackT onRenameCallback);

        static void Open(const StringAtom& text, const std::filesystem::path& path,
                         RenameCallbackT onRenameCallback);

    protected:
        void onDraw() override;
        void onOpen() override;
        void onClose() override;

        /// The height fits the content.
        [[nodiscard]] glm::vec2 getInitialPopupSize() const override { return { 400.f, 0.f }; }

        void applyChangesAndCloseWindow();
        void cancelChangesAndCloseWindow();

    private:
        [[nodiscard]] bool ContainsInvalidFilenameCharacter(std::string_view value);
        [[nodiscard]] bool renamePath(const std::string& newName);

    private:
        Gui::VerticalLayout _layout;

        Gui::Label* _label{ nullptr };
        Gui::Button* _applyButton{ nullptr };
        Gui::Button* _cancelButton{ nullptr };
        Gui::TextInput* _fileNameInput{ nullptr };
        Gui::Label* _errorLabel{ nullptr };
        RenameCallbackT _onRenameCallback;

        std::filesystem::path _renameToPath;
    };
} // namespace NX

#include "RenamePopUpWindow.generated.h" // added by the code generator. Better don't move it.
