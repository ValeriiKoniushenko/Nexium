// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Editor/Windows/AssetsExplorer/AssetsManagerWindow.h"
#include "Editor/Windows/ModalCreateBlueprint.h"
#include "EditorWindowFixture.h"
#include "NxRuntime/Runtime.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <iterator>
#include <memory>
#include <string_view>

namespace
{
    class TestAssetsManagerWindow : public NX::AssetsManagerWindowEWC
    {
    public:
        using AssetsManagerWindowEWC::AssetsManagerWindowEWC;

        using AssetsManagerWindowEWC::createFolderAutoName;
        using AssetsManagerWindowEWC::onDraw;
    };

    class AssetsManagerWindowTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            _directory = EditorTestUtils::MakeTemporaryDirectory();
        }

        void TearDown() override
        {
            std::filesystem::remove_all(_directory);
            EditorWindowTest::TearDown();
        }

        [[nodiscard]] bool hasFolder(std::string_view name) const
        {
            return std::filesystem::is_directory(_directory / name);
        }

        [[nodiscard]] auto countEntries() const
        {
            return std::distance(std::filesystem::directory_iterator(_directory), {});
        }

        /// Finds a child window by the name given to BeginChild().
        [[nodiscard]] static const ImGuiWindow* findChild(std::string_view name)
        {
            for (const auto* window : ImGui::GetCurrentContext()->Windows)
            {
                if (window->ChildId != 0
                    && std::string_view(window->Name).contains("/" + std::string(name) + "_"))
                {
                    return window;
                }
            }
            return nullptr;
        }

        TestAssetsManagerWindow _window;
        std::filesystem::path _directory;
    };

    TEST_F(AssetsManagerWindowTests, EveryCreatedFolderGetsItsOwnName)
    {
        for (int i = 1; i <= 3; ++i)
        {
            SCOPED_TRACE(i);
            _window.createFolderAutoName(_directory);
            EXPECT_TRUE(hasFolder("NewFolder_" + std::to_string(i)));
            EXPECT_EQ(countEntries(), i);
        }
    }

    TEST_F(AssetsManagerWindowTests, ACreatedFolderTakesTheFirstFreeName)
    {
        std::filesystem::create_directory(_directory / "NewFolder_1");
        std::filesystem::create_directory(_directory / "NewFolder_3");

        _window.createFolderAutoName(_directory);

        EXPECT_TRUE(hasFolder("NewFolder_2"));
        EXPECT_EQ(countEntries(), 3);
    }

    // The folder tree is 200 px wide, so in a narrow window the explorer is completely cut off.
    TEST_F(AssetsManagerWindowTests, AnInvisibleExplorerIsStillClosed)
    {
        for (int frame = 0; frame < 3; ++frame)
        {
            SCOPED_TRACE(frame);
            ImGui::SetNextWindowSize(glm::vec2(150, 300));
            ImGui::Begin("Assets");
            const auto* host = ImGui::GetCurrentContext()->CurrentWindow;

            _window.onDraw();

            EXPECT_EQ(ImGui::GetCurrentContext()->CurrentWindow, host);
            ImGui::End();
            nextFrame();
        }
        const auto* explorer = findChild("Explorer");
        ASSERT_NE(explorer, nullptr);
        EXPECT_TRUE(explorer->SkipItems); // otherwise this test checks nothing
    }

    /// The opened window with an editor around it, which owns the pop-up of the tree's button.
    class CreateBlueprintButtonTests : public AssetsManagerWindowTests
    {
    protected:
        void SetUp() override
        {
            AssetsManagerWindowTests::SetUp();
            _runtime = std::make_unique<NX::Runtime>(*gGameInstance);
            _integration = std::make_unique<NX::EditorIntegration>(*_runtime);
            auto& editor = _integration->getEditor();
            _popup = editor.registerNewWindow<NX::ModalCreateBlueprintEWC>().get();
            // Its own name, so the window is not restored from the cache in data/.
            _assets = new TestAssetsManagerWindow("CreateBlueprintButtonTests"_atom);
            editor.registerNewWindow(Core::IntrusivePtr<NX::BaseEWC>(_assets), true);
            // Empty: thumbnails need textures, and there is no OpenGL here.
            _assets->tryOpenPath(_directory);
            frames(2);
        }

        void TearDown() override
        {
            _integration.reset();
            _runtime.reset();
            AssetsManagerWindowTests::TearDown();
        }

        void frames(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                ImGui::SetNextWindowSize(glm::vec2(700, 400));
                tick(*_assets);
            }
        }

        /// Clicks the line of the button, `x` pixels from the left edge of the folder tree.
        void click(float x)
        {
            const float y = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeight() / 2.f;
            const glm::vec2 position = glm::vec2(findChild("Explorer tree")->Pos) + glm::vec2(x, y);
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(position.x, position.y);
            frames(2);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frames(1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frames(1);
        }

        [[nodiscard]] static float treeWidth() { return findChild("Explorer tree")->Size.x; }
        [[nodiscard]] static float gap() { return ImGui::GetStyle().ItemSpacing.x; }

        std::unique_ptr<NX::Runtime> _runtime;
        std::unique_ptr<NX::EditorIntegration> _integration;
        TestAssetsManagerWindow* _assets = nullptr;
        NX::ModalCreateBlueprintEWC* _popup = nullptr;
    };

    TEST_F(CreateBlueprintButtonTests, TheButtonStartsAfterAGap)
    {
        click(gap() - 2.f);
        EXPECT_FALSE(_popup->isEnabled());

        click(gap() + 2.f);
        EXPECT_TRUE(_popup->isEnabled());
    }

    TEST_F(CreateBlueprintButtonTests, TheButtonEndsWithAGap)
    {
        click(treeWidth() - gap() + 2.f);
        EXPECT_FALSE(_popup->isEnabled());

        click(treeWidth() - gap() - 2.f);
        EXPECT_TRUE(_popup->isEnabled());
    }

    TEST_F(CreateBlueprintButtonTests, TheButtonWorksAfterReopening)
    {
        _assets->closeWindow();
        _assets->openWindow();
        _assets->tryOpenPath(_directory);
        frames(2);

        click(treeWidth() / 2.f);

        EXPECT_TRUE(_popup->isEnabled());
    }
} // namespace
