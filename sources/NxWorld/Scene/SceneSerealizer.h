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

#include "Foundation/BaseLog.h"
#include "JustReflectMe/Adapter.h"

namespace NX
{
    class Scene;

    class SceneSerealizer final : public Foundation::BaseLog
    {
    public:
        struct StreamData
        {
            StreamData() = delete;

            static constexpr const char* sceneObjects = "sceneObjects";
            static constexpr const char* lightning = "lightning";
            static constexpr const char* mainCamera = "mainCameraRef";
            static constexpr const char* spectatorCamera = "spectatorCameraRef";
            static constexpr const char* spectator = "spectatorRef";
        };

    public:
        SceneSerealizer(Scene& scene);
        SceneSerealizer(const SceneSerealizer&) = delete;
        SceneSerealizer(SceneSerealizer&&) = delete;
        SceneSerealizer& operator=(const SceneSerealizer&) = delete;
        SceneSerealizer& operator=(SceneSerealizer&&) = delete;
        ~SceneSerealizer() = default;

        [[nodiscard]] nlohmann::json serialize() const;
        void deserialize(RResourceStream<RJsonResourceStream>& data);
        void deserialize();

        [[nodiscard]] const char* getPrefix() const override;
        [[nodiscard]] spdlog::logger* getLogger() const override;

    private:
        void validateSceneComponent(const nlohmann::json& data);

    private:
        Scene* _scene = nullptr;
    };

} // namespace NX
