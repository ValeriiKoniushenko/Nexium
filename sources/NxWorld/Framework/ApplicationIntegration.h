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

#include "Core/Size.h"

namespace NX
{
    class Scene;

    class ApplicationIntegration
    {
    public:
        ApplicationIntegration() = default;
        ApplicationIntegration(const ApplicationIntegration&) = delete;
        ApplicationIntegration(ApplicationIntegration&&) = delete;
        ApplicationIntegration& operator=(const ApplicationIntegration&) = delete;
        ApplicationIntegration& operator=(ApplicationIntegration&&) = delete;
        virtual ~ApplicationIntegration() = default;

        // Will be called before full ECS type registration
        virtual void preInitialize() = 0;

        // Will be called after full ECS type registration
        virtual void initialize() = 0;

        virtual void readFromCache() = 0;
        virtual void writeToCache() = 0;
        virtual void tick(float delta) = 0;
        virtual void updateSceneInteraction(Scene& scene) = 0;
        [[nodiscard]] virtual bool isViewportFocused() const = 0;
        /// The cursor is over the game viewport. Unlike focus, ImGui does not change it on a
        /// middle or right click, so it tells where a camera drag was started.
        [[nodiscard]] virtual bool isViewportHovered() const = 0;
        virtual void beforeSceneDraw() = 0;
        virtual void afterSceneDraw() = 0;
        virtual void clearSceneRenderTarget() = 0;
        [[nodiscard]] virtual Core::ISize2 getRenderSize() const = 0;
    };
} // namespace NX
