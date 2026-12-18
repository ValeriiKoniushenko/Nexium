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

        if (_scene->getSpectatorCamera())
        {
            const auto* ptr = _scene->getSpectatorCamera();
            const SceneObject* ownerPtr = ptr->getOwner() != ptr
                                              ? dynamic_cast<const SceneObject*>(ptr->getOwner())
                                              : nullptr;
            auto mainCamera = nlohmann::json::object();

            mainCamera["ownerObject"] = ownerPtr ? ownerPtr->getComponentName() : "";
            mainCamera["referenceAsset"]
                = ownerPtr ? ownerPtr->getReferencedAsset() : ptr->getReferencedAsset();
            mainCamera["name"] = _scene->getSpectatorCamera()->getComponentName();
            json[StreamData::mainCamera] = mainCamera;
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
            const SceneState state = value.get<SceneState>();
            // Adding to the scene would invent or change such names, hiding a corrupt file.
            if (state.name.empty())
            {
                throw std::runtime_error("Scene object must have a name.");
            }
            if (!objectNames.insert(state.name).second)
            {
                throw std::runtime_error("Scene object name is used twice: " + state.name);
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

            auto object = Core::DynamicCast<SceneObject>(component);
            if (!object || object->getComponentType() != state.assetType)
            {
                errorLog("Cannot restore scene object '{}' of type '{}' from asset '{}'."_f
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
            const auto mainCamera = json[StreamData::mainCamera];
            const auto mainCameraName = mainCamera["name"].get<Core::StringAtom>();
            const auto mainCameraOwner = mainCamera["ownerObject"].get<Core::StringAtom>();
            const auto mainCameraAsset = mainCamera["referenceAsset"].get<Core::StringAtom>();

            for (auto& obj : _scene->getObjects())
            {
                if (mainCameraOwner.isEmpty())
                {
                    if (obj->getComponentName() == mainCameraName
                        && obj->getReferencedAsset() == mainCameraAsset)
                    {
                        auto camera = Core::DynamicCast<BaseCamera>(obj);
                        if (camera)
                        {
                            _scene->setSpectatorCamera(camera.get());
                            break;
                        }
                    }
                }
                else if (obj->getComponentName() == mainCameraOwner
                         && obj->getReferencedAsset() == mainCameraAsset)
                {
                    obj->forEach(
                        [this, &mainCameraName](BaseComponent* component)
                        {
                            if (component->getComponentName() == mainCameraName)
                            {
                                if (auto* camera = dynamic_cast<BaseCamera*>(component))
                                {
                                    _scene->setSpectatorCamera(camera);
                                    return false;
                                }
                            }
                            return true;
                        });
                }
            }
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

    void SceneSerealizer::deserialize()
    {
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
