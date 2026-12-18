// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Camera.h"

#include "NxWorld/Framework/GameInstance.h"
#include "Platform/Input/Window.h"
#include "glm/ext/matrix_clip_space.hpp"
#include "glm/ext/matrix_transform.hpp"
#define GLM_ENABLE_EXPERIMENTAL
#include "glm/gtx/euler_angles.hpp"
#include "glm/gtx/string_cast.hpp"

#include <cmath>

namespace NX
{
    ECS_IMPL(BaseCamera);
    ECS_IMPL(OrthographicCamera);
    ECS_IMPL(PerspectiveCamera);

    void BaseCamera::recalculateCameraMatrices()
    {
        _worldPos = SceneObject::getGlobalPosition();

        // A camera rig's angles rotate the view, not the camera, so they compose in the order
        // opposite to the model matrices: the camera's own rotation is applied last.
        auto rotation = getRotationMatrix();
        for (const auto* p = getParent(); p; p = p->getParent())
        {
            if (const auto* t = dynamic_cast<const Transformable*>(p))
            {
                rotation = rotation * t->getRotationMatrix();
            }
        }

        glm::vec3 angles;
        glm::extractEulerAngleXYZ(rotation, angles.x, angles.y, angles.z);
        _worldRotation = glm::degrees(angles);

        _cachedModelMatrix = glm::translate(rotation, -_worldPos);

        _isDirtyModelMatrix = false;
    }

    void BaseCamera::recalculateMatrices(const glm::mat4& mat)
    {
        // Stores the model matrix in _cachedModelMatrix for the children, so restore the view.
        Actor::recalculateMatrices(mat);
        recalculateCameraMatrices();

        // getMatrix() still has to combine the new view with the projection.
        _isDirtyModelMatrix = true;
    }

    void BaseCamera::tryToRecalculateCameraMatrices()
    {
        if (_isDirtyModelMatrix)
        {
            recalculateCameraMatrices();
        }
    }

    void BaseCamera::invalidateCameraMatrices()
    {
        _isDirtyProjMatrix = true;
    }

    nlohmann::json BaseCamera::getTypeSpecificSceneDataAsJson() const
    {
        auto out = Actor::getTypeSpecificSceneDataAsJson();

        out["_near"] = _near;
        out["_far"] = _far;
        return out;
    }

    void BaseCamera::applyTypeSpecificSceneData(const nlohmann::json& data)
    {
        Actor::applyTypeSpecificSceneData(data);

        if (data.contains("_near"))
        {
            _near = data.value("_near", 0.1f);
        }
        if (data.contains("_far"))
        {
            _far = data.value("_far", 1000.f);
        }
    }

    Core::StringAtom BaseCamera::getCacheHash() const
    {
        return getComponentType() + "_" + getComponentName();
    }

    BaseCamera::~BaseCamera()
    {
        if (gGameInstance)
        {
            auto* scene = GetGameScene();
            if (scene && scene->isMainCamera(this))
            {
                scene->setMainCamera(nullptr);
            }
            if (scene && scene->isSpectatorCamera(this))
            {
                gGameInstance->resetCamera();
            }
        }
    }

    Core::FSize2 BaseCamera::getOutputFrameSize()
    {
        return static_cast<Core::FSize2>(gGameInstance->getRenderSize());
    }

    void BaseCamera::setNear(float value) noexcept
    {
        _near = value;
        _isDirtyProjMatrix = true;
    }

    void BaseCamera::setFar(float value) noexcept
    {
        _far = value;
        _isDirtyProjMatrix = true;
    }

    const glm::mat4& OrthographicCamera::getMatrix()
    {
        if (_isDirtyProjMatrix)
        {
            auto frame = getOutputFrameSize();
            const auto halfWidth = frame.width / (2.f * _zoom);
            const auto halfHeight = frame.height / (2.f * _zoom);
            _cachedProjMatrix = glm::ortho(
                frame.width / 2.f - halfWidth, frame.width / 2.f + halfWidth,
                frame.height / 2.f - halfHeight, frame.height / 2.f + halfHeight, _near, _far);

            _cachedCalculatedMatrix
                = _cachedProjMatrix * _cachedModelMatrix; // in such a context Model == View

            _isDirtyProjMatrix = false;
        }

        if (_isDirtyModelMatrix)
        {
            recalculateCameraMatrices();

            _cachedCalculatedMatrix
                = _cachedProjMatrix * _cachedModelMatrix; // in such context Model == View
        }

        return _cachedCalculatedMatrix;
    }

    void OrthographicCamera::setZoom(float zoom) noexcept
    {
        _zoom = std::clamp(zoom, minZoom, maxZoom);
        _isDirtyProjMatrix = true;
    }

    glm::vec3 OrthographicCamera::putMouseRay(float length)
    {
        const auto mouse = Platform::Mouse::GetInViewportPosition();

        const auto frame = getOutputFrameSize();
        const float x = (2.0f * mouse.x / frame.width) - 1.0f;
        const float y = 1.0f - (2.0f * mouse.y / frame.height);

        const auto rayClip = glm::vec4(x, y, -1.0f, 1.0f);
        glm::vec4 rayEye = glm::inverse(_cachedProjMatrix) * rayClip;
        rayEye.z = -1.0f;
        rayEye.w = 1.0f;

        const auto rayOriginWorld = glm::vec3(glm::inverse(_cachedModelMatrix) * rayEye);

        constexpr glm::vec4 forwardEye(0.0f, 0.0f, -1.0f, 0.0f);
        const glm::vec3 ray_world
            = glm::normalize(glm::vec3(glm::inverse(_cachedModelMatrix) * forwardEye));

        return rayOriginWorld + ray_world * length;
    }

    nlohmann::json OrthographicCamera::getTypeSpecificSceneDataAsJson() const
    {
        auto out = BaseCamera::getTypeSpecificSceneDataAsJson();

        out["_zoom"] = _zoom;

        return out;
    }

    void OrthographicCamera::applyTypeSpecificSceneData(const nlohmann::json& data)
    {
        BaseCamera::applyTypeSpecificSceneData(data);

        if (data.contains("_zoom"))
        {
            setZoom(data.value("_zoom", 1.f));
        }
    }

    const glm::mat4& PerspectiveCamera::getMatrix()
    {
        if (_isDirtyProjMatrix)
        {
            _cachedProjMatrix
                = glm::perspective(glm::radians(_fov), _aspect.width / _aspect.height, _near, _far);

            _cachedCalculatedMatrix
                = _cachedProjMatrix * _cachedModelMatrix; // in such a context Model == View

            _isDirtyProjMatrix = false;
        }

        if (_isDirtyModelMatrix)
        {
            recalculateCameraMatrices();

            _cachedCalculatedMatrix
                = _cachedProjMatrix * _cachedModelMatrix; // in such context Model == View
        }

        return _cachedCalculatedMatrix;
    }

    void PerspectiveCamera::lookAt(const glm::vec3& targetPosition)
    {
        const auto direction = glm::normalize(targetPosition - getPosition());

        const auto yaw = static_cast<float>(glm::degrees(atan2(-direction.x, direction.z)));
        const auto pitch = static_cast<float>(glm::degrees(asin(direction.y)));

        setRotation({ pitch, yaw, 0.0f });
    }

    void PerspectiveCamera::setAspect(Core::FSize2 size) noexcept
    {
        _aspect = size;
        _isDirtyProjMatrix = true;
    }

    void PerspectiveCamera::setFov(float fov) noexcept
    {
        _fov = std::clamp(fov, minFov, maxFov);
        _isDirtyProjMatrix = true;
    }

    glm::vec3 PerspectiveCamera::putMouseRay(float length)
    {
        const auto mouse = Platform::Mouse::GetInViewportPosition();

        const auto frame = getOutputFrameSize();
        const float x = (2.0f * mouse.x / frame.width) - 1.0f;
        const float y = 1.0f - (2.0f * mouse.y / frame.height);

        const auto rayClip = glm::vec4(x, y, -1.0f, 1.0f);
        glm::vec4 rayEye = glm::inverse(_cachedProjMatrix) * rayClip;
        rayEye = glm::vec4(rayEye.x, rayEye.y, -1.0f, 0.0f);
        const glm::vec3 ray_world
            = glm::normalize(glm::vec3(glm::inverse(_cachedModelMatrix) * rayEye));

        return _position + ray_world * length;
    }

} // namespace NX
