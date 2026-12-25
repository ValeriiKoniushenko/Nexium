// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ThumbnailFile.h"

#include "AssetsManagerWindow.h"
#include "Editor/EditorIntegration.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/ToastNotifications.h"
#include "Editor/Windows/Editors/TextEditor.h"
#include "Editor/Windows/ModalPopUp.h"
#include "Foundation/Configs.h"
#include "ImGui/imgui.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/Scene.h"

#include <array>
#include <chrono>
#include <format>
#include <iomanip>
#include <sstream>

using namespace NX;
using namespace Foundation;

namespace
{
    std::string PrettyBytes(uint64_t bytes)
    {
        static const std::array<const char*, 6> suffixes = { "B", "KB", "MB", "GB", "TB", "PB" };

        if (bytes == 0)
        {
            return "0 B";
        }

        int i = 0;
        auto count = static_cast<double>(bytes);

        while (count >= 1024.0 && i < static_cast<int>(suffixes.size()) - 1)
        {
            count /= 1024.0;
            ++i;
        }

        std::ostringstream out;
        out << std::fixed << std::setprecision(count < 10 ? 2 : (count < 100 ? 1 : 0)) << count
            << ' ' << suffixes[i];

        return out.str();
    }
} // namespace

namespace NX
{

    ThumbnailFile::ThumbnailFile(const ThumbnailActions& actions, const ImTextureID texture,
                                 const std::filesystem::directory_entry& entry,
                                 const bool isSelected, const bool canPaste)
        : _path{ entry.path() },
          _textureId{ texture },
          _isDirectory{ entry.is_directory() },
          _isRegularFile{ entry.is_regular_file() },
          _isSelected{ isSelected },
          _canPaste{ canPaste },
          _actions{ actions }
    {
        _fileName = _path.filename().generic_string();
    }

    void ThumbnailFile::draw()
    {
        {
            ImGui::BeginGroup();
            drawImageButton();

            requestOpenSelectedPath();

            try
            {
                drawContextMenu();
            }
            catch (const std::exception& e)
            {
                Editor::NotificationPopUp::Error(e.what()).show();
            }

            const auto labelStartX = ImGui::GetCursorPosX();
            const auto labelSize = ImGui::CalcTextSize(_fileName.c_str(), nullptr, false, _size.x);
            if (labelSize.x < _size.x)
            {
                ImGui::SetCursorPosX(labelStartX + (_size.x - labelSize.x) * 0.5f);
            }

            ImGui::PushTextWrapPos(labelStartX + _size.x);
            ImGui::TextUnformatted(_fileName.c_str());
            ImGui::PopTextWrapPos();

            ImGui::EndGroup();
        }

        if (ImGui::IsItemHovered())
        {
            drawToolTip();
        }

        openSelectedPath();
    }

    void ThumbnailFile::openSelectedPath()
    {
        if (_needOpen)
        {
            if (_isDirectory)
            {
                _actions.open(_path);
            }
            else if (_isRegularFile)
            {
                AssetsManagerWindowEWC::TryToOpenFile(std::filesystem::directory_entry(_path));
            }
        }
    }

    void ThumbnailFile::requestOpenSelectedPath()
    {
        if (ImGui::IsItemHovered()
            && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)
                || ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
        {
            _needOpen = true;
        }
    }

    void ThumbnailFile::drawToolTip()
    {
        // TODO: needs tooltip logic integration

        ImGui::BeginTooltip();

        const auto& path = _path;

        ImGui::Text("Name:      %s", _fileName.c_str());

        {
            std::error_code ec;
            const auto fsTime = std::filesystem::last_write_time(path, ec);

            if (!ec)
            {
                const auto sysTime = std::chrono::clock_cast<std::chrono::system_clock>(fsTime);

                ImGui::Text("Modified:  %s", std::format("{}", sysTime).c_str());
            }
            else
            {
                ImGui::Text("Modified:  N/A");
            }
        }

        ImGui::Text("Location:  %s", path.generic_string().c_str());

        if (_isRegularFile)
        {
            std::error_code ec;
            const auto size = std::filesystem::file_size(path, ec);

            if (!ec)
            {
                ImGui::Text("File size: %s", PrettyBytes(size).c_str());
            }
            else
            {
                ImGui::Text("File size: N/A");
            }
        }

        ImGui::EndTooltip();
    }

    void ThumbnailFile::drawImageButton()
    {
        _size -= ImGui::GetStyle().FramePadding * 2.f;

        const auto styleColor = _isSelected ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered)
                                            : glm::vec4{ 0, 0, 0, 0 };

        ImGui::PushStyleColor(ImGuiCol_Button, styleColor);
        ImGui::ImageButton(_fileName.c_str(), _textureId, _size);
        ImGui::PopStyleColor();

        if (_actions.select)
        {
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
            {
                _actions.select(_path, ImGui::GetIO().KeyCtrl);
            }
            else if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
            {
                if (!_isSelected)
                {
                    _actions.select(_path, false);
                }
            }
        }

        _size += ImGui::GetStyle().FramePadding * 2.f;
    }

    void ThumbnailFile::deleteSelectedFileOrFiles()
    {
        const bool deleteMultiple = _actions.isMultiSelection && _actions.isMultiSelection(_path);
        if (deleteMultiple)
        {
            const auto removeSelected = _actions.removeSelected;

            ModalPopUp::Open("Do you really want to delete selected files?",
                             [removeSelected](bool isOk)
                             {
                                 if (isOk && removeSelected)
                                 {
                                     removeSelected();
                                 }
                             });
        }
        else
        {
            const auto pathCopy = _path;
            const auto remove = _actions.remove;
            const auto isDirectory = _isDirectory;
            ModalPopUp::Open("Do you really want to delete the {}: {}?"_f
                                 << (isDirectory ? "directory" : "file")
                                 << pathCopy.generic_string(),
                             [remove, pathCopy](const bool isOk)
                             {
                                 if (isOk && remove)
                                 {
                                     remove(pathCopy);
                                 }
                             });
        }
    }

    void ThumbnailFile::drawContextMenu()
    {
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        {
            ImGui::OpenPopup(_fileName.c_str());
        }

        if (ImGui::BeginPopup(_fileName.c_str()))
        {
            if (ImGui::MenuItem(ICON_FA_FOLDER_OPEN_O " Open"))
            {
                _needOpen = true;
            }
            if (_path.extension().generic_string() == ".nx")
            {
                if (ImGui::MenuItem(ICON_FA_FILE_CODE_O " Open with text editor"))
                {
                    GetEditor()->showWindow<TextEditorEWC>("", _path.generic_string().data());
                }
            }

            if (ImGui::MenuItem(ICON_FA_FILES_O " Copy"))
            {
                _actions.copy(_path);
            }
            if (ImGui::MenuItem(ICON_FA_SCISSORS " Cut"))
            {
                _actions.cut(_path);
            }
            if (_canPaste && _isDirectory && ImGui::MenuItem(ICON_FA_ARROW_DOWN " Paste"))
            {
                _actions.paste(_path);
            }

            if (ImGui::MenuItem(ICON_FA_PENCIL " Rename"))
            {
                _actions.rename(_path);
            }

            if (IsImageFileExtension(_path))
            {
                if (ImGui::MenuItem(ICON_FA_CODE_FORK " Inherit to .nxtex"))
                {
                    auto errorMessage
                        = TextureAsset::InheritImageToTexture(_path, Config::Path::projectAbsPath);
                    if (!errorMessage.empty())
                    {
                        Editor::NotificationPopUp::Error(errorMessage.data()).show();
                    }
                }
            }

            if (ImGui::MenuItem(ICON_FA_TRASH " Delete selected file[s]"))
            {
                deleteSelectedFileOrFiles();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Open in explorer"))
            {
                if (_actions.openInExplorer)
                {
                    _actions.openInExplorer(_path);
                }
            }

            const auto weakAsset
                = GetAssetsManager()->getWeakEcsAssetByPath(_path.generic_string());
            if (auto asset = weakAsset.tryLoad(); asset && asset->getTags() & Tag_WorldObject)
            {
                if (ImGui::MenuItem("Spawn on scene"))
                {
                    GetGameScene()->addBlueprintObjectToScene(asset, "");
                }
            }

            ImGui::EndPopup();
        }
    }

} // namespace NX
