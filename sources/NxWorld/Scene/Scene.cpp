// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Scene.h"

#include "Foundation/Configs.h"
#include "Foundation/Debug/Latency.h"
#include "NxWorld/Entities/Actor.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/SceneSerealizer.h"
#include "RawBackend/Graphics/ModifiedValue.h"
#include "RawBackend/Graphics/ScopedCapability.h"
#ifdef NEXIUM_ENABLE_3D_MODULE
    #include "NxWorld/Entities/Mesh/StaticMeshBundle.h"
#endif
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/PrivateModuleInfo.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace
{
    using ObjectContainerT = NX::Scene::ObjectContainerT;
    using SceneObject = NX::SceneObject;

    // Returns true if `name` exists among objects' component names.
    bool nameExists(const ObjectContainerT& objects, const Core::StringAtom& name)
    {
        for (auto&& obj : objects)
        {
            if (obj->getComponentName() == name)
            {
                return true;
            }
        }
        return false;
    }

    // Finds a unique name for `obj` given existing `objects`, and sets it.
    void unifyObjectName(const ObjectContainerT& objects, SceneObject* obj)
    {
        auto baseName = obj->getComponentName();

        if (!nameExists(objects, baseName))
        {
            return; // already unique, nothing to do
        }

        bool isCounterAtEnd = false;
        {
            int i = static_cast<int>(baseName.size() - 1);
            bool isDigit = false;
            while (i > 0 && std::isdigit(baseName.at(i)))
            {
                isDigit = true;
                --i;
            }

            if (isDigit && i > 0 && baseName.at(i) == '_')
            {
                isCounterAtEnd = true;
            }

            if (isCounterAtEnd)
            {
                baseName.erase(i, baseName.size() - 1);
            }
        }

        // baseName is taken -> find next free suffix N in "baseName_N"
        int suffix = 0;
        Core::StringAtom candidate;
        do
        {
            candidate = baseName + "_" + Core::StringAtom::MakeFrom(suffix);
            ++suffix;
        } while (nameExists(objects, candidate));

        obj->setComponentName(candidate);
    }

} // namespace

namespace NX
{

    void Scene::directDraw(NX::ShaderProgram* skyboxShader, NX::ShaderProgram* gridShader)
    {
        std::vector<RawBackend::GL::StateGuard> guards;
        guards.resize(_drawModifiers.size());
        {
            auto i = 0z;
            for (auto value : _drawModifiers)
            {
                guards[i++].set(value);
            }
        }

        auto* activeCamera = getActiveCamera();
        if (!activeCamera)
        {
            return;
        }

        auto& camera = *activeCamera;

        // At equal depth the later object wins, so 2D objects that share a z are layered in draw
        // order and children cover their parent.
        glDepthFunc(GL_LEQUAL);

        if (gGameInstance->isEditorMode() && !isPlaying())
        {
            grid.draw(gridShader, &camera);
        }

        _postDrawBuffer.resize(0);

#ifdef NEXIUM_ENABLE_3D_MODULE
        for (auto&& object : _sceneObjects)
        {
            if (!object->isEnabled())
            {
                continue;
            }

            if (auto* mesh = object->tryCastTo<StaticMeshBundle>())
            {
                if (!mesh->isPostDraw())
                {
                    mesh->draw(camera);
                }
                else
                {
                    _postDrawBuffer.push_back(mesh);
                }
            }
        }
#endif

        for (auto& obj : _sceneObjects)
        {
#ifdef NEXIUM_ENABLE_3D_MODULE
            // Drawn above, or below if it is marked as post-draw.
            if (obj->tryCastTo<StaticMeshBundle>())
            {
                continue;
            }
#endif
            obj->draw(camera);
        }

        for (auto&& mesh : _postDrawBuffer)
        {
            mesh->draw(camera);
        }

        if (skybox && camera.getType() == CameraType::Perspective && skyboxShader)
        {
            skybox->draw(camera, *skyboxShader);
        }
    }

    void Scene::setSceneName(Core::StringAtom name)
    {
        if (!name.isEmpty())
        {
            _sceneName = std::move(name);
        }
    }

    const Core::StringAtom& Scene::getSceneName() const noexcept
    {
        return _sceneName;
    }

    void Scene::internal_addObjectToScene(SceneObject* object)
    {
        auto name = object->getComponentName();
        name.trim(' ');

        if (name.isEmpty())
        {
            name = "{}_{}"_f << object->getComponentType() << ++_uniqueCounterName;
            object->setComponentName(name);
        }
        else if (name.size() != object->getComponentName().size())
        {
            object->setComponentName(name);
        }

        // TODO: optimize it! Absolutely slow.
        unifyObjectName(_sceneObjects, object);
        _sceneObjects.emplace_back(object);
        if (_isInitialized)
        {
            object->initialize();
        }
        else if (object->isInitialized())
        {
            object->deinitialize();
        }

        // selectCameraFrom(*object);
        onObjectAdded->trigger(object);

        object->onAddedToScene();
        if (_isActive)
        {
            object->onSceneActivated();
        }
    }

    void Scene::setObjectsFromOtherScene(const Scene& otherScene)
    {
        _sceneObjects = otherScene.getObjects();
        _uniqueCounterName = otherScene._uniqueCounterName;
        _mainCamera.reset();
        _spectatorCamera.reset();
        _spectator.reset();
        refreshSelections();
    }

    void Scene::tryAddUniqueObjectByName(SceneObject::Ptr object)
    {
        for (auto&& obj : _sceneObjects)
        {
            if (obj->getComponentName() == object->getComponentName())
            {
                return;
            }
        }

        addObjectToScene(std::move(object));
    }

    void Scene::addObjectToScene(SceneObject::Ptr object)
    {
        internal_addObjectToScene(object.get());

        infoLog("Object '{}' was spawned at the scene: '{}'"_f << object->shortStringify()
                                                               << _sceneName);
    }

    void Scene::addBlueprintObjectToScene(const Core::WeakData<ECSAsset>& asset,
                                          const Core::StringAtom& name)
    {
        const auto& meta = asset->getMeta();

        auto finalAsset = GetAssetsManager()->getUniqueEcsAsset(meta.logicPath);
        SceneObject::Ptr obj = Core::DynamicCast<SceneObject>(finalAsset);
        if (!obj)
        {
            errorLog("Blueprint '{}' isn't SceneObject. Impossible to add it to the scene."_f
                     << meta.logicPath);
            return;
        }

        obj->_setReferencedAsset(meta.logicPath);
        if (!name.isEmpty())
        {
            obj->setComponentName(name);
        }

        internal_addObjectToScene(obj.get());

        infoLog("Blueprint's object '{}' was spawned at the scene: '{}'"_f << obj->shortStringify()
                                                                           << _sceneName);
    }

    bool Scene::deleteFromScene(const Core::StringAtom& name)
    {
        for (auto it = _sceneObjects.begin(); it != _sceneObjects.end(); ++it)
        {
            const auto* obj = it->get();
            if (Verify(obj))
            {
                if (obj->getComponentName() == name)
                {
                    traceLog("The object is deleted from the scene: {}"_f
                             << obj->getComponentName());
                    if (_isActive)
                    {
                        (*it)->onSceneDeactivated();
                    }
                    _sceneObjects.erase(it);
                    refreshSelections();
                    return true;
                }
            }
        }

        return false;
    }

    bool Scene::deleteFromScene(const BaseComponent* obj)
    {
        if (!obj)
        {
            errorLog("Can't delete the NULL object from the scene");
            return false;
        }

        for (auto it = _sceneObjects.begin(); it != _sceneObjects.end(); ++it)
        {
            if (it->get() == obj)
            {
                traceLog("The object is deleted from the scene: {}"_f << obj->getComponentName());
                if (_isActive)
                {
                    (*it)->onSceneDeactivated();
                }
                _sceneObjects.erase(it);
                refreshSelections();
                return true;
            }
        }

        return false;
    }

    bool Scene::deleteFromSceneOrFromObject(BaseComponent* obj)
    {
        if (deleteFromScene(obj))
        {
            return true;
        }

        auto* owner = obj->getOwner();
        if (!owner || owner == obj)
        {
            return false;
        }

        for (auto it = _sceneObjects.begin(); it != _sceneObjects.end(); ++it)
        {
            if (it->get() == owner)
            {
                owner->removeChildDeep(obj);

                traceLog("The object is deleted from the scene: {}"_f << obj->getComponentName());
                return true;
            }
        }

        return false;
    }

    void Scene::duplicateSceneObject(const BaseComponent* obj)
    {
        if (auto found = findFirstOf(obj))
        {
            auto newObj = Core::DynamicCast<SceneObject>(found->clone());
            addObjectToScene(std::move(newObj));
        }
    }

    SceneObject::Ptr Scene::findFirstOf(const BaseComponent* obj)
    {
        auto it
            = std::ranges::find_if(_sceneObjects, [obj](const auto& o) { return o.get() == obj; });
        return it != _sceneObjects.end() ? it->get() : nullptr;
    }

    std::vector<SceneObject::Ptr> Scene::findAllOf(const BaseComponent* obj)
    {
        std::vector<SceneObject::Ptr> result;
        std::ranges::copy_if(_sceneObjects, std::back_inserter(result),
                             [obj](const auto& o) { return o.get() == obj; });
        return result;
    }

    void Scene::tryRenameSceneObject(BaseComponent* obj, const Core::StringAtom& newName)
    {
        if (!obj || newName.isEmpty())
        {
            return;
        }

        if (!nameExists(_sceneObjects, newName))
        {
            obj->setComponentName(newName);
        }
    }

    nlohmann::json Scene::serialize() const
    {
        NX_LATENCY_POINT("Scene serialization started");

        SceneSerealizer serealizer(const_cast<Scene&>(*this));
        auto json = serealizer.serialize();
        NX_LATENCY_POINT("Scene serialization finished");
        return json;
    }

    void Scene::deserialize(RResourceStream<RJsonResourceStream>& data)
    {
        NX_LATENCY_POINT("Scene deserialization started");
        SceneSerealizer serealizer(*this);
        serealizer.deserialize(data);
        NX_LATENCY_POINT("Scene deserialization finished");
    }

    void Scene::deserialize()
    {
        const std::filesystem::path scenePath = getDataSourcePath();
        std::error_code error;
        const std::filesystem::path absoluteScenePath = std::filesystem::absolute(scenePath, error);
        const std::string displayPath = (error ? scenePath : absoluteScenePath).generic_string();

        if (!std::filesystem::is_regular_file(scenePath, error))
        {
            criticalLogAndAssert(
                "Failed to load scene '{}': scene file '{}' does not exist or is not a regular file ({})."_f
                << _sceneName.toStdString() << displayPath
                << (error ? error.message() : std::string("no such file")));
            return;
        }

        std::ifstream file(scenePath);
        if (!file.is_open())
        {
            criticalLogAndAssert(
                "Failed to load scene '{}': scene file '{}' exists but could not be opened for reading."_f
                << _sceneName.toStdString() << displayPath);
            return;
        }
        auto stream = RResourceStream<RJsonResourceStream>(nlohmann::json::parse(file));
        deserialize(stream);
    }

    std::filesystem::path Scene::GetScenesDir()
    {
        return Foundation::Config::Path::gameAssetsPath / "scenes";
    }

    std::filesystem::path Scene::getCacheDir() const
    {
        // An absolute path, so CacheSystem doesn't put it under `data/`.
        return GetScenesDir();
    }

    Core::StringAtom Scene::getCacheHash() const
    {
        return _sceneName;
    }

    spdlog::logger* Scene::getLogger() const
    {
        return NxWorld::getLogger();
    }

    Scene::PlayState Scene::getCurrentPlayState() const noexcept
    {
        return _playState;
    }

    bool Scene::isPlaying() const noexcept
    {
        return getCurrentPlayState() == PlayState::Play;
    }

    void Scene::requestPlayState(PlayState newState)
    {
        // Playing twice would save the played scene as the authored one, and stopping twice would
        // drop unsaved edits.
        if (newState == _playState)
        {
            return;
        }

        if (newState == PlayState::Stop)
        {
            deserialize();
        }
        else if (newState == PlayState::Play)
        {
            if (!saveThisSceneToFS())
            {
                errorLog(
                    "Scene '{}' can't be played because it was not saved: stopping would lose its changes."_f
                    << _sceneName);
                return;
            }

            if (!_mainCamera)
            {
                warnLog("Scene '{}' is invisible due to no main camera set."_f << _sceneName);
            }
        }

        // Changed last, because a playing scene is never written to its file.
        _playState = newState;
    }

    void Scene::togglePlayStopState()
    {
        if (_playState != PlayState::Play && _playState != PlayState::Stop)
        {
            debugLog(
                "Scene '{}' can't be toggled togglePlayStopState. PlayState is not Play or Stop, it's: {}"_f
                << _sceneName << R<PlayState>::ToString(_playState));
            return;
        }
        requestPlayState(_playState == PlayState::Play ? PlayState::Stop : PlayState::Play);
    }

    std::filesystem::path Scene::getDataSourcePath() const
    {
        return _dataSourcePath;
    }

    void Scene::setDataSourcePath(const std::filesystem::path& sourcePath)
    {
        _dataSourcePath = sourcePath;
    }

    Scene::~Scene()
    {
        deinitialize();
    }

    void Scene::activate()
    {
        _isActive = true;
        refreshSelections();

        for (auto& object : _sceneObjects)
        {
            if (_isInitialized)
            {
                object->initialize();
            }
            object->onSceneActivated();
        }

        if (GetSceneManager())
        {
            GetSceneManager()->onSceneChanged->trigger(this);
        }
    }

    BaseCamera* Scene::getMainCamera() const noexcept
    {
        return _mainCamera.get();
    }

    bool Scene::isMainCamera(const BaseCamera* camera) const noexcept
    {
        return camera && _mainCamera == camera;
    }

    BaseCamera* Scene::getActiveCamera() const noexcept
    {
        // Only an editor that is not playing shows the scene through the spectator.
        const bool isEditing = gGameInstance && gGameInstance->isEditorMode();
        return isEditing && !isPlaying() ? getSpectatorCamera() : getMainCamera();
    }

    BaseCamera* Scene::getSpectatorCamera() const noexcept
    {
        return _spectatorCamera.get();
    }

    bool Scene::isSpectatorCamera(const BaseCamera* camera) const noexcept
    {
        return camera && _spectatorCamera == camera;
    }

    void Scene::refreshSelections()
    {
        // A choice never outlives its object, even while something else still holds it.
        if (const auto* camera = _mainCamera.get(); camera && !containsComponent(camera))
        {
            _mainCamera.reset();
        }
        if (const auto* camera = _spectatorCamera.get(); camera && !containsComponent(camera))
        {
            _spectatorCamera.reset();
        }
        refreshSpectator();
    }

    BaseSpectator* Scene::getSpectator() const noexcept
    {
        return _spectator.get();
    }

    void Scene::setSpectator(BaseSpectator* spectator)
    {
        if (spectator && !containsComponent(spectator))
        {
            errorLog("Spectator '{}' does not belong to the scene '{}'."_f
                     << spectator->getComponentName() << _sceneName);
            return;
        }
        _spectator = spectator;
    }

    void Scene::refreshSpectator()
    {
        if (const auto* spectator = _spectator.get(); spectator && !containsComponent(spectator))
        {
            _spectator.reset();
        }
    }

    void Scene::deactivate()
    {
        if (!_isActive)
        {
            return;
        }
        traceLog("deactivate for: '{}'"_f << _sceneName);
        _isActive = false;
        for (auto& object : _sceneObjects)
        {
            object->onSceneDeactivated();
            if (object->isInitialized())
            {
                object->deinitialize();
            }
        }

        if (GetSceneManager())
        {
            GetSceneManager()->onSceneChanged->trigger(this);
        }
    }

    void Scene::setMainCamera(BaseCamera* camera)
    {
        if (camera && !containsComponent(camera))
        {
            errorLog("Camera '{}' does not belong to the scene '{}'."_f
                     << camera->getComponentName() << _sceneName);
            return;
        }
        _mainCamera = camera;
    }

    void Scene::setSpectatorCamera(BaseCamera* camera)
    {
        if (camera && !containsComponent(camera))
        {
            errorLog("Camera '{}' does not belong to the scene '{}'."_f
                     << camera->getComponentName() << _sceneName);
            return;
        }
        _spectatorCamera = camera;
    }

    bool Scene::containsComponent(const BaseComponent* component) const
    {
        return std::ranges::any_of(_sceneObjects, [component](const auto& object)
                                   { return component->IsSelfOrDescendantOf(object.get()); });
    }

    bool Scene::saveThisSceneToFS()
    {
        auto* sm = GetSceneManager();
        if (!sm || !sm->writeSceneFile(*this, CacheWriteMode::Explicit))
        {
            return false;
        }

        // A new or renamed scene was loaded from another file, or from none. Stopping has to
        // reload the one written here.
        setDataSourcePath(GetCacheSystem().getPath(*this));
        return true;
    }

    void Scene::initialize()
    {
        if (_isInitialized)
        {
            return;
        }
        traceLog("Scene '{}' initialize started"_f << _sceneName);

        NX_LATENCY_POINT("Scene initialization started");
        _isInitialized = true;
        for (auto&& object : _sceneObjects)
        {
            object->initialize();
        }
        // auto asset =
        // GetAssetsManager()->getSkybox("data/assets/baked/skybox/default.nxsky"_atom); skybox =
        // NXSkybox{ dynamic_cast<SkyboxAsset*>(asset.get()) };
        grid.setPlane(glm::vec3(0.0f, 0.0f, -1.f), glm::vec3(0.0f, 0.0f, 1.0f));

        // TODO(NEX-77): Draw modifiers are hardcoded. Load them from the scene .json file
        // (or other settings) instead of enabling DepthTest for every scene.
        _drawModifiers.emplace(RawBackend::GL::ModifiedValue::DepthTest);

        NX_LATENCY_POINT("Scene initialization finished");
    }

    void Scene::deinitialize()
    {
        traceLog("Scene '{}' deinitialization started"_f << _sceneName);

        NX_LATENCY_POINT("Scene deinitialization started");

        deactivate();
        if (!_isInitialized)
        {
            return;
        }

        _isInitialized = false;
        for (auto&& object : _sceneObjects)
        {
            // Deactivating already deinitialized the objects; deinitialize() is not idempotent.
            if (object->isInitialized())
            {
                object->deinitialize();
            }
        }

        _postDrawBuffer.clear();

        NX_LATENCY_POINT("Scene deinitialization finished");
    }

    void Scene::tick(float timeDelta)
    {
        if (auto s = _spectator.tryLoad())
        {
            s->tick(timeDelta);
        }

        // Only the editor has a play toggle; a game without it always runs its objects.
        const bool isEditing = gGameInstance && gGameInstance->isEditorMode();
        if (isEditing && getCurrentPlayState() != PlayState::Play)
        {
            return;
        }

        for (auto&& object : _sceneObjects)
        {
            object->tick(timeDelta);
        }
    }
} // namespace NX
