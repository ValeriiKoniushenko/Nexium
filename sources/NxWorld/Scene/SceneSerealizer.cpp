// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "SceneSerealizer.h"

#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/PrivateModuleInfo.h"
#include "Scene.h"

#include <stdexcept>
#include <string>
#include <unordered_set>

namespace
{
    // A camera is saved by name, with the root object that owns it and that object's asset.
    nlohmann::json SerializeCameraRef(const NX::BaseCamera& camera)
    {
        const NX::SceneObject* owner = camera.getOwner() != &camera
                                           ? dynamic_cast<const NX::SceneObject*>(camera.getOwner())
                                           : nullptr;
        auto json = nlohmann::json::object();
        json["ownerObject"] = owner ? owner->getComponentName() : "";
        json["referenceAsset"] = owner ? owner->getReferencedAsset() : camera.getReferencedAsset();
        json["name"] = camera.getComponentName();
        return json;
    }

    // Null when the scene has no such camera.
    NX::BaseCamera* FindCamera(NX::Scene& scene, const nlohmann::json& json)
    {
        const auto name = json["name"].get<Core::StringAtom>();
        const auto owner = json["ownerObject"].get<Core::StringAtom>();
        const auto asset = json["referenceAsset"].get<Core::StringAtom>();

        for (auto& obj : scene.getObjects())
        {
            if (obj->getReferencedAsset() != asset)
            {
                continue;
            }
            if (owner.isEmpty())
            {
                if (obj->getComponentName() == name)
                {
                    if (auto* camera = dynamic_cast<NX::BaseCamera*>(obj.get()))
                    {
                        return camera;
                    }
                }
            }
            else if (obj->getComponentName() == owner)
            {
                NX::BaseCamera* found = nullptr;
                obj->forEach(
                    [&](NX::BaseComponent* component)
                    {
                        if (component->getComponentName() == name)
                        {
                            found = dynamic_cast<NX::BaseCamera*>(component);
                        }
                        return !found;
                    });
                if (found)
                {
                    return found;
                }
            }
        }
        return nullptr;
    }
} // namespace

namespace NX
{

    SceneSerealizer::SceneSerealizer(Scene& scene)
        : _scene(&scene)
    {
    }

    nlohmann::json SceneSerealizer::serialize() const
    {
        auto json = R<Scene>::Serialize(*_scene).getData();
        json["formatVersion"] = 1;
        json[StreamData::lightning] = R<LightningProps>::Serialize(_scene->lightning).getData();
        json[StreamData::sceneObjects] = nlohmann::json::array();

        if (const auto* camera = _scene->getMainCamera())
        {
            json[StreamData::mainCamera] = SerializeCameraRef(*camera);
        }
        if (const auto* camera = _scene->getSpectatorCamera())
        {
            json[StreamData::spectatorCamera] = SerializeCameraRef(*camera);
        }

        if (_scene->getSpectator())
        {
            const auto* ptr = _scene->getSpectator();
            const SceneObject* ownerPtr = ptr->getOwner() != ptr
                                              ? dynamic_cast<const SceneObject*>(ptr->getOwner())
                                              : nullptr;

            auto spectator = nlohmann::json::object();
            spectator["ownerObject"] = ownerPtr ? ownerPtr->getComponentName() : "";
            spectator["referenceAsset"]
                = ownerPtr ? ownerPtr->getReferencedAsset() : ptr->getReferencedAsset();
            spectator["name"] = _scene->getSpectator()->getComponentName();
            json[StreamData::spectator] = spectator;
        }

        for (const auto& obj : _scene->getObjects())
        {
            nlohmann::json state = obj->getSceneState();
            if (!obj->hasReferencedAsset())
            {
                state["componentData"] = obj->serialize();
            }
            json[StreamData::sceneObjects].push_back(std::move(state));
        }

        return json;
    }

    void SceneSerealizer::deserialize(RResourceStream<RJsonResourceStream>& data)
    {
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

        if (json.contains(StreamData::lightning) && !json[StreamData::lightning].is_object())
        {
            throw std::runtime_error("Scene lightning must be an object.");
        }

        // Validate and reconstruct before replacing the authored scene.
        Scene replacement;
        R<Scene>::Deserialize(data, replacement);
        if (json.contains(StreamData::lightning))
        {
            // Absent fields keep their defaults, so older scene files stay readable.
            const auto lightning
                = RResourceStream<RJsonResourceStream>(json[StreamData::lightning]);
            R<LightningProps>::Deserialize(lightning, replacement.lightning);
        }
        if (replacement.getSceneName().isEmpty())
        {
            throw std::runtime_error("Scene name must be set.");
        }
        std::unordered_set<std::string> objectNames;
        for (const auto& value : json[StreamData::sceneObjects])
        {
            SceneState state = value.get<SceneState>();
            // Adding to the scene would invent or change such names, hiding a corrupt file.
            if (state.name.empty())
            {
                warnLog("Scene object must have a name. Was set a new name: '{}'"_f << state.name);
            }
            if (!objectNames.insert(state.name).second)
            {
                warnLog("Scene object name is used twice(or more): " + state.name);
            }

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
                    // Skipping the object would drop it from the file on the next save.
                    throw std::runtime_error("Inline scene object '" + state.name
                                             + "' does not match its type '"
                                             + state.assetType.toStdString() + "'.");
                }
                component = GetGlobalComponentFactory().create(type);
                auto stream = RResourceStream<RJsonResourceStream>(componentJson);
                component->deserialize(stream);
            }
            else
            {
                // Unlike a deleted asset, this can only be a corrupt file.
                throw std::runtime_error("Scene object '" + state.name
                                         + "' has neither an asset nor component data.");
            }

            if (!component)
            {
                errorLog(
                    "Cannot find scene object '{}' of type '{}' from asset '{}'. Maybe this asset was deleted or moved."_f
                    << state.name << state.assetType.toStdString()
                    << state.referenceAsset.toStdString());

                continue;
            }

            auto object = Core::DynamicCast<SceneObject>(component);
            if (!object || object->getComponentType() != state.assetType)
            {
                errorLog("Cannot cast & restore scene object '{}' of type '{}' from asset '{}'."_f
                         << state.name << state.assetType.toStdString()
                         << state.referenceAsset.toStdString());
                // The authored scene stays untouched: skipping the object would drop it from
                // the file on the next save.
                throw std::runtime_error("Cannot restore scene object '" + state.name + "'.");
            }

            const auto name = Core::StringAtom::MakeFrom(state.name);
            object->setComponentName(name);
            object->applyTypeSpecificSceneData(state.typeSpecificData);
            object->setTransformations(state.trans);
            if (!state.referenceAsset.isEmpty())
            {
                object->_setReferencedAsset(state.referenceAsset);
            }
            replacement.addObjectToScene(std::move(object));
        }

        const bool wasActive = _scene->isActive();

        _scene->deactivate();
        _scene->setObjectsFromOtherScene(replacement);
        _scene->setSceneName(replacement.getSceneName());
        _scene->lightning = replacement.lightning;

        if (json.contains(StreamData::mainCamera))
        {
            _scene->setMainCamera(FindCamera(*_scene, json[StreamData::mainCamera]));
        }
        // A scene saved before the spectator had its own camera viewed through the main one.
        if (const auto* spectatorCamera = json.contains(StreamData::spectatorCamera)
                                              ? StreamData::spectatorCamera
                                              : StreamData::mainCamera;
            json.contains(spectatorCamera))
        {
            _scene->setSpectatorCamera(FindCamera(*_scene, json[spectatorCamera]));
        }

        if (json.contains(StreamData::spectator))
        {
            const auto spectator = json[StreamData::spectator];
            const auto spectatorName = spectator["name"].get<Core::StringAtom>();
            const auto spectatorAsset = spectator["referenceAsset"].get<Core::StringAtom>();
            const auto spectatorOwner = spectator["ownerObject"].get<Core::StringAtom>();

            for (auto& obj : _scene->getObjects())
            {
                if (spectatorOwner.isEmpty())
                {
                    if (obj->getComponentName() == spectatorName
                        && obj->getReferencedAsset() == spectatorAsset)
                    {
                        auto spectator = Core::DynamicCast<BaseSpectator>(obj);
                        if (spectator)
                        {
                            _scene->setSpectator(spectator.get());
                            break;
                        }
                    }
                }
                else if (obj->getComponentName() == spectatorOwner
                         && obj->getReferencedAsset() == spectatorAsset)
                {
                    obj->forEach(
                        [this, &spectatorName](BaseComponent* component)
                        {
                            if (component->getComponentName() == spectatorName)
                            {
                                if (auto* spectator = dynamic_cast<BaseSpectator*>(component))
                                {
                                    _scene->setSpectator(spectator);
                                    return false;
                                }
                            }
                            return true;
                        });
                }
            }
        }

        if (wasActive)
        {
            _scene->activate();
        }
    }

    const char* SceneSerealizer::getPrefix() const
    {
        return "SceneSerealizer";
    }

    spdlog::logger* SceneSerealizer::getLogger() const
    {
        return NxWorld::getLogger();
    }

    void SceneSerealizer::validateSceneComponent(const nlohmann::json& data)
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
} // namespace NX
