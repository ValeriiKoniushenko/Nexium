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
#include "ImGui/imgui_internal.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"
#include <array>
#include <functional>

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

        // Draws the window inside a test-owned one; `inWindow` runs after it.
        void drawFrame(const std::function<void()>& inWindow = {})
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(glm::vec2(10, 10));
            ImGui::SetNextWindowSize(glm::vec2(400, 300));
            ImGui::Begin("ScenePropertiesWindowTests", nullptr, ImGuiWindowFlags_NoSavedSettings);
            window.onDraw();
            if (inWindow)
            {
                inWindow();
            }
            ImGui::End();
            ImGui::EndFrame();
        }

        // The widgets live inside the properties table, which scopes their ids.
        static ImGuiID tableItemId(const char* name)
        {
            ImGui::PushOverrideID(ImGui::GetID("##sceneProperties"));
            const auto id = ImGui::GetID(name);
            ImGui::PopID();
            return id;
        }

        static void activate(const char* name) { ImGui::ActivateItemByID(tableItemId(name)); }

        static void selectAllText()
        {
            auto& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Ctrl, true);
            io.AddKeyEvent(ImGuiKey_A, true);
            io.AddKeyEvent(ImGuiKey_A, false);
            io.AddKeyEvent(ImGuiMod_Ctrl, false);
        }

        static void pressEnter()
        {
            auto& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiKey_Enter, true);
            io.AddKeyEvent(ImGuiKey_Enter, false);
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

    TEST_F(ScenePropertiesWindowTests, RenamesSceneOnlyWhenEditingFinishes)
    {
        auto* scene = gGameInstance->scenes.getCurrentScene();
        const auto oldName = scene->getSceneName();
        drawFrame([] { activate("##sceneName"); });
        drawFrame();

        selectAllText();
        drawFrame();
        auto& io = ImGui::GetIO();
        for (const char* text : { "Re", "named", "Props" })
        {
            io.AddInputCharactersUTF8(text);
            drawFrame();
            EXPECT_EQ(scene->getSceneName(), oldName);
        }

        pressEnter();
        drawFrame();
        EXPECT_EQ(scene->getSceneName(), "RenamedProps"_atom);
    }

    TEST_F(ScenePropertiesWindowTests, RefusedRenameRestoresTheSceneName)
    {
        auto& scenes = gGameInstance->scenes;
        auto* scene = scenes.getCurrentScene();
        const auto oldName = scene->getSceneName();
        const auto otherName = scenes.createNewScene().getSceneName();
        drawFrame([] { activate("##sceneName"); });
        drawFrame();

        selectAllText();
        ImGui::GetIO().AddInputCharactersUTF8(otherName.c_str());
        drawFrame();
        pressEnter();
        drawFrame();
        EXPECT_EQ(scene->getSceneName(), oldName);
    }

    TEST_F(ScenePropertiesWindowTests, StartingSceneCheckboxSetsAndClearsTheWorldStartScene)
    {
        auto* scene = gGameInstance->scenes.getCurrentScene();
        auto& world = gGameInstance->world;
        const auto click = [] { activate("##startScene"); };

        drawFrame(click);
        drawFrame();
        drawFrame();
        EXPECT_EQ(world.startScene, scene->getSceneName());

        drawFrame(click);
        drawFrame();
        drawFrame();
        EXPECT_TRUE(world.startScene.isEmpty());
    }

    TEST_F(ScenePropertiesWindowTests, ChoosingAnotherStartingSceneReplacesThePreviousOne)
    {
        auto& scenes = gGameInstance->scenes;
        auto* first = scenes.getCurrentScene();
        auto& second = scenes.createNewScene();
        auto& world = gGameInstance->world;
        world.startScene = first->getSceneName();
        ASSERT_TRUE(scenes.setCurrentScene(&second));

        drawFrame([] { activate("##startScene"); });
        drawFrame();
        drawFrame();
        EXPECT_EQ(world.startScene, second.getSceneName());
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
        scene->setSpectatorCamera(camera.get());
        const auto name = scene->getSceneName();

        drawFrame();
        drawFrame();

        EXPECT_EQ(scene->getSceneName(), name);
        EXPECT_EQ(scene->getMainCamera(), camera.get());
        EXPECT_EQ(scene->getSpectatorCamera(), camera.get());
        EXPECT_EQ(scene->getSpectator(), spectator.get());
    }
} // namespace
