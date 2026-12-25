// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "AssetsManagerWindow.h"

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/Spacer.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/Windows/Editors/NxTextureEditor.h"
#include "Editor/Windows/Editors/TextEditor.h"
#include "Editor/Windows/ImageViewer.h"
#include "Editor/Windows/ModalCreateBlueprint.h"
#include "Editor/Windows/ModalPopUp.h"
#include "Editor/Windows/NxECSBasedEditor.h"
#include "Foundation/Configs.h"
#include "ImGui/imgui.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"
#include "RenamePopUpWindow.h"
#include "ThumbnailFile.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>

using NodeType = NX::AssetsManager::NodeType;
using namespace NX;

namespace
{
    /// Whether `path` is somewhere below `folder`.
    bool IsInside(const std::filesystem::path& path, const std::filesystem::path& folder)
    {
        std::error_code ec;
        const auto rel = std::filesystem::relative(path, folder, ec);
        return !rel.empty() && rel != "." && *rel.begin() != "..";
    }

} // namespace

namespace NX
{
    ECS_IMPL(AssetsManagerWindowEWC);

    AssetsManagerWindowEWC::AssetsManagerWindowEWC(const StringAtom& name)
        : BaseFloatEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Assets"_atom);
        }
    }

    const char* AssetsManagerWindowEWC::getIcon()
    {
        return ICON_FA_FOLDER;
    }

    void AssetsManagerWindowEWC::TryToOpenFile(const std::filesystem::directory_entry& entry)
    {
        if (!entry.is_regular_file())
        {
            return;
        }

        auto* editor = GetEditor();
        if (!editor)
        {
            return;
        }

        const auto type = AssetsManager::GetNodeType(entry);
        const auto path = Core::StringAtom::Intern(entry.path().generic_string());
        if (type == NodeType::Code || type == NodeType::Default)
        {
            editor->showWindow<TextEditorEWC>("", path);
        }
        else if (type == NodeType::Image)
        {
            editor->showWindow<ImageViewerEWC>("", path);
        }
        else if (type == NodeType::NxFile)
        {
            TryToOpenNxFile(entry);
        }
    }

    void AssetsManagerWindowEWC::TryToOpenNxFile(const std::filesystem::directory_entry& entry)
    {
        if (AssetsManager::GetNodeType(entry) != NodeType::NxFile)
        {
            return;
        }

        auto* editor = GetEditor();
        if (!editor)
        {
            return;
        }

        const auto path = Core::StringAtom::Intern(entry.path().generic_string());
        const auto ext = entry.path().extension().generic_string();
        if (ext == ECSAsset::fileExtension)
        {
            editor->showWindow<NxECSBasedEditorEWC>("", path);
        }
        else if (ext == NXTexture::AssetT::fileExtension)
        {
            editor->showWindow<NxTextureEditorEWC>("", path);
        }
    }

    void AssetsManagerWindowEWC::tryOpenParentDir()
    {
        if (_openedPath.has_parent_path())
        {
            openPath(_openedPath.parent_path());
        }
    }

    void AssetsManagerWindowEWC::tryOpenPath(const std::filesystem::path& p)
    {
        if (std::filesystem::exists(p))
        {
            openPath(p);
        }
    }

    void AssetsManagerWindowEWC::onPreInitialize()
    {
        BaseFloatEWC::onPreInitialize();
    }

    void AssetsManagerWindowEWC::createGui()
    {
        _nodeTypesData = {
            {
                NodeType::Default,
                GetAssetsManager()->getTexture("data/assets/baked/document.nxtex"_atom),
            },
            {
                NodeType::Code,
                GetAssetsManager()->getTexture("data/assets/baked/code_document.nxtex"_atom),
            },
            {
                NodeType::Image,
                GetAssetsManager()->getTexture("data/assets/baked/image_document.nxtex"_atom),
            },
            {
                NodeType::Folder,
                GetAssetsManager()->getTexture("data/assets/baked/folder.nxtex"_atom),
            },
            {
                NodeType::NxFile,
                GetAssetsManager()->getTexture("data/assets/baked/nxfile.nxtex"_atom),
            },
        };

        // Folder tree
        const auto treeGap = ImGui::GetStyle().ItemSpacing;
        _treeHeader.setPaddings(treeGap.x, treeGap.x, treeGap.y, treeGap.y);

        auto* createBlueprint = _treeHeader.addChildComponent<Gui::Button>("Create Blueprint");
        createBlueprint->setFlex(Gui::Flex::FlexWidth);
        _subscriptionPool << createBlueprint->onClick->subscribeAndGetID(
            [] { ModalCreateBlueprintEWC::Open("Create Blueprint"); });

        const auto gap = ImGui::GetStyle().WindowPadding.x;

        // Structure
        _toolbarLayout.setPaddings(glm::vec4(gap));

        _upOneLevelButton = _toolbarLayout.addChildComponent<Gui::Button>(ICON_FA_LEVEL_UP);
        _toolbarLayout.addChildComponent<Gui::Spacer>();
        _homeButton = _toolbarLayout.addChildComponent<Gui::Button>(ICON_FA_HOME);
        _refreshButton = _toolbarLayout.addChildComponent<Gui::Button>(ICON_FA_REFRESH);
        _pathInput = _toolbarLayout.addChildComponent<Gui::TextInput>();
        _toolbarLayout.addChildComponent<Gui::Spacer>();
        _filterInput = _toolbarLayout.addChildComponent<Gui::TextInput>();

        // Style
        _upOneLevelButton->setWidth(_upOneLevelButton->getHeight());
        _refreshButton->setWidth(_refreshButton->getHeight());
        _homeButton->setWidth(_homeButton->getHeight());
        _pathInput->setFlex(Gui::Flex::FlexWidth);
        _filterInput->setWidth(150.f);
        _filterInput->setPlaceholder("Filter...");

        // Events
        _subscriptionPool << _upOneLevelButton->onClick->subscribeAndGetID([this]()
                                                                           { tryOpenParentDir(); });
        _subscriptionPool << _refreshButton->onClick->subscribeAndGetID([this]() { refresh(); });
        _subscriptionPool << _homeButton->onClick->subscribeAndGetID(
            [this]() { openPath(Foundation::Config::Path::projectAbsPath); });
        _subscriptionPool << _pathInput->onInput->subscribeAndGetID(
            [this](const char* path)
            {
                if (path)
                {
                    tryOpenPath(std::filesystem::path(path));
                }
            });
    }

    void AssetsManagerWindowEWC::onInitialize()
    {
        BaseFloatEWC::onInitialize();
    }

    void AssetsManagerWindowEWC::onOpen()
    {
        BaseFloatEWC::onOpen();
        createGui();

        openPath(getFolderToOpen());

        // passed 'true' to ignore scan of already scanned filesystem on the Engine start.
        refresh(true);
    }

    void AssetsManagerWindowEWC::onClose()
    {
        BaseFloatEWC::onClose();
        _treeHeader.removeAllChildren();
        _toolbarLayout.removeAllChildren();
        _refreshButton = nullptr;
        _homeButton = nullptr;
        _upOneLevelButton = nullptr;
        _pathInput = nullptr;
        _filterInput = nullptr;
        _nodeTypesData.clear();
        _rootCacheNode = {};
        _selectedPath.clear();
        _selectedPaths.clear();
    }

    void AssetsManagerWindowEWC::onDraw()
    {
        drawExplorerTree();
        ImGui::SameLine();
        drawExplorer();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
            && !ImGui::GetIO().WantTextInput)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            {
                tryOpenParentDir();
            }
        }
    }

    void AssetsManagerWindowEWC::onUpdate()
    {
        BaseFloatEWC::onUpdate();
    }

    void AssetsManagerWindowEWC::openPath(const std::filesystem::path& path)
    {
        auto finalPath = path;

        if (finalPath.has_filename() && finalPath.has_extension())
        {
            finalPath = finalPath.remove_filename();
            selectPath(path, false);
        }

        const auto& project = Foundation::Config::Path::projectAbsPath;
        _openedPath = finalPath;
        // Links are not followed: a folder behind a game's linked data/ is still in the project.
        _openedPathInProject = finalPath.lexically_normal().lexically_relative(project);
        if (!_openedPathInProject.empty()
            && (_openedPathInProject == "." || *_openedPathInProject.begin() == ".."))
        {
            _openedPathInProject.clear();
        }
        auto str = finalPath.generic_string();
        if (!str.empty() && (str.back() == '/' || str.back() == '\\'))
        {
            str.pop_back();
        }

        _pathInput->setInputtedData(str);
    }

    std::filesystem::path AssetsManagerWindowEWC::getFolderToOpen() const
    {
        const auto& project = Foundation::Config::Path::projectAbsPath;
        // _openedPath is set only when the window is reopened.
        const auto folder = !_openedPath.empty()           ? _openedPath
                            : _openedPathInProject.empty() ? project
                                                           : project / _openedPathInProject;

        std::error_code ec;
        return std::filesystem::is_directory(folder, ec) ? folder : project;
    }

    void AssetsManagerWindowEWC::copyFrom(const std::filesystem::path& path)
    {
        _isCopy = true;
        _selectedPath = path;
    }

    void AssetsManagerWindowEWC::cutFrom(const std::filesystem::path& path)
    {
        _isCopy = false;
        _selectedPath = path;
    }

    void AssetsManagerWindowEWC::pasteTo(const std::filesystem::path& path)
    {
        // Always a new name: copying a folder to an existing one merges their contents.
        const auto target = getExclusiveFileName(path / _selectedPath.filename());
        if (IsInside(target, _selectedPath))
        {
            // It would copy the copy, and so on until the path is too long.
            errorLog("Can't paste a folder into itself: " + _selectedPath.generic_string());
            return;
        }

        std::error_code er;
        std::filesystem::copy(_selectedPath, target, std::filesystem::copy_options::recursive, er);

        if (er)
        {
            errorLog("Error while copying of file: " + er.message());
        }
        else if (!_isCopy)
        {
            deleteAt(_selectedPath);
        }

        _selectedPath.clear();
        refresh();
    }

    void AssetsManagerWindowEWC::deleteAt(const std::filesystem::path& path)
    {
        std::error_code er;
        std::filesystem::remove_all(path, er);
        if (er)
        {
            errorLog("Error while deleting of file: " + er.message());
            return;
        }

        const auto normalizedPath = Normalize(path);

        if (!_selectedPath.empty() && Normalize(_selectedPath) == normalizedPath)
        {
            _selectedPath.clear();
        }

        std::erase_if(
            _selectedPaths, [&normalizedPath](const std::filesystem::path& selectedPath)
            { return AssetsManagerWindowEWC::Normalize(selectedPath) == normalizedPath; });
        refresh();
    }

    void AssetsManagerWindowEWC::createFolder(const std::filesystem::path& path)
    {
        std::error_code er;
        std::filesystem::create_directory(path, er);
        if (er)
        {
            errorLog("Error while creating of the directory: " + er.message());
        }

        refresh();
    }

    void AssetsManagerWindowEWC::createFolderAutoName(const std::filesystem::path& basePath)
    {
        if (!std::filesystem::exists(basePath))
        {
            errorLog("Attempt to create a folder with non-existing path: "
                     + basePath.generic_string());
            return;
        }

        const std::string baseName = "NewFolder_";
        std::size_t i = 1;
        while (std::filesystem::exists(basePath / (baseName + std::to_string(i))))
        {
            ++i;
        }

        createFolder(basePath / (baseName + std::to_string(i)));
    }

    void AssetsManagerWindowEWC::createFile(const std::filesystem::path& path)
    {
        if (std::filesystem::exists(path))
        {
            errorLog("You are trying to create a file, but a file with such name already exists: "
                     + path.generic_string());
            return;
        }

        std::ofstream file(path);
        file.close();

        refresh();
    }

    void AssetsManagerWindowEWC::createFileAutoName(const std::filesystem::path& basePath)
    {
        if (!std::filesystem::exists(basePath))
        {
            errorLog("Attempt to create a file with non-existing path: "
                     + basePath.generic_string());
            return;
        }

        if (!std::filesystem::exists(basePath / defaultNewFileName))
        {
            createFile(basePath / defaultNewFileName);
            return;
        }

        std::size_t i = 1;
        while (std::filesystem::exists(
            basePath / (std::string(defaultNewFileName) + "_" + std::to_string(i))))
        {
            ++i;
        }

        createFile(basePath / (std::string(defaultNewFileName) + "_" + std::to_string(i)));
    }

    std::filesystem::path AssetsManagerWindowEWC::getExclusiveFileName(
        const std::filesystem::path& path) const
    {
        if (path.empty())
        {
            return path;
        }

        auto filename = path.filename().generic_string();
        auto parentPath = path.parent_path();

        while (std::filesystem::exists(parentPath / filename))
        {
            const auto num = std::atoi(filename.c_str());
            while (!filename.empty() && std::isdigit(filename[0]))
            {
                filename.erase(filename.begin());
            }

            if (!filename.empty() && filename[0] != '_')
            {
                filename = "_" + filename;
            }

            filename = std::to_string(num + 1) + filename;
        }

        return parentPath / filename;
    }

    bool AssetsManagerWindowEWC::isFiltered(const std::filesystem::path& p) const
    {
        if (!_filterInput)
        {
            return false;
        }

        std::string filter = _filterInput->getInputtedData();
        if (filter.empty())
        {
            return false;
        }

        std::string filename = p.filename().generic_string();
        const auto toLower = [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); };

        std::ranges::transform(filter, filter.begin(), toLower);
        std::ranges::transform(filename, filename.begin(), toLower);

        return !filename.contains(filter);
    }

    bool AssetsManagerWindowEWC::isSelected(const std::filesystem::path& p) const
    {
        return std::find(_selectedPaths.begin(), _selectedPaths.end(), p) != _selectedPaths.end();
    }

    void AssetsManagerWindowEWC::saveThumbnailSelectionAfterRename(
        const std::filesystem::path& oldPath, const std::filesystem::path& newPath)
    {
        const auto normOld = Normalize(oldPath);
        if (Normalize(_selectedPath) == normOld)
        {
            _selectedPath = newPath;
        }
        for (auto& p : _selectedPaths)
        {
            if (Normalize(p) == normOld)
            {
                p = newPath;
            }
        }
    }

    ThumbnailActions AssetsManagerWindowEWC::buildThumbnailActions()
    {
        return ThumbnailActions{
            .removeSelected =
                [w = WeakPtr(this)]()
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->deleteSelectedFiles();
                    }
                }
            },
            .cut =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->cutFrom(p);
                    }
                }
            },

            .copy =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->copyFrom(p);
                    }
                }
            },

            .open =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->tryOpenPath(p);
                    }
                }
            },

            .openInExplorer =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    std::error_code ec;
                    const bool isDir = std::filesystem::is_directory(p, ec);

                    if (ec)
                    {
                        AssetsManager::OpenPathFromOSExplorer(p);
                        return;
                    }
                    if (auto weakData = w.tryLoad())
                    {
                        const auto pathToOpen = (w && isDir) ? p : (w ? weakData->_openedPath : p);
                        AssetsManager::OpenPathFromOSExplorer(pathToOpen);
                    }
                }
            },

            .paste =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->pasteTo(p);
                    }
                }
            },

            .remove =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->deleteAt(p);
                    }
                }
            },

            .rename =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                RenamePopUpWindow::Open(
                    "Rename file name", p,
                    [w](const std::filesystem::path& oldP, const std::filesystem::path& newP)
                    {
                        if (w)
                        {
                            if (auto weakData = w.tryLoad())
                            {
                                weakData->saveThumbnailSelectionAfterRename(oldP, newP);
                                weakData->refresh();
                            }
                        }
                    });
            },
            .isMultiSelection =
                [w = WeakPtr(this)](const std::filesystem::path& p)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        return weakData->isSelected(p) && weakData->_selectedPaths.size() > 1;
                    }
                }

                return false;
            },

            .select =
                [w = WeakPtr(this)](const std::filesystem::path& p, bool additive)
            {
                if (w)
                {
                    if (auto weakData = w.tryLoad())
                    {
                        weakData->selectPath(p, additive);
                    }
                }
            },
        };
    }

    std::vector<std::filesystem::directory_entry> AssetsManagerWindowEWC::prepareExplorerEntries()
        const
    {
        std::vector<std::filesystem::directory_entry> entries;

        try
        {
            if (_openedPath.empty())
            {
                warnLog("Can't prepare explorer entries. The input path is empty");
                return {};
            }

            for (const auto& entry : std::filesystem::directory_iterator(_openedPath))
            {
                if (!isFiltered(entry.path()))
                {
                    entries.push_back(entry);
                }
            }
        }
        catch (const std::filesystem::filesystem_error& e)
        {
            criticalLog("Scan error in '{}': {}"_f << _openedPath.generic_string() << e.what());
            return {};
        }

        std::ranges::sort(entries,
                          [](const auto& a, const auto& b)
                          {
                              const bool aDir = a.is_directory();
                              const bool bDir = b.is_directory();

                              if (aDir != bDir)
                              {
                                  return aDir; // folders first
                              }

                              auto an = a.path().filename().string();
                              auto bn = b.path().filename().string();

                              std::ranges::transform(an, an.begin(), ::tolower);
                              std::ranges::transform(bn, bn.begin(), ::tolower);

                              return an < bn;
                          });

        return entries;
    }

    void AssetsManagerWindowEWC::selectPath(const std::filesystem::path& path, const bool additive)
    {
        _selectedPath = path;

        if (additive)
        {
            toggleSelection(path);
            return;
        }

        _selectedPaths.clear();
        _selectedPaths.push_back(path);
    }

    void AssetsManagerWindowEWC::drawExplorerContextMenu()
    {
        if (ImGui::BeginPopupContextWindow("ExplorerContextMenu",
                                           ImGuiPopupFlags_MouseButtonRight
                                               | ImGuiPopupFlags_NoOpenOverItems))
        {
            if (ImGui::MenuItem(ICON_FA_CHEVRON_LEFT " Back"))
            {
                tryOpenParentDir();
            }
            if (!_selectedPath.empty() && ImGui::MenuItem(ICON_FA_ARROW_DOWN " Paste"))
            {
                pasteTo(_openedPath);
            }
            if (ImGui::MenuItem(ICON_FA_REFRESH " Refresh"))
            {
                refresh();
            }
            if (ImGui::MenuItem(ICON_FA_PLUS " Create a folder"))
            {
                createFolderAutoName(_openedPath);
            }
            if (ImGui::MenuItem(ICON_FA_PLUS " Create a file"))
            {
                createFileAutoName(_openedPath);
            }
            if (ImGui::MenuItem(ICON_FA_CUBE " Create a blueprint"))
            {
                ModalCreateBlueprintEWC::Open("Create Blueprint");
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Open in explorer"))
            {
                AssetsManager::OpenPathFromOSExplorer(_openedPath);
            }

            ImGui::EndPopup();
        }
    }

    void AssetsManagerWindowEWC::drawAssetsContextMenu(
        const std::filesystem::directory_entry& entry, bool& invalidate, bool& needOpen)
    {
        const auto& path = entry.path();
        if (ImGui::BeginPopup(path.filename().generic_string().c_str()))
        {
            if (ImGui::MenuItem(ICON_FA_FOLDER_OPEN_O " Open"))
            {
                needOpen = true;
            }
            if (ImGui::MenuItem(ICON_FA_FILES_O " Copy"))
            {
                copyFrom(path);
            }
            if (ImGui::MenuItem(ICON_FA_SCISSORS " Cut"))
            {
                cutFrom(path);
            }
            if (!_selectedPath.empty() && entry.is_directory()
                && ImGui::MenuItem(ICON_FA_ARROW_DOWN " Paste"))
            {
                pasteTo(path);
            }

            if (ImGui::MenuItem(ICON_FA_PENCIL " Rename"))
            {
                RenamePopUpWindow::Open("Rename file name", path,
                                        [this](const std::filesystem::path& oldPath,
                                               const std::filesystem::path& newPath)
                                        {
                                            saveThumbnailSelectionAfterRename(oldPath, newPath);
                                            refresh();
                                        });
            }
            if (ImGui::MenuItem(ICON_FA_TRASH " Delete"))
            {
                ModalPopUp::Open("Do you really want to delete the {}: {}?"_f
                                     << (entry.is_directory() ? "directory" : "file")
                                     << path.generic_string(),
                                 [this, path](const bool isOk)
                                 {
                                     if (isOk)
                                     {
                                         deleteAt(path);
                                     }
                                 });

                invalidate = true;
            }

            if (ImGui::MenuItem("Open in explorer"))
            {
                AssetsManager::OpenPathFromOSExplorer(entry.is_directory() ? path : _openedPath);
            }

            const auto weakAsset = GetAssetsManager()->getWeakEcsAssetByPath(path.generic_string());
            if (auto asset = weakAsset.tryLoad(); asset && (asset->getTags() & Tag_WorldObject))
            {
                if (ImGui::MenuItem("Spawn on scene"))
                {
                    GetGameScene()->addBlueprintObjectToScene(asset, "");
                }
            }

            ImGui::EndPopup();
        }
    }

    void AssetsManagerWindowEWC::drawExplorerTree()
    {
        if (ImGui::BeginChild("Explorer tree", glm::vec2(200.0f, 0), ImGuiChildFlags_ResizeX))
        {
            _treeHeader.tick(GetWorld()->getTimeDelta());

            bool isSelected = false;
            drawOneLevel(_rootCacheNode, isSelected);
            ImGui::Dummy({});
        }
        ImGui::EndChild();
    }

    void AssetsManagerWindowEWC::drawExplorer()
    {
        const auto& style = ImGui::GetStyle();
        const auto defaultSpace = style.ItemSpacing;
        const auto padding = style.WindowPadding.x;

        if (!ImGui::BeginChild("Explorer"))
        {
            ImGui::EndChild(); // ImGui requires it even when the child isn't visible
            return;
        }

        _toolbarLayout.tick(GetWorld()->getTimeDelta());

        const auto availX = ImGui::GetContentRegionAvail().x;

        const int maxCountPerWidth
            = static_cast<int>(std::round(availX / (_thumbnailSize.x + defaultSpace.x * 2.f)));

        drawExplorerContextMenu();

        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);

        const auto entries = prepareExplorerEntries();
        const auto actions = buildThumbnailActions();

        drawExplorerItems(entries, maxCountPerWidth, actions);

        ImGui::PopStyleVar();

        if (ImGui::IsWindowFocused())
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
            {
                deleteSelectedFilesWithPopUp();
            }
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)
            && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered())
        {
            _selectedPaths.clear();
        }

        ImGui::Dummy({});
        ImGui::EndChild();
    }

    void AssetsManagerWindowEWC::drawExplorerItems(
        const std::vector<std::filesystem::directory_entry>& entries, const int maxCountPerWidth,
        const ThumbnailActions& actions)
    {
        int i = 1;

        for (const auto& entry : entries)
        {
            const auto& path = entry.path();
            const auto fileFormat = AssetsManager::GetNodeType(entry);
            const ImTextureID texture = _nodeTypesData[fileFormat]->getData().getTextureId();

            ThumbnailFile thumbnail(actions, texture, entry, isSelected(path),
                                    !_selectedPath.empty());

            thumbnail.draw();

            if (maxCountPerWidth != 0 && i % maxCountPerWidth != 0)
            {
                ImGui::SameLine();
            }

            ++i;
        }
    }

    void AssetsManagerWindowEWC::drawOneLevel(CacheNode& rootNode, bool& isSelected)
    {
        for (auto&& node : rootNode.children)
        {
            int flags = _commonTreeFlags;
            std::string filename = node.path.filename().generic_string();

            if (node.type != NodeType::Folder)
            {
                if (!_renderFilesInTreeView)
                {
                    continue;
                }
                const auto* icon = ICON_FA_FILE;
                if (node.type == NodeType::Code)
                {
                    icon = ICON_FA_FILE_CODE_O;
                }
                else if (node.type == NodeType::Image)
                {
                    icon = ICON_FA_FILE_IMAGE_O;
                }
                filename = icon + (" " + filename);
                flags |= ImGuiTreeNodeFlags_Leaf;
            }

            filename = ICON_FA_FOLDER + (" " + filename);

            auto atLeastOneFolder = std::ranges::any_of(node.children, [](const CacheNode& n)
                                                        { return n.type == NodeType::Folder; });

            if (!atLeastOneFolder)
            {
                flags |= ImGuiTreeNodeFlags_Leaf;
            }

            const bool isOpened = ImGui::TreeNodeEx(filename.c_str(), flags);

            // Check for LMB click to check content
            if (node.type == NodeType::Folder && ImGui::IsItemHovered()
                && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                openPath(node.path);
                isSelected = true;
            }

            if (isOpened)
            {
                if (node.type == NodeType::Folder)
                {
                    drawOneLevel(node, isSelected);
                }

                ImGui::TreePop();
            }
        }
    }

    void AssetsManagerWindowEWC::deleteSelectedFilesWithPopUp()
    {
        ModalPopUp::Open("Do you really want to delete selected files?",
                         [this](bool isOk)
                         {
                             if (isOk)
                             {
                                 deleteSelectedFiles();
                             }
                         });
    }

    void AssetsManagerWindowEWC::deleteSelectedFiles()
    {
        const auto selected = _selectedPaths;

        for (const auto& path : selected)
        {
            deleteAt(path);
        }

        _selectedPaths.clear();
        refresh();
    }

    void AssetsManagerWindowEWC::toggleSelection(const std::filesystem::path& path)
    {
        const auto it = std::find(_selectedPaths.begin(), _selectedPaths.end(), path);

        if (it == _selectedPaths.end())
        {
            _selectedPaths.push_back(path);
        }
        else
        {
            _selectedPaths.erase(it);
        }
    }

    void AssetsManagerWindowEWC::rescanPhysicalDrive(CacheNode& node)
    {
        try
        {
            for (auto&& entry : std::filesystem::directory_iterator(node.path))
            {
                if (!entry.is_regular_file() && !entry.is_directory())
                {
                    continue;
                }

                const auto nodeType = AssetsManager::GetNodeType(entry);

                CacheNode tmp;
                tmp.path = entry.path();
                tmp.type = nodeType;
                node.children.push_back(std::move(tmp));

                if (nodeType == AssetsManager::NodeType::Folder)
                {
                    rescanPhysicalDrive(node.children.back());
                }
            }
        }
        catch (std::filesystem::filesystem_error& e)
        {
            criticalLog("Got a error while scanning a folder '{}' for assets. Details: {}"_f
                        << node.path.generic_string() << e.what());
        }
    }

    void AssetsManagerWindowEWC::refresh(bool skipRefreshFSScan /* = false */)
    {
        _rootCacheNode = {};

        _rootCacheNode.path = Foundation::Config::Path::assets;
        rescanPhysicalDrive(_rootCacheNode);

        if (!skipRefreshFSScan)
        {
            GetAssetsManager()->refreshFilesSystem();
        }
    }
} // namespace NX
