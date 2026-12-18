// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor

#pragma once

#include "Editor/Windows/BaseWindow.h"

#include <cstddef>
#include <string>
#include <vector>

namespace NX
{
    class BaseCamera;
    class BaseSpectator;
    class Scene;
} // namespace NX

namespace NX
{
    /// Properties of the current scene: its name, whether the game starts with it, its main
    /// camera, spectator camera and spectator, and how many objects it holds.
    CLASS();
    class ScenePropertiesWindowEWC : public BaseFloatEWC
    {
        ECS_DECL_NO_CNSTR(ScenePropertiesWindowEWC, NX::BaseFloatEWC);

    public:
        explicit ScenePropertiesWindowEWC(const StringAtom& name = ""_atom);

        [[nodiscard]] const char* getIcon() override;

        void open();

        /// Every object of the scene, children included.
        [[nodiscard]] static std::size_t CountObjects(const Scene& scene);
        /// The cameras the scene can pick as its main one, in tree order.
        [[nodiscard]] static std::vector<BaseCamera*> FindCameras(Scene& scene);
        /// The spectators the scene can pick, in tree order.
        [[nodiscard]] static std::vector<BaseSpectator*> FindSpectators(Scene& scene);

    protected:
        void onDraw() override;

    private:
        void drawSceneName(Scene& scene);
        void drawStartScene(const Scene& scene);
        void drawMainCamera(Scene& scene);
        void drawSpectatorCamera(Scene& scene);
        void drawSpectator(Scene& scene);
        void drawObjectsCount(const Scene& scene);

    private:
        std::string _sceneNameBuffer;
        // Identifies the edited scene by name, so a scene removed meanwhile is not renamed.
        StringAtom _sceneBeingRenamed;
        bool _isEditingSceneName = false;
    };
} // namespace NX

#include "ScenePropertiesWindow.generated.h" // added by the code generator.
