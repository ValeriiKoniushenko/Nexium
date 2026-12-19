// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/AssetsExplorer/AssetsManagerWindow.h"
#include "EditorWindowFixture.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <iterator>
#include <string_view>

namespace
{
    class TestAssetsManagerWindow : public NX::AssetsManagerWindowEWC
    {
    public:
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
} // namespace
