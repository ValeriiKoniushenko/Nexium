// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor::Gizmo

#pragma once

#include "glm/glm.hpp"

struct ImDrawList;

namespace NX
{
    class BaseCamera;
    class SceneObject;
    class Transformable;

    class SceneGizmo
    {
    public:
        SceneGizmo() = default;
        SceneGizmo(const SceneGizmo&) = delete;
        SceneGizmo(SceneGizmo&&) = delete;
        SceneGizmo& operator=(const SceneGizmo&) = delete;
        SceneGizmo& operator=(SceneGizmo&&) = delete;
        ~SceneGizmo() = default;

        /// Draw and process the gizmo of @p object into @p drawList over the given screen rect.
        void draw(SceneObject& object, BaseCamera& camera, ImDrawList& drawList, glm::vec2 position,
                  glm::vec2 size);
        [[nodiscard]] bool blocksPicking() const noexcept { return _blocksPicking; }

        static bool ApplyTransform(Transformable& object, const glm::mat4& worldPivot,
                                   const glm::mat4& parent, bool rotate);

    private:
        bool _blocksPicking = false;
    };
} // namespace NX
