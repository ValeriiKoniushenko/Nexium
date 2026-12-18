// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/Scenes/ScenePropertiesWindow.h"
#include "ImGui/imgui.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"
#include <array>

namespace
{
    TEST(ScenePropertiesWindow, HasDefaultNameBeforeInitialization)
    {
        const NX::ScenePropertiesWindowEWC window;
        EXPECT_FALSE(window.isInitialized());
        EXPECT_EQ(window.getComponentName(), "Scene properties"_atom);
    }

    TEST(ScenePropertiesWindow, PreservesExplicitNameDuringConstruction)
    {
        const NX::ScenePropertiesWindowEWC window("Custom properties"_atom);
        EXPECT_EQ(window.getComponentName(), "Custom properties"_atom);
    }

    class TestScenePropertiesWindow : public NX::ScenePropertiesWindowEWC
    {
    public:
        using ScenePropertiesWindowEWC::onDraw;
    };

    class ScenePropertiesWindowTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            auto executable = std::to_array("Nexium_Tests");
            std::array<char*, 1> arguments{ executable.data() };
            gGameInstance = std::make_unique<NX::GameInstance>(1, arguments.data());
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.DisplaySize = glm::vec2(800, 600);
            unsigned char* pixels = nullptr;
            int width = 0;
            int height = 0;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        }

        void TearDown() override
        {
            ImGui::DestroyContext();
            gGameInstance.reset();
        }

        void drawFrame()
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(glm::vec2(10, 10));
            ImGui::SetNextWindowSize(glm::vec2(400, 300));
            ImGui::Begin("ScenePropertiesWindowTests", nullptr, ImGuiWindowFlags_NoSavedSettings);
            window.onDraw();
            ImGui::End();
            ImGui::EndFrame();
        }

        TestScenePropertiesWindow window;
        SceneFilesGuard sceneFiles;
    };

    TEST_F(ScenePropertiesWindowTests, CountsNestedObjectsAndFindsCamerasAndSpectators)
    {
        NX::Scene scene;
        EXPECT_EQ(NX::ScenePropertiesWindowEWC::CountObjects(scene), 0u);

        auto group = NX::SceneObject::Create();
        auto* nestedCamera = group->addChildComponent<NX::OrthographicCamera>("Nested"_atom);
        auto spectator = NX::Spectator2D::Create();
        auto camera = NX::PerspectiveCamera::Create();
        scene.addObjectToScene(group);
        scene.addObjectToScene(spectator);
        scene.addObjectToScene(camera);

        // The group with its camera, the spectator and the camera.
        EXPECT_EQ(NX::ScenePropertiesWindowEWC::CountObjects(scene), 4u);

        const auto cameras = NX::ScenePropertiesWindowEWC::FindCameras(scene);
        ASSERT_EQ(cameras.size(), 2u);
        EXPECT_EQ(cameras[0], nestedCamera);
        EXPECT_EQ(cameras[1], camera.get());

        const auto spectators = NX::ScenePropertiesWindowEWC::FindSpectators(scene);
        ASSERT_EQ(spectators.size(), 1u);
        EXPECT_EQ(spectators[0], spectator.get());
    }

    TEST_F(ScenePropertiesWindowTests, DrawingKeepsTheScenesChoices)
    {
        auto* scene = gGameInstance->scenes.getCurrentScene();
        ASSERT_NE(scene, nullptr);
        auto spectator = NX::Spectator2D::Create();
        auto camera = NX::OrthographicCamera::Create();
        scene->addObjectToScene(spectator);
        scene->addObjectToScene(camera);
        scene->setSpectator(spectator.get());
        scene->setMainCamera(camera.get());
        const auto name = scene->getSceneName();

        drawFrame();
        drawFrame();

        EXPECT_EQ(scene->getSceneName(), name);
        EXPECT_EQ(scene->getMainCamera(), camera.get());
        EXPECT_EQ(scene->getSpectator(), spectator.get());
    }
} // namespace
