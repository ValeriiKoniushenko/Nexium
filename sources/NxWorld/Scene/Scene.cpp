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
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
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

    void validateSceneComponent(const nlohmann::json& data)
    {
        const auto type = Core::StringAtom::Intern(data.at("_type").get<Core::StringAtom>());
        if (!NX::GetGlobalComponentFactory().containsSuchType(type))
        {
            throw std::runtime_error("Unregistered scene component type: " + type.toStdString());
        }
        if (data.contains("_children") && !data["_children"].is_null())
        {
            if (!data["_children"].is_array())
            {
                throw std::runtime_error("Scene component children must be an array.");
            }
            for (const auto& child : data["_children"])
            {
                validateSceneComponent(child);
            }
        }
    }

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

        if (!_isFaceRequested)
        {
            _isFaceRequested = true;
            nxFace = GetAssetsManager()->getFontFace(
                "data/assets/fonts/Inter/Inter_18px-Black.nxfface"_atom);
        }

        auto* world = _world;
        if (!world || !world->currentCamera)
        {
            return;
        }

        auto& camera = *world->currentCamera;

        // At equal depth the later object wins, so 2D objects that share a z are layered in draw
        // order and children cover their parent.
        glDepthFunc(GL_LEQUAL);

        if (gGameInstance->isEditorMode())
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

        if (skybox && world->currentCamera->getType() == CameraType::Perspective && skyboxShader)
        {
            skybox->draw(camera, *skyboxShader);
        }

        if (nxFace)
        {
            nxFace->getData().drawText("Hello world", glm::vec2(0.f), camera);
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

        selectCameraFrom(*object);
        onObjectAdded->trigger(object);

        object->onAddedToScene();
        if (_isActive)
        {
            object->onSceneActivated();
        }
    }

    void Scene::addUniqueObjectToScene(SceneObject::Ptr object)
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
        if (auto found = find(obj))
        {
            auto newObj = Core::DynamicCast<SceneObject>(found->clone());
            addObjectToScene(std::move(newObj));
        }
    }

    Core::IntrusivePtr<SceneObject> Scene::find(const BaseComponent* obj)
    {
        for (auto&& o : _sceneObjects)
        {
            if (Verify(o))
            {
                if (o.get() == obj)
                {
                    return o;
                }
            }
        }

        return nullptr;
    }

    nlohmann::json Scene::serialize() const
    {
        NX_LATENCY_POINT("Scene serialization started");
        auto json = R<Scene>::Serialize(*this).getData();
        json["formatVersion"] = 1;
        json[StreamData::sceneObjects] = nlohmann::json::array();
        for (const auto& obj : _sceneObjects)
        {
            nlohmann::json state = obj->getSceneState();
            if (!obj->hasReferencedAsset())
            {
                state["componentData"] = obj->serialize();
            }
            json[StreamData::sceneObjects].push_back(std::move(state));
        }
        NX_LATENCY_POINT("Scene serialization finished");
        return json;
    }

    void Scene::deserialize(RResourceStream<RJsonResourceStream>& data)
    {
        NX_LATENCY_POINT("Scene deserialization started");
        const auto& json = data.getData();
        const auto version = json.value("formatVersion", nlohmann::json(0));
        if (!version.is_number_integer() || version < 0 || version > 1)
        {
            throw std::runtime_error("Unsupported scene format version: " + version.dump());
        }
        if (!json.contains(StreamData::sceneObjects) || !json[StreamData::sceneObjects].is_array())
        {
            throw std::runtime_error("Scene must contain a sceneObjects array.");
        }

        // Validate and reconstruct before replacing the authored scene.
        Scene replacement;
        R<Scene>::Deserialize(data, replacement);
        if (replacement._sceneName.isEmpty())
        {
            throw std::runtime_error("Scene name must not be empty.");
        }
        for (const auto& value : json[StreamData::sceneObjects])
        {
            const SceneState state = value.get<SceneState>();
            BaseComponent::Ptr component;
            if (!state.referenceAsset.isEmpty())
            {
                auto* assets = GetAssetsManager();
                if (assets)
                {
                    component = assets->getUniqueEcsAsset(state.referenceAsset);
                }
            }
            else if (value.contains("componentData"))
            {
                const auto& componentJson = value["componentData"];
                validateSceneComponent(componentJson);
                const auto type = Core::StringAtom::Intern(state.assetType);
                if (componentJson.at("_type").get<Core::StringAtom>() != type)
                {
                    throw std::runtime_error("Inline scene object type does not match its data.");
                }
                component = GetGlobalComponentFactory().create(type);
                auto stream = RResourceStream<RJsonResourceStream>(componentJson);
                component->deserialize(stream);
            }

            auto object = Core::DynamicCast<SceneObject>(component);
            if (!object || object->getComponentType() != state.assetType)
            {
                throw std::runtime_error("Cannot restore scene object '" + state.name
                                         + "' of type '" + state.assetType.toStdString()
                                         + "' from asset '" + state.referenceAsset.toStdString()
                                         + "'.");
            }
            const auto name = Core::StringAtom::MakeFrom(state.name);
            if (name.isEmpty() || nameExists(replacement._sceneObjects, name))
            {
                throw std::runtime_error("Empty or duplicate scene object name: " + state.name);
            }
            object->setComponentName(name);
            object->applyTypeSpecificSceneData(state.typeSpecificData);
            object->setTransformations(state.trans);
            if (!state.referenceAsset.isEmpty())
            {
                object->_setReferencedAsset(state.referenceAsset);
            }
            replacement._sceneObjects.push_back(std::move(object));
        }

        const bool wasActive = _isActive;
        auto* world = _world;
        deactivate();
        for (auto&& object : _sceneObjects)
        {
            if (object->isInitialized())
            {
                object->deinitialize();
            }
        }
        _sceneObjects.swap(replacement._sceneObjects);
        _sceneName = std::move(replacement._sceneName);
        _uniqueCounterName = 0;
        _postDrawBuffer.clear();
        replacement._sceneObjects.clear();
        for (auto& object : _sceneObjects)
        {
            if (_isInitialized)
            {
                object->initialize();
            }
            else if (object->isInitialized())
            {
                object->deinitialize();
            }
            onObjectAdded->trigger(object.get());
            object->onAddedToScene();
        }
        if (wasActive)
        {
            activate(world);
        }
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

    std::filesystem::path Scene::getCacheDir() const
    {
        return "scenes";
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

    void Scene::requestPlayState(PlayState newState)
    {
        _playState = newState;

        if (_playState == PlayState::Stop)
        {
            deserialize();
        }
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

    void Scene::activate(World* world)
    {
        _isActive = true;
        _world = world;
        if (_world)
        {
            restoreWorldCamera();
        }
        // Copied: a hook may add or remove objects.
        for (auto objects = _sceneObjects; auto& object : objects)
        {
            object->onSceneActivated();
        }
    }

    void Scene::restoreWorldCamera()
    {
        _world->currentCamera = nullptr;
        if (auto camera = _mainCamera.tryLoad(); camera && containsComponent(camera.get()))
        {
            _world->currentCamera = dynamic_cast<BaseCamera*>(camera.get());
            return;
        }
        _mainCamera.reset();
        for (auto& object : _sceneObjects)
        {
            selectCameraFrom(*object);
        }
    }

    void Scene::deactivate()
    {
        if (!_isActive)
        {
            return;
        }
        if (_world)
        {
            // Keeps the camera chosen while this scene was current, however it was chosen.
            if (_world->currentCamera)
            {
                _mainCamera = static_cast<BaseComponent*>(_world->currentCamera);
            }
            _world->currentCamera = nullptr;
        }
        _isActive = false;
        _world = nullptr;
        for (auto objects = _sceneObjects; auto& object : objects)
        {
            object->onSceneDeactivated();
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
        _mainCamera = static_cast<BaseComponent*>(camera);
        if (_world)
        {
            _world->currentCamera = camera;
        }
    }

    bool Scene::containsComponent(const BaseComponent* component) const
    {
        return std::ranges::any_of(_sceneObjects, [component](const auto& object)
                                   { return component->IsSelfOrDescendantOf(object.get()); });
    }

    void Scene::selectCameraFrom(SceneObject& object)
    {
        auto* world = _world;
        if (!world || world->currentCamera)
        {
            return;
        }
        object.forEach(
            [world](BaseComponent* component)
            {
                if (auto* camera = dynamic_cast<BaseCamera*>(component))
                {
                    world->currentCamera = camera;
                    return false;
                }
                return true;
            });
    }

    void Scene::initialize()
    {
        if (_isInitialized)
        {
            return;
        }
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

        _drawModifiers.emplace(RawBackend::GL::ModifiedValue::DepthTest);

        for (auto&& object : _sceneObjects)
        {
            if (auto* s = object->tryCastTo<BaseSpectator>())
            {
                spectator = s;
                traceLog(
                    "Spectator '{}' was found and set in the scene: '{}'. All other spectators are ignored."_f
                    << s->getComponentName() << _sceneName);
                break;
            }
        }

        NX_LATENCY_POINT("Scene initialization finished");
    }

    void Scene::deinitialize()
    {
        deactivate();
        if (!_isInitialized)
        {
            return;
        }
        _isInitialized = false;
        for (auto&& object : _sceneObjects)
        {
            object->deinitialize();
        }
        _postDrawBuffer.clear();
    }

    void Scene::tick(float timeDelta)
    {
        if (spectator)
        {
            if (auto s = spectator.tryLoad())
            {
                s->tick(timeDelta);
            }
        }

        if (getCurrentPlayState() != PlayState::Play)
        {
            return;
        }

        for (auto&& object : _sceneObjects)
        {
            object->tick(timeDelta);
        }
    }
} // namespace NX
