// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Editor/Windows/ModalAssetsSearchPopUp.h"
#include "Editor/Windows/Scenes/ScenePropertiesWindow.h"
#include "Editor/Windows/Scenes/SceneTreeWindow.h"
#include "EditorWindowFixture.h"
#include "NxRuntime/Runtime.h"

#include "gtest/gtest.h"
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
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(center.x, center.y);
            frames(2);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frames(1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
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
} // namespace
