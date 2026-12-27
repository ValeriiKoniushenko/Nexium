// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::World

#pragma once

#include "Core/Delegate.h"
#include "Core/String.h"
#include "NxFundamental/ResourceManagement/DataStream.h"
#include "Scene.h"
#include "SceneManagerSaver.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace NX
{
    class World;

    class SceneManager final : public Foundation::BaseLog
    {
    public:
        // `world` supplies the start scene; it may be null when there is none.
        explicit SceneManager(World* world = nullptr);
        SceneManager(const SceneManager&) = delete;
        SceneManager(SceneManager&&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;
        SceneManager& operator=(SceneManager&&) = delete;
        ~SceneManager() override;

        Scene& createNewScene();
        // Refused while the scene is playing, like any other write of its file.
        bool renameScene(Scene* scene, const Core::StringAtom& newName);

        // Immediate changes. They are refused while the current scene is ticking, because they
        // can deinitialize or destroy the scene that is running; game code uses the requests.
        bool setCurrentScene(const Core::StringAtom& sceneName);
        bool setCurrentScene(Scene* scene);
        bool closeScene(Scene* scene);

        // Deferred changes, applied in request order by applyPendingChanges() at the end of
        // the frame. Safe to call from any object's tick.
        void requestCurrentScene(const Core::StringAtom& sceneName);
        void requestCurrentScene(Scene* scene);
        void requestCloseScene(Scene* scene);
        void requestRemoveScene(Scene* scene);
        void applyPendingChanges();
        [[nodiscard]] bool hasPendingChanges() const noexcept { return !_pendingChanges.empty(); }

        void tickCurrentScene(float timeDelta);

        [[nodiscard]] bool hasScene(const Scene* scene) const;
        [[nodiscard]] bool isSceneOpen(const Scene* scene) const;
        [[nodiscard]] const std::vector<Scene*>& getOpenScenes() const noexcept
        {
            return _openScenes;
        }

        // Makes `opened` the open scenes and `current` (one of them) the current scene; scenes
        // that are no longer open are deinitialized.
        void restoreOpenedScenes(std::vector<Scene*> opened, Scene* current);
        // The scene named by the world's start scene; null when it is unset, unknown or there is
        // no world.
        [[nodiscard]] Scene* findStartScene() const;
        // Opens only the world's start scene, or the first scene when it is unset or unknown.
        void openStartScene();
        // Loads every valid scene file. Broken files and duplicate names are logged, skipped
        // and left untouched on disk.
        void importScenes(const std::filesystem::path& directory);
        void readFromCache();
        bool writeToCache(CacheWriteMode mode = CacheWriteMode::Automatic);
        [[nodiscard]] bool hasImportError() const noexcept { return _saver.hasImportError(); }
        [[nodiscard]] const std::vector<std::filesystem::path>& getSkippedSceneFiles()
            const noexcept
        {
            return _saver.getSkippedSceneFiles();
        }
        // Refused while the scene is playing: the file holds the authored scene, which stopping
        // restores.
        bool writeSceneFile(const Scene& scene, CacheWriteMode mode = CacheWriteMode::Automatic);

        void resetScenes();
        bool removeScene(const StringAtom& sceneName);
        bool removeScene(Scene* scene);

        [[nodiscard]] const std::vector<Core::IntrusivePtr<Scene>>& getScenes() const noexcept
        {
            return _scenes;
        }

        [[nodiscard]] Scene* getCurrentScene() const noexcept { return _currentScene; }
        [[nodiscard]] Scene* getScene(const Core::StringAtom& sceneName) const;

        // Fired with the scene that was just deactivated or activated, so a switch fires it twice:
        // for the old scene, then for the new one. Reloading the current scene does the same.
        Delegate<void(Scene*)>::Ptr onSceneChanged = Delegate<void(Scene*)>::Create();

        [[nodiscard]] spdlog::logger* getLogger() const override;
        [[nodiscard]] const char* getPrefix() const override;

    private:
        struct PendingChange
        {
            enum class Kind
            {
                SetCurrent,
                Close,
                Remove,
            };

            Kind kind;
            // Keeps the scene alive until the change is applied; the name is used when set.
            Core::IntrusivePtr<Scene> scene;
            Core::StringAtom sceneName;
        };

        [[nodiscard]] bool rejectWhileTicking(const char* operation) const;
        bool applyPendingChange(const PendingChange& change);

    private:
        std::vector<Core::IntrusivePtr<Scene>> _scenes;
        SceneManagerSaver _saver;
        std::vector<Scene*> _openScenes;
        std::vector<PendingChange> _pendingChanges;

        World* _world = nullptr;
        Scene* _currentScene = nullptr;
        bool _isTickingScene = false;
    };

} // namespace NX
