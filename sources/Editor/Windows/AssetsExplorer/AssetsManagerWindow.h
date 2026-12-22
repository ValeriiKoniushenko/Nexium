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

#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/Windows/BaseWindow.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxSubsystems/AssetsManager/TextureAsset.h"
#include "RenamePopUpWindow.h"
#include "ThumbnailFile.h"

namespace NX
{
    CLASS();
    class AssetsManagerWindowEWC : public BaseFloatEWC
    {
        ECS_DECL_NO_CNSTR(AssetsManagerWindowEWC, NX::BaseFloatEWC);

    public:
        explicit AssetsManagerWindowEWC(const StringAtom& name = ""_atom);

        constexpr static std::string_view defaultNewFileName = "NewFile";

    public:
        static void TryToOpenFile(const std::filesystem::directory_entry& entry);
        static void TryToOpenNxFile(const std::filesystem::directory_entry& entry);

        void tryOpenParentDir();
        void tryOpenPath(const std::filesystem::path& p);

        [[nodiscard]] const char* getIcon() override;

        [[nodiscard]] std::filesystem::path getOpenedPath() const { return _openedPath; }

    protected:
        void onPreInitialize() override;
        void onInitialize() override;
        void onOpen() override;
        void onClose() override;

        void onDraw() override;
        void onUpdate() override;
        void createGui();
        void openPath(const std::filesystem::path& path);
        /// The folder to show when the window opens: the last one, or the project if it is gone.
        [[nodiscard]] std::filesystem::path getFolderToOpen() const;

        void copyFrom(const std::filesystem::path& path);
        void cutFrom(const std::filesystem::path& path);
        /// Pastes the copied or cut file or folder into the folder `path`, under a free name.
        void pasteTo(const std::filesystem::path& path);
        void deleteAt(const std::filesystem::path& path);
        void createFolder(const std::filesystem::path& path);
        void createFolderAutoName(const std::filesystem::path& basePath);
        void createFile(const std::filesystem::path& path);
        void createFileAutoName(const std::filesystem::path& basePath);

        [[nodiscard]] std::filesystem::path getExclusiveFileName(
            const std::filesystem::path& path) const;

    protected:
        struct CacheNode
        {
            NX::AssetsManager::NodeType type = NX::AssetsManager::NodeType::Default;
            std::filesystem::path path;
            std::vector<CacheNode> children;
        };

    protected:
        std::unordered_map<NX::AssetsManager::NodeType, NX::NXTexture> _nodeTypesData;

        Gui::HorizontalLayout _treeHeader;
        Gui::HorizontalLayout _toolbarLayout;
        Gui::Button* _refreshButton = nullptr;
        Gui::Button* _homeButton = nullptr;
        Gui::Button* _upOneLevelButton = nullptr;
        Gui::TextInput* _pathInput = nullptr;
        Gui::TextInput* _filterInput = nullptr;

        CacheNode _rootCacheNode;
        /// What Copy or Cut chose, until it is pasted.
        std::filesystem::path _clipboardPath;
        std::vector<std::filesystem::path> _selectedPaths;

        glm::vec2 _thumbnailSize = glm::vec2(70, 70);
        int _commonTreeFlags = ImGuiTreeNodeFlags_OpenOnDoubleClick;
        bool _renderFilesInTreeView = false;

        void refresh(bool skipRefreshFSScan = false);

        /// What a click on a thumbnail does; `additive` adds it to the selection or removes it.
        void selectPath(const std::filesystem::path& path, bool additive);

    private:
        [[nodiscard]] bool isFiltered(const std::filesystem::path& p) const;
        [[nodiscard]] bool isSelected(const std::filesystem::path& p) const;
        [[nodiscard]] std::vector<std::filesystem::directory_entry> prepareExplorerEntries() const;

        void saveThumbnailSelectionAfterRename(const std::filesystem::path& oldPath,
                                               const std::filesystem::path& newPath);

        ThumbnailActions buildThumbnailActions();

        void deleteSelectedFiles();
        void deleteSelectedFilesWithPopUp();
        void toggleSelection(const std::filesystem::path& path);

        void drawExplorerContextMenu();

        void drawExplorerTree();
        void drawExplorer();

        void drawExplorerItems(const std::vector<std::filesystem::directory_entry>& entries,
                               int maxCountPerWidth, const ThumbnailActions& actions);

        void drawOneLevel(CacheNode& rootNode, bool& isSelected);

        void rescanPhysicalDrive(CacheNode& node);

        void drawAssetsContextMenu(const std::filesystem::directory_entry& entry, bool& invalidate,
                                   bool& needOpen);

        static std::filesystem::path Normalize(const std::filesystem::path& p)
        {
            std::error_code ec;

            auto canonical = std::filesystem::weakly_canonical(p, ec);

            if (!ec)
            {
                return canonical;
            }

            return p.lexically_normal();
        }

    private:
        std::filesystem::path _openedPath;
        // What is saved of _openedPath: its path from the project folder, so that the saved window
        // works on every machine. Empty for the project folder itself and for folders outside it.
        FIELD();
        std::filesystem::path _openedPathInProject;
        bool _isCopy = true;
    };
} // namespace NX

#include "AssetsManagerWindow.generated.h"
