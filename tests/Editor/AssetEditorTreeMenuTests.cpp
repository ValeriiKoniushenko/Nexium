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
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/Windows/ModalECSSearchPopUp.h"
#include "Editor/Windows/NxECSBasedEditor.h"
#include "EditorWindowFixture.h"
#include "NxRuntime/Runtime.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"

#include "gtest/gtest.h"
#include <memory>
#include <string_view>

namespace
{
    class TestAssetEditor : public NX::NxECSBasedEditorEWC
    {
    public:
        using NxECSBasedEditorEWC::NxECSBasedEditorEWC;

        /// Shows an asset in memory, so nothing is written to its file.
        void show(const NX::NXECSAsset& asset)
        {
            _targetAsset = asset;
            select(asset->getData().get());
        }

        void select(NX::BaseComponent* component) { _targetComponent = component; }
    };

    class TestSearchPopUp : public NX::ModalECSSearchPopUpEWC
    {
    public:
        void setName(const std::string& name) { _nameInput->input->setInputtedData(name); }
    };

    class AssetEditorTreeMenuTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            NX::GetGlobalComponentFactory().initializeTypeToTagMap();
            _runtime = std::make_unique<NX::Runtime>(*gGameInstance);
            _integration = std::make_unique<NX::EditorIntegration>(*_runtime);
            _popup = new TestSearchPopUp; // owned by the editor
            _integration->getEditor().registerNewWindow(Core::IntrusivePtr<NX::BaseEWC>(_popup));
            // Its own name, so the window is not restored from the cache in data/.
            _window = std::make_unique<TestAssetEditor>("AssetEditorTreeMenuTests"_atom);
            _window->openWindow();
            frames(2);
        }

        void TearDown() override
        {
            _window = nullptr;
            _integration.reset();
            _runtime.reset();
            EditorWindowTest::TearDown();
        }

        void frames(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                ImGui::SetNextWindowSize(glm::vec2(700, 500));
                tick(*_window);
                tick(*_popup);
            }
        }

        void click(glm::vec2 position, ImGuiMouseButton button)
        {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(position.x, position.y);
            frames(2);
            io.AddMouseButtonEvent(button, true);
            frames(1);
            io.AddMouseButtonEvent(button, false);
            frames(2);
        }

        [[nodiscard]] static const ImGuiWindow& tree()
        {
            for (const auto* window : ImGui::GetCurrentContext()->Windows)
            {
                if (std::string_view(window->Name).contains("/Tree_"))
                {
                    return *window;
                }
            }
            throw std::runtime_error("The tree is not drawn");
        }

        /// The middle of a line of the tree; a line far below the last one is empty space.
        [[nodiscard]] static glm::vec2 line(int index)
        {
            const float height = ImGui::GetTextLineHeight();
            const float step = height + ImGui::GetStyle().ItemSpacing.y;
            return glm::vec2(tree().ContentRegionRect.Min)
                   + glm::vec2(60.f, height / 2.f + step * static_cast<float>(index));
        }

        /// Opens the menu there, chooses its only item, "Add new component", and confirms.
        void addComponentFromMenuAt(glm::vec2 position)
        {
            click(position, ImGuiMouseButton_Right);
            click(menuItem(0), ImGuiMouseButton_Left);
            ASSERT_TRUE(_popup->isEnabled());
            _popup->setName("added");
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
            frames(1);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
            frames(1);
            ASSERT_FALSE(_popup->isEnabled());
        }

        std::unique_ptr<NX::Runtime> _runtime;
        std::unique_ptr<NX::EditorIntegration> _integration;
        std::unique_ptr<TestAssetEditor> _window;
        TestSearchPopUp* _popup = nullptr;
    };

    // The window is open without an asset after every start of the editor.
    TEST_F(AssetEditorTreeMenuTests, NothingCanBeAddedWithoutAnAsset)
    {
        click(line(3), ImGuiMouseButton_Right);
        click(menuItem(0), ImGuiMouseButton_Left);

        EXPECT_FALSE(_popup->isEnabled());
    }

    /// An asset with one child, whose root is selected.
    class AssetEditorNodeMenuTests : public AssetEditorTreeMenuTests
    {
    protected:
        void SetUp() override
        {
            AssetEditorTreeMenuTests::SetUp();
            NX::GetAssetsManager()->refreshFilesSystem();
            auto asset = NX::GetAssetsManager()->getEcsAsset("data/assets/BaseRectangle.nx"_atom);
            ASSERT_TRUE(asset);
            _root = asset->getData().get();
            _root->attachChild(NX::BaseComponent::Ptr(NX::SceneObject::Create()));
            _child = _root->getChildren().front().get();
            _window->show(asset);
            frames(2);
        }

        NX::BaseComponent* _root = nullptr;
        NX::BaseComponent* _child = nullptr;
    };

    TEST_F(AssetEditorNodeMenuTests, TheEmptySpaceAddsToTheRoot)
    {
        _window->select(_child);

        addComponentFromMenuAt(line(4));

        EXPECT_EQ(_root->getChildrenCount(), 2U);
        EXPECT_EQ(_child->getChildrenCount(), 0U);
    }

    TEST_F(AssetEditorNodeMenuTests, AComponentIsAddedToTheClickedOneNotToTheSelectedOne)
    {
        addComponentFromMenuAt(line(1));

        EXPECT_EQ(_root->getChildrenCount(), 1U);
        EXPECT_EQ(_child->getChildrenCount(), 1U);
    }
} // namespace
