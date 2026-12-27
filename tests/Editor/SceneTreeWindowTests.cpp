// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/Windows/AssetsExplorer/AssetsManagerWindow.h"
#include "Editor/Windows/ModalAssetsSearchPopUp.h"
#include "Editor/Windows/Scenes/ScenePropertiesWindow.h"
#include "Editor/Windows/Scenes/SceneTreeWindow.h"
#include "EditorWindowFixture.h"
#include "Foundation/Configs.h"
#include "NxRuntime/Runtime.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/Scene.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <memory>

namespace
{
    TEST(SceneTreeWindow, HasDefaultNameBeforeInitialization)
    {
        const NX::SceneTreeWindowEWC window;
        EXPECT_FALSE(window.isInitialized());
        EXPECT_EQ(window.getComponentName(), "Scene"_atom);
    }

    TEST(SceneTreeWindow, PreservesExplicitNameDuringConstruction)
    {
        const NX::SceneTreeWindowEWC window("Custom scene tree"_atom);
        EXPECT_EQ(window.getComponentName(), "Custom scene tree"_atom);
    }

    /// The tree with an editor around it, which owns the windows that its buttons open.
    class SceneTreeTopBarTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            _runtime = std::make_unique<NX::Runtime>(*gGameInstance);
            _integration = std::make_unique<NX::EditorIntegration>(*_runtime);
            auto& editor = _integration->getEditor();
            _assets = editor.registerNewWindow<NX::ModalAssetsSearchPopUpEWC>().get();
            _properties = editor.registerNewWindow<NX::ScenePropertiesWindowEWC>().get();
            // Its own name, so the window is not restored from the cache in data/.
            _tree = std::make_unique<NX::SceneTreeWindowEWC>("SceneTreeTopBarTests"_atom);
            _tree->openWindow();
            frames(2);
        }

        void TearDown() override
        {
            _tree.reset();
            _integration.reset();
            _runtime.reset();
            EditorWindowTest::TearDown();
        }

        void frames(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                tick(*_tree);
            }
        }

        /// Clicks the square button with this index in the first line of the window.
        void clickButton(int index)
        {
            const auto* window = ImGui::FindWindowByName(_tree->getWindowTitleWithIcon().c_str());
            ASSERT_NE(window, nullptr);
            const float size = ImGui::GetFrameHeight();
            const float step = size + ImGui::GetStyle().ItemSpacing.x;
            const glm::vec2 center = glm::vec2(window->ContentRegionRect.Min)
                                     + glm::vec2(size / 2.f)
                                     + glm::vec2(step * static_cast<float>(index), 0.f);
            click(center, ImGuiMouseButton_Left);
        }

        void click(glm::vec2 position, ImGuiMouseButton button)
        {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(position.x, position.y);
            frames(2);
            io.AddMouseButtonEvent(button, true);
            frames(1);
            io.AddMouseButtonEvent(button, false);
            frames(1);
        }

        std::unique_ptr<NX::Runtime> _runtime;
        std::unique_ptr<NX::EditorIntegration> _integration;
        std::unique_ptr<NX::SceneTreeWindowEWC> _tree;
        NX::ModalAssetsSearchPopUpEWC* _assets = nullptr;
        NX::ScenePropertiesWindowEWC* _properties = nullptr;
    };

    TEST_F(SceneTreeTopBarTests, TheFirstButtonOffersTheAssetsToAdd)
    {
        clickButton(0);

        EXPECT_TRUE(_assets->isEnabled());
        EXPECT_FALSE(_properties->isEnabled());
    }

    TEST_F(SceneTreeTopBarTests, TheSecondButtonOpensTheSceneProperties)
    {
        clickButton(1);

        EXPECT_FALSE(_assets->isEnabled());
        EXPECT_TRUE(_properties->isEnabled());
    }

    TEST_F(SceneTreeTopBarTests, ThereAreTwoButtonsAfterReopening)
    {
        _tree->closeWindow();
        _tree->openWindow();
        frames(2);

        clickButton(2);
        EXPECT_FALSE(_assets->isEnabled());
        EXPECT_FALSE(_properties->isEnabled());

        clickButton(1);
        EXPECT_TRUE(_properties->isEnabled());
    }

    TEST_F(SceneTreeTopBarTests, TheTreeFollowsTheCurrentSceneAfterReopening)
    {
        _tree->closeWindow();
        _tree->openWindow();

        auto& next = gGameInstance->scenes.createNewScene();
        ASSERT_TRUE(gGameInstance->scenes.setCurrentScene(&next));

        EXPECT_EQ(_tree->getScene(), &next);
    }

    /// Without thumbnails: their textures need OpenGL.
    class TestAssetsWindow : public NX::AssetsManagerWindowEWC
    {
    public:
        using AssetsManagerWindowEWC::AssetsManagerWindowEWC;

    protected:
        void onOpen() override
        {
            BaseFloatEWC::onOpen();
            _pathInput = _toolbarLayout.addChildComponent<NX::Gui::TextInput>();
        }
    };

    /// The menu of an object that was placed from an asset. The Assets window is closed.
    class ShowDerivedAssetTests : public SceneTreeTopBarTests
    {
    protected:
        void SetUp() override
        {
            SceneTreeTopBarTests::SetUp();
            NX::GetAssetsManager()->refreshFilesSystem();
            _explorer = new TestAssetsWindow("ShowDerivedAssetTests"_atom);
            _integration->getEditor().registerNewWindow(
                Core::IntrusivePtr<NX::BaseEWC>(_explorer)); // owned by the editor
        }

        /// Adds an object made from `asset` and chooses "Show derived .nx" in its menu.
        void showAssetOf(const Core::StringAtom& asset)
        {
            auto object = NX::SceneObject::Create();
            object->_setReferencedAsset(asset);
            gGameInstance->scenes.getCurrentScene()->addObjectToScene(std::move(object));
            frames(2);

            const auto* window = ImGui::FindWindowByName(_tree->getWindowTitleWithIcon().c_str());
            const float line = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
            click(glm::vec2(window->ContentRegionRect.Min) + glm::vec2(90.f, line * 1.4f),
                  ImGuiMouseButton_Right);
            click(menuItem(2), ImGuiMouseButton_Left);
        }

        TestAssetsWindow* _explorer = nullptr;
    };

    TEST_F(ShowDerivedAssetTests, OpensTheClosedAssetsWindowInTheFolderOfTheAsset)
    {
        showAssetOf("data/assets/BaseRectangle.nx"_atom);

        EXPECT_TRUE(_explorer->isEnabled());
        EXPECT_TRUE(std::filesystem::equivalent(_explorer->getOpenedPath(),
                                                Foundation::Config::Path::assets));
    }

    TEST_F(ShowDerivedAssetTests, DoesNothingForARenamedOrDeletedAsset)
    {
        showAssetOf("data/assets/ThisAssetWasRenamed.nx"_atom);

        EXPECT_FALSE(_explorer->isEnabled());
    }
} // namespace
