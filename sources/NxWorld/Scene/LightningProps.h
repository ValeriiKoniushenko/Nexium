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

#include "Core/Color.h"
#include "JustReflectMe/Adapter.h"

#include <glm/vec3.hpp>

namespace NX
{
    // The lighting of one scene. Every scene owns and saves its own copy.
    CLASS();
    struct LightningProps
    {
        R_FRIEND(LightningProps);

        FIELD(R::Meta(DisplayName = "Light color"));
        Core::NormColor3 color = Core::NormColor3(1.f);

        FIELD(R::Min = 0.0, R::Max = 10.0, R::Step = 0.05);
        float ambientStrength = 1.f;

        FIELD(R::Min = 0.0, R::Max = 10.0, R::Step = 0.05);
        float minLightStrength = 0.2f;

        FIELD(R::Min = 0.0, R::Max = 10.0, R::Step = 0.05);
        float specularStrength = 0.5f;

        FIELD(R::Min = 0.01, R::Max = 4096.0, R::Step = 2.0);
        float specularPow = 32.f;

        FIELD(R::Min = -1.0, R::Max = 1.0, R::Step = 0.01, R::SuppressLimits,
              R::Meta(DisplayName = "Sun light direction"));
        glm::vec3 sunDirection = glm::vec3(0.5f);
    };

} // namespace NX

#include "LightningProps.generated.h" // added by the code generator. Better don't move it.
