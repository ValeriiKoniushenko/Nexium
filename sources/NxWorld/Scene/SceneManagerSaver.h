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

#include "Core/String.h"
#include "NxFundamental/ResourceManagement/DataStream.h"
#include "Scene.h"

#include <filesystem>
#include <unordered_set>
#include <vector>

namespace NX
{
    // Reads and writes the scene files of a SceneManager, which owns the scenes themselves.
    class SceneManagerSaver final : public Foundation::BaseLog
    {
    public:
        SceneManagerSaver() = default;
        SceneManagerSaver(const SceneManagerSaver&) = delete;
        SceneManagerSaver(SceneManagerSaver&&) = delete;
        SceneManagerSaver& operator=(const SceneManagerSaver&) = delete;
        SceneManagerSaver& operator=(SceneManagerSaver&&) = delete;
        ~SceneManagerSaver() override = default;

        // Loads every valid scene file. Broken files and duplicate names are logged, skipped
        // and left untouched on disk. A non-empty result replaces the scenes tracked so far.
        [[nodiscard]] std::vector<Core::IntrusivePtr<Scene>> readScenes(
            const std::filesystem::path& directory);
        // Writes every scene, even after one fails; returns whether all of them were written.
        bool writeScenes(const std::vector<Core::IntrusivePtr<Scene>>& scenes, CacheWriteMode mode);
        // Refused while the scene is playing: the file holds the authored scene, which stopping
        // restores.
        bool writeSceneFile(const Scene& scene, CacheWriteMode mode = CacheWriteMode::Automatic);
        // Deletes the scene's file if the scene owns it.
        void clearSceneFile(const Scene& scene);
        [[nodiscard]] bool isSceneFileTaken(const Scene& scene, const Core::StringAtom& name) const;
        // Stops tracking which scenes own their file; the files stay on disk.
        void forgetScenes() noexcept { _scenesOwningFile.clear(); }

        void markImportFailed() noexcept { _importFailed = true; }
        [[nodiscard]] bool hasImportError() const noexcept { return _importFailed; }
        [[nodiscard]] const std::vector<std::filesystem::path>& getSkippedSceneFiles()
            const noexcept
        {
            return _skippedSceneFiles;
        }

        [[nodiscard]] spdlog::logger* getLogger() const override;
        [[nodiscard]] const char* getPrefix() const override;

    private:
        // Scenes whose file was loaded or written by this saver. Only they may replace or
        // delete their file, so a scene file that failed to import is never touched implicitly.
        std::unordered_set<const Scene*> _scenesOwningFile;
        std::vector<std::filesystem::path> _skippedSceneFiles;
        bool _importFailed = false;
    };

} // namespace NX
