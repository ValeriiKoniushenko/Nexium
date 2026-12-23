// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Foundation/Configs.h"
#include "NxFundamental/ECS/BaseComponent.h"
#include "NxRuntime/Runtime.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/Rectangle.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"
#include "Platform/Input/Window.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"
#include <array>
#include <fstream>

namespace
{
    class TestViewport : public NX::ApplicationIntegration
    {
    public:
        void preInitialize() override {}
        void initialize() override {}
        void readFromCache() override {}
        void writeToCache() override {}
        void tick(float) override {}
        void updateSceneInteraction(NX::Scene&) override {}
        [[nodiscard]] bool isViewportFocused() const override { return true; }
        [[nodiscard]] bool isViewportHovered() const override { return true; }
        void beforeSceneDraw() override {}
        void afterSceneDraw() override {}
        void clearSceneRenderTarget() override {}
        [[nodiscard]] Core::ISize2 getRenderSize() const override
        {
            return Core::ISize2{ 800, 600 };
        }
    };
} // namespace

TEST(RuntimeTests, KeepsBoundGameInstance)
{
    auto executableName = std::to_array("Nexium_Tests");
    std::array<char*, 1> arguments{ executableName.data() };
    NX::GameInstance gameInstance{ 1, arguments.data(), Foundation::Config::Path::data };
    NX::Runtime runtime{ gameInstance };

    EXPECT_EQ(&runtime.getGameInstance(), &gameInstance);
}

TEST(RuntimeTests, GameInstanceAccessExposesAvailableSubsystems)
{
    gGameInstance.reset();

    EXPECT_EQ(NX::GetWorld(), nullptr);
    EXPECT_EQ(NX::GetAssetsManager(), nullptr);
    EXPECT_EQ(NX::GetGameScene(), nullptr);
    EXPECT_FALSE(NX::IsEditorMode());

    auto executableName = std::to_array("Nexium_Tests");
    std::array<char*, 1> arguments{ executableName.data() };
    gGameInstance
        = std::make_unique<NX::GameInstance>(1, arguments.data(), Foundation::Config::Path::data);

    EXPECT_EQ(NX::GetWorld(), &gGameInstance->world);
    EXPECT_EQ(NX::GetAssetsManager(), &gGameInstance->assets);
    EXPECT_EQ(NX::GetGameScene(), gGameInstance->scenes.getCurrentScene());
    EXPECT_TRUE(NX::IsEditorMode());

    gGameInstance->renderMode = NX::GameInstance::RenderMode::GameOnly;
    EXPECT_FALSE(NX::IsEditorMode());

    gGameInstance.reset();
}

TEST(RuntimeTests, SceneChangesClearSelectionWithoutEditorWindows)
{
    const SceneFilesGuard sceneFiles;
    auto executableName = std::to_array("Nexium_Tests");
    std::array<char*, 1> arguments{ executableName.data() };
    // Scenes announce their changes through the global instance, so it must be the one in use.
    // Declared first, so it is released after the runtime and the editor that use it.
    struct GlobalInstance
    {
        explicit GlobalInstance(int count, char** arguments)
        {
            gGameInstance = std::make_unique<NX::GameInstance>(count, arguments,
                                                               Foundation::Config::Path::data);
        }
        GlobalInstance(const GlobalInstance&) = delete;
        GlobalInstance(GlobalInstance&&) = delete;
        GlobalInstance& operator=(const GlobalInstance&) = delete;
        GlobalInstance& operator=(GlobalInstance&&) = delete;
        ~GlobalInstance() { gGameInstance.reset(); }
    } globalInstance{ 1, arguments.data() };
    auto& gameInstance = *gGameInstance;
    NX::Runtime runtime{ gameInstance };
    NX::EditorIntegration editor{ runtime };
    auto& selector = editor.getObjectSelectorManager();
    auto object = NX::SceneObject::Create();
    auto& scenes = gameInstance.scenes;
    auto& next = scenes.createNewScene();

    selector.selectSingleObject(object.get());
    ASSERT_TRUE(selector.isSelected(object.get()));
    EXPECT_TRUE(scenes.setCurrentScene(scenes.getCurrentScene()));
    EXPECT_TRUE(selector.isSelected(object.get()));
    EXPECT_TRUE(scenes.setCurrentScene(&next));
    EXPECT_TRUE(selector.getSelectedObjects().empty());

    selector.selectSingleObject(object.get());
    scenes.removeScene(&next);
    EXPECT_TRUE(selector.getSelectedObjects().empty());

    selector.selectSingleObject(object.get());
    scenes.resetScenes();
    EXPECT_TRUE(selector.getSelectedObjects().empty());
}

TEST(RuntimeTests, LinksWorldComponentRegistrars)
{
    const auto& factory = NX::GetGlobalComponentFactory();

    EXPECT_TRUE(factory.containsSuchType("NX::SceneObj::Rectangle"_atom));
    EXPECT_TRUE(factory.containsSuchType("NX::SceneObj::RectangleAnimated"_atom));
}

TEST(RuntimeTests, OrthographicCameraZoomUpdatesProjectionAroundFrameCenter)
{
    auto executableName = std::to_array("Nexium_Tests");
    std::array<char*, 1> arguments{ executableName.data() };
    gGameInstance
        = std::make_unique<NX::GameInstance>(1, arguments.data(), Foundation::Config::Path::data);
    TestViewport viewport;
    gGameInstance->setApplicationIntegration(&viewport);

    {
        NX::OrthographicCamera camera;
        const auto original = camera.getMatrix();
        camera.setZoom(2.f);
        const auto zoomed = camera.getMatrix();

        EXPECT_FLOAT_EQ(zoomed[0][0], original[0][0] * 2.f);
        EXPECT_FLOAT_EQ(zoomed[1][1], original[1][1] * 2.f);
        const auto center = zoomed * glm::vec4(400.f, 300.f, 0.f, 1.f);
        EXPECT_NEAR(center.x, 0.f, 0.0001f);
        EXPECT_NEAR(center.y, 0.f, 0.0001f);

        camera.applyTypeSpecificSceneData({ { "_zoom", 0.f } });
        EXPECT_FLOAT_EQ(camera.getZoom(), 0.001f);
    }

    gGameInstance.reset();
}

TEST(RuntimeTests, DefaultRectangleIsInsideSpectatorAssetDepthRange)
{
    auto executableName = std::to_array("Nexium_Tests");
    std::array<char*, 1> arguments{ executableName.data() };
    gGameInstance
        = std::make_unique<NX::GameInstance>(1, arguments.data(), Foundation::Config::Path::data);
    TestViewport viewport;
    gGameInstance->setApplicationIntegration(&viewport);

    {
        std::ifstream spectatorFile(Foundation::Config::Path::assets / "2D_Spectator.nx");
        std::ifstream rectangleFile(Foundation::Config::Path::assets / "BaseRectangle.nx");
        const auto spectatorData = nlohmann::json::parse(spectatorFile);
        const auto rectangleData = nlohmann::json::parse(rectangleFile);
        NX::Spectator2D spectator;
        NX::SceneObj::Rectangle rectangle;
        auto spectatorStream = RResourceStream<RJsonResourceStream>(spectatorData.at("data"));
        auto rectangleStream = RResourceStream<RJsonResourceStream>(rectangleData.at("data"));
        spectator.deserialize(spectatorStream);
        rectangle.deserialize(rectangleStream);

        auto* camera = spectator.findFirstChildOf<NX::OrthographicCamera>();
        EXPECT_NE(camera, nullptr);
        if (camera)
        {
            const auto clip = camera->getMatrix() * glm::vec4(rectangle.getPosition(), 1.f);
            EXPECT_GE(clip.z, -clip.w);
            EXPECT_LE(clip.z, clip.w);
        }
    }

    gGameInstance.reset();
}
