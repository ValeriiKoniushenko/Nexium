// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "SceneObject.h"

#include "NxFundamental/Utils/Stringifier.h"
#include "NxWorld/PrivateModuleInfo.h"

#define GLM_ENABLE_EXPERIMENTAL
#include "glm/gtx/euler_angles.hpp"

namespace NX
{

    ECS_IMPL(SceneObject);

    spdlog::logger* SceneObject::getLogger() const
    {
        return NxWorld::getLogger();
    }

    SceneState SceneObject::getSceneState() const
    {
        auto&& name = getComponentName().toStdString();
        return {
            .name = (name.empty() ? Stringify::gcDefaultNoneString.data() : name),
            .trans = static_cast<const Transformable&>(*this),
            .assetType = getComponentType(),
            .referenceAsset = _referencedAsset,
            .typeSpecificData = getTypeSpecificSceneDataAsJson(),
        };
    }

    Tag SceneObject::getTags() const
    {
        return Tag_WorldObject;
    }

    Core::StringAtom SceneObject::shortStringify() const
    {
        auto name = getComponentName();
        if (name.isEmpty())
        {
            return "<no name>"_atom;
        }

        return "{} [{}]"_f << name << getComponentType();
    }

    void SceneObject::recalculateMatrices(const glm::mat4& mat)
    {
        Transformable::recalculateMatrices(mat);

        for (auto&& comp : _children)
        {
            if (auto* trans = dynamic_cast<Transformable*>(comp.get()))
            {
                trans->recalculateMatrices(_cachedModelMatrix);
            }
        }
    }

    void SceneObject::onPreDeserialize(AbstractComponent* obj)
    {
        BaseComponent::onPreDeserialize(obj);
    }

    void SceneObject::onPostDeserialize(AbstractComponent* obj, const RLogsCollector& logs)
    {
        BaseComponent::onPostDeserialize(obj, logs);
        Transformable::onPostDeserialize(dynamic_cast<Transformable*>(obj), logs);
    }

    void SceneObject::onPreSerialize(const AbstractComponent* obj) const
    {
        BaseComponent::onPreSerialize(obj);
    }

    void SceneObject::onPostSerialize(const AbstractComponent* obj,
                                      const RLogsCollector& logs) const
    {
        BaseComponent::onPostSerialize(obj, logs);
    }

    bool SceneObject::hasReferencedAsset() const noexcept
    {
        return !_referencedAsset.isEmpty();
    }

    Core::StringAtom SceneObject::getReferencedAsset() const
    {
#if defined(NEXIUM_DEBUG)
        // Empty means the object does not come from an asset.
        Assert(_referencedAsset.isEmpty() || _referencedAsset.isStatic());
#endif
        return _referencedAsset;
    }

    void SceneObject::_setReferencedAsset(const Core::StringAtom& logicPath)
    {
        _referencedAsset = logicPath;

#if defined(NEXIUM_DEBUG)
        // Empty means the object does not come from an asset.
        Assert(_referencedAsset.isEmpty() || _referencedAsset.isStatic());
#endif
    }

    nlohmann::json SceneObject::getTypeSpecificSceneDataAsJson() const
    {
        nlohmann::json out;

        out["_isEnabled"] = _isEnabled;

        return out;
    }

    void SceneObject::applyTypeSpecificSceneData(const nlohmann::json& data)
    {
        if (data.contains("_isEnabled"))
        {
            _isEnabled = data.value("_isEnabled", true);
        }
    }

    void SceneObject::draw(BaseCamera& camera)
    {
        RawBackend::IDrawable::draw(camera);

        if (!isEnabled())
        {
            return;
        }

        // A child's matrix depends on its ancestors, so only the root can update the tree.
        if (!getParent())
        {
            tryToRecalculateMatrices();
        }

        onDraw(camera);

        for (auto&& child : _children)
        {
            if (auto* object = dynamic_cast<SceneObject*>(child.get()))
            {
                object->draw(camera);
            }
        }
    }

    glm::vec3 SceneObject::getGlobalPosition() const
    {
        glm::vec3 out = getPosition();

        for (const auto* p = getParent(); p; p = p->getParent())
        {
            if (const auto* t = dynamic_cast<const Transformable*>(p))
            {
                out = glm::vec3(t->getLocalMatrix() * glm::vec4(out, 1.f));
            }
        }

        return out;
    }

    glm::vec3 SceneObject::getGlobalRotation() const
    {
        auto rotation = getRotationMatrix();

        for (const auto* p = getParent(); p; p = p->getParent())
        {
            if (const auto* t = dynamic_cast<const Transformable*>(p))
            {
                rotation = t->getRotationMatrix() * rotation;
            }
        }

        glm::vec3 angles;
        glm::extractEulerAngleXYZ(rotation, angles.x, angles.y, angles.z);
        return glm::degrees(angles);
    }

    void SceneObject::makeTransformableTreeDirty()
    {
        forEach(
            [](BaseComponent* obj)
            {
                if (auto* t = dynamic_cast<Transformable*>(obj))
                {
                    t->setDirtyMatrices();
                }
            });
    }

    void SceneObject::onInitialize()
    {
        BaseComponent::onInitialize();
    }

    void SceneObject::onPreInitialize()
    {
        BaseComponent::onPreInitialize();
    }

    void SceneObject::onOutlineStatusChange(bool newStatus)
    {
    }

    void SceneObject::onDirtyMatrix()
    {
        Transformable::onDirtyMatrix();
        makeTransformableTreeDirty();

        // Matrices are recalculated from the root down, and a clean root skips its whole subtree.
        for (auto* ancestor = getParent(); ancestor; ancestor = ancestor->getParent())
        {
            if (auto* transformable = dynamic_cast<Transformable*>(ancestor))
            {
                transformable->setDirtyMatrices();
            }
        }
    }

    void SceneObject::onAddChild(BaseComponent* newChild)
    {
        BaseComponent::onAddChild(newChild);

        // The new child has to be placed relative to this object.
        if (dynamic_cast<Transformable*>(newChild))
        {
            setDirtyMatrices();
            onDirtyMatrix();
        }
    }

    void to_json(nlohmann::json& j, const SceneState& v)
    {
        j["name"] = v.name;
        j["trans"] = R<Transformable>::Serialize(v.trans).getData();
        j["assetType"] = v.assetType;
        j["referenceAsset"] = v.referenceAsset;
        j["typeSpecificData"] = v.typeSpecificData;
    }

    void from_json(const nlohmann::json& j, SceneState& v)
    {
        v.name = j.at("name").get<std::string>();
        R<Transformable>::Deserialize({ j.at("trans") }, v.trans);
        v.assetType = j.at("assetType").get<Core::StringAtom>();
        v.referenceAsset = Core::StringAtom::Intern(j.at("referenceAsset").get<Core::StringAtom>());
        if (j.contains("typeSpecificData"))
        {
            v.typeSpecificData = j.at("typeSpecificData");
        }
    }

} // namespace NX
