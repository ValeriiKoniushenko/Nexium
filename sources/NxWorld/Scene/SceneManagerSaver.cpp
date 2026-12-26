// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "SceneManagerSaver.h"

#include "NxWorld/PrivateModuleInfo.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
    // Addresses the file a scene would use under another name.
    class SceneFile final : public Foundation::IDataIO
    {
    public:
        SceneFile(std::filesystem::path directory, Core::StringAtom name)
            : _directory(std::move(directory)),
              _name(std::move(name))
        {
        }

        [[nodiscard]] std::filesystem::path getCacheDir() const override { return _directory; }
        [[nodiscard]] Core::StringAtom getCacheHash() const override { return _name; }

    private:
        std::filesystem::path _directory;
        Core::StringAtom _name;
    };
} // namespace

namespace NX
{
    std::vector<Core::IntrusivePtr<Scene>> SceneManagerSaver::readScenes(
        const std::filesystem::path& directory)
    {
        _importFailed = false;
        _skippedSceneFiles.clear();
        if (!std::filesystem::exists(directory))
        {
            return {};
        }
        std::vector<std::filesystem::path> paths;
        for (const auto& entry : std::filesystem::directory_iterator(directory))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".json")
            {
                paths.push_back(entry.path());
            }
        }
        std::ranges::sort(paths);
        std::vector<Core::IntrusivePtr<Scene>> replacement;
        std::vector<std::filesystem::path> sources;

        for (const auto& path : paths)
        {
            try
            {
                auto scene = Scene::Create();
                scene->setDataSourcePath(path);
                scene->deserialize();

                const auto name = scene->getSceneName();
                if (name.isEmpty())
                {
                    throw std::runtime_error("Empty scene name.");
                }
                const auto duplicate
                    = std::ranges::find_if(replacement, [&name](const auto& existing)
                                           { return existing->getSceneName() == name; });
                if (duplicate == replacement.end())
                {
                    replacement.push_back(std::move(scene));
                    sources.push_back(path);
                    continue;
                }
                auto& loadedSource = sources[static_cast<std::size_t>(
                    std::distance(replacement.begin(), duplicate))];
                // A copied file can sort first; the file named after the scene still wins.
                if (path.filename() != GetCacheSystem().getPath(*scene).filename())
                {
                    throw std::runtime_error("Duplicate scene name '" + name.toStdString()
                                             + "', already loaded from: "
                                             + loadedSource.generic_string());
                }
                _importFailed = true;
                _skippedSceneFiles.push_back(loadedSource);
                errorLog(
                    "Skipped scene file {}: Duplicate scene name '{}', loaded from {} instead."_f
                    << loadedSource.generic_string() << name << path.generic_string());
                *duplicate = std::move(scene);
                loadedSource = path;
            }
            catch (const std::exception& error)
            {
                _importFailed = true;
                _skippedSceneFiles.push_back(path);
                errorLog("Skipped scene file {}: {}"_f << path.generic_string() << error.what());
            }
        }
        if (!replacement.empty())
        {
            _scenesOwningFile.clear();
            for (std::size_t i = 0; i < replacement.size(); ++i)
            {
                // A scene owns only the file it was read from; another file at its save path
                // stays untouched.
                std::error_code error;
                if (std::filesystem::equivalent(sources[i],
                                                GetCacheSystem().getPath(*replacement[i]), error))
                {
                    _scenesOwningFile.insert(replacement[i].get());
                }
            }
        }
        return replacement;
    }

    bool SceneManagerSaver::writeScenes(const std::vector<Core::IntrusivePtr<Scene>>& scenes,
                                        CacheWriteMode mode)
    {
        bool saved = true;
        for (const auto& scene : scenes)
        {
            saved = writeSceneFile(*scene, mode) && saved;
        }
        return saved;
    }

    bool SceneManagerSaver::isSceneFileTaken(const Scene& scene, const Core::StringAtom& name) const
    {
        const SceneFile target(scene.getCacheDir(), name);
        if (!GetCacheSystem().hasCache(target))
        {
            return false;
        }
        // Different names can map to the same file, which the scene may keep using.
        return !_scenesOwningFile.contains(&scene)
               || GetCacheSystem().getPath(target) != GetCacheSystem().getPath(scene);
    }

    bool SceneManagerSaver::writeSceneFile(const Scene& scene, CacheWriteMode mode)
    {
        if (scene.isPlaying())
        {
            warnLog(
                "Scene '{}' was not saved because it is playing; its file keeps the scene as it "
                "was before playing."_f
                << scene.getSceneName());
            return false;
        }
        if (!_scenesOwningFile.contains(&scene) && GetCacheSystem().hasCache(scene))
        {
            errorLog(
                "Scene '{}' was not saved: {} was not loaded by this editor and is kept "
                "untouched. Fix or remove that file to save the scene."_f
                << scene.getSceneName() << GetCacheSystem().getPath(scene).generic_string());
            return false;
        }
        if (!GetCacheSystem().write(scene, mode))
        {
            return false;
        }
        _scenesOwningFile.insert(&scene);
        return true;
    }

    void SceneManagerSaver::clearSceneFile(const Scene& scene)
    {
        if (_scenesOwningFile.erase(&scene) != 0)
        {
            GetCacheSystem().clearCache(scene);
        }
    }

    spdlog::logger* SceneManagerSaver::getLogger() const
    {
        return NxWorld::getLogger();
    }

    const char* SceneManagerSaver::getPrefix() const
    {
        return "SceneManagerSaver";
    }
} // namespace NX
