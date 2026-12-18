// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "RenamePopUpWindow.h"

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/Label.h"
#include "ImGui/imgui.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"

#include <algorithm>
#include <ranges>
#include <utility>

using namespace NX;

namespace
{
    std::string TrimWhitespace(std::string value)
    {
        const auto isNotSpace = [](unsigned char ch) { return !std::isspace(ch); };

        value.erase(value.begin(), std::ranges::find_if(value, isNotSpace));
        value.erase(std::ranges::find_if(std::views::reverse(value), isNotSpace).base(),
                    value.end());

        return value;
    }
} // namespace

namespace NX
{
    ECS_IMPL(RenamePopUpWindow);

    RenamePopUpWindow::RenamePopUpWindow(const StringAtom& name)
        : BaseModalPopUp(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Rename window"_atom);
        }
    }

    void RenamePopUpWindow::open(const StringAtom& text, const std::filesystem::path& path,
                                 std::function<void(const std::filesystem::path& oldPath,
                                                    const std::filesystem::path& newPath)>
                                     onRenameCallback)
    {
        if (_hasOpenRequest)
        {
            warnLog(
                "Can't open second time RenamePopUpWindow. It's already processing the "
                "request.");
            return;
        }
        BaseModalPopUp::open(text);

        _onRenameCallback = std::move(onRenameCallback);
        _renameToPath = path;
        _errorLabel->setText("");
        _fileNameInput->setInputtedData(path.filename().generic_string());
        _fileNameInput->requestFocus();
        _fileNameInput->requestSelectAll();
    }

    void RenamePopUpWindow::Open(const StringAtom& text, const std::filesystem::path& path,
                                 std::function<void(const std::filesystem::path& oldPath,
                                                    const std::filesystem::path& newPath)>
                                     onRenameCallback)
    {
        GetEditor()->tryToOpenWindow<RenamePopUpWindow>("", std::move(text), path,
                                                        onRenameCallback);
    }

    void RenamePopUpWindow::onDraw()
    {
        BaseModalPopUp::onDraw();
        _layout.tick(GetWorld()->getTimeDelta());

        if (isCancelledByKey())
        {
            cancelChangesAndCloseWindow();
        }
        else if (isConfirmedByKey())
        {
            applyChangesAndCloseWindow();
        }
    }

    void RenamePopUpWindow::onOpen()
    {
        BaseModalPopUp::onOpen();

        _label = _layout.addChildComponent<Gui::Label>("New name");
        _fileNameInput = _layout.addChildComponent<Gui::TextInput>();
        _fileNameInput->setFlex(Gui::Flex::FlexWidth);

        auto* hLayout = _layout.addChildComponent<Gui::HorizontalLayout>();

        _applyButton = hLayout->addChildComponent<Gui::Button>("Apply");
        _applyButton->setFlex(Gui::Flex::FlexWidth);
        _cancelButton = hLayout->addChildComponent<Gui::Button>("Cancel");
        _cancelButton->setFlex(Gui::Flex::FlexWidth);

        // Always in the layout: the pop-up gets its height when it opens, before any error.
        _errorLabel = _layout.addChildComponent<Gui::Label>();
        _errorLabel->setFlex(Gui::Flex::FlexWidth);
        _errorLabel->setTextColor(
            Color4::From(NormColor4(ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled))));

        _subscriptionPool << _applyButton->onClick->subscribeAndGetID(
            [this]() { applyChangesAndCloseWindow(); });
        _subscriptionPool << _cancelButton->onClick->subscribeAndGetID(
            [this]() { cancelChangesAndCloseWindow(); });
    }

    void RenamePopUpWindow::onClose()
    {
        BaseModalPopUp::onClose();
        _renameToPath.clear();
        _layout.removeAllChildren();
        _label = nullptr;
        _applyButton = nullptr;
        _cancelButton = nullptr;
        _fileNameInput = nullptr;
        _errorLabel = nullptr;
        _onRenameCallback = {};
    }

    void RenamePopUpWindow::applyChangesAndCloseWindow()
    {
        if (renamePath(_fileNameInput->getInputtedData()))
        {
            ImGui::CloseCurrentPopup();
            closeWindow();
        }
    }

    void RenamePopUpWindow::cancelChangesAndCloseWindow()
    {
        ImGui::CloseCurrentPopup();
        closeWindow();
    }

    bool RenamePopUpWindow::renamePath(const std::string& newName)
    {
        const auto normalizedName = TrimWhitespace(newName);
        if (normalizedName.empty())
        {
            _errorLabel->setText("Name can't be empty.");
            return false;
        }

        if (normalizedName.size() > 255)
        {
            _errorLabel->setText("Name is too long.");
            return false;
        }

        if (ContainsInvalidFilenameCharacter(normalizedName))
        {
            _errorLabel->setText("Name contains invalid characters.");
            return false;
        }

        if (normalizedName.back() == '.')
        {
            _errorLabel->setText("Name can't end with a dot.");
            return false;
        }

        const std::filesystem::path newNamePath(normalizedName);
        if (normalizedName == "." || normalizedName == ".." || newNamePath.is_absolute()
            || newNamePath.has_parent_path())
        {
            _errorLabel->setText("Name can't contain path separators.");
            return false;
        }

        const auto oldName = _renameToPath.filename().generic_string();
        if (normalizedName == oldName)
        {
            return true;
        }

        const auto newPath = _renameToPath.parent_path() / normalizedName;
        if (std::filesystem::exists(newPath))
        {
            _errorLabel->setText("A file or folder with this name already exists.");
            return false;
        }

        std::error_code ec;
        std::filesystem::rename(_renameToPath, newPath, ec);
        if (ec)
        {
            _errorLabel->setText(ec.message().c_str());
            errorLog("Can't rename file from: '{}' to '{}'. Reason: {}"_f
                     << oldName << normalizedName << ec.message());
            return false;
        }

        if (_onRenameCallback)
        {
            _onRenameCallback(_renameToPath, newPath);
        }
        return true;
    }

    bool RenamePopUpWindow::ContainsInvalidFilenameCharacter(std::string_view value)
    {
        static constexpr std::string_view invalidChars = "<>:\"/\\|?*";

        return std::ranges::any_of(value,
                                   [](unsigned char ch)
                                   {
                                       return ch < 32
                                              || invalidChars.find(static_cast<char>(ch))
                                                     != std::string_view::npos;
                                   });
    }
} // namespace NX
