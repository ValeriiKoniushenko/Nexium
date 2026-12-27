// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "Editor/Windows/BaseWindow.h"
#include "Foundation/BaseLog.h"
#include "Foundation/Configs.h"
#include "ImGui/imgui.h"
#include "ImGui/imgui_internal.h"
#include "NxWorld/Framework/GameInstance.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace EditorTestUtils
{
    /// Creates an empty directory that no other test or test process uses.
    [[nodiscard]] inline std::filesystem::path MakeTemporaryDirectory()
    {
        const auto uniquePart = std::chrono::steady_clock::now().time_since_epoch().count();
        auto path = std::filesystem::temp_directory_path()
                    / ("nexium_editor_tests_" + std::to_string(uniquePart));
        std::filesystem::create_directories(path);
        return path;
    }

    /// How many messages with this text were logged since the last call. Other messages are
    /// dropped: GLFW, for one, logs errors when a graphics test ran earlier in the process.
    [[nodiscard]] inline int TakeLogs(std::string_view text)
    {
        auto& queue = Foundation::LogQueue::Instance();
        int count = 0;
        while (!queue.isEmpty())
        {
            count += queue.frontAndPop().message.toStdStringView().contains(text) ? 1 : 0;
        }
        return count;
    }

    /// A game instance and a headless ImGui context (no GL) for testing whole editor windows.
    /// A test fails when a window uses ImGui wrongly.
    class EditorWindowTest : public ::testing::Test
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
            // Collect ImGui's "wrong usage" errors instead of aborting on them.
            io.ConfigErrorRecoveryEnableAssert = false;
            auto& g = *ImGui::GetCurrentContext();
            g.ErrorCallback = [](ImGuiContext*, void* errors, const char* message)
            { static_cast<std::vector<std::string>*>(errors)->emplace_back(message); };
            g.ErrorCallbackUserData = &_errors;
            unsigned char* pixels = nullptr;
            int width = 0;
            int height = 0;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
            ImGui::NewFrame();
        }

        void TearDown() override
        {
            ImGui::EndFrame();
            ImGui::DestroyContext();
            gGameInstance.reset();
            EXPECT_TRUE(_errors.empty()) << _errors.front();
        }

        static void nextFrame()
        {
            ImGui::EndFrame();
            ImGui::NewFrame();
        }

        /// Ticks the window and checks that it left ImGui's window and popup stacks as they were.
        static void tick(NX::BaseEWC& window)
        {
            const auto& g = *ImGui::GetCurrentContext();
            const auto* current = g.CurrentWindow;
            const int windows = g.CurrentWindowStack.Size;
            const int popups = g.BeginPopupStack.Size;
            window.tick(0.f);
            EXPECT_EQ(g.CurrentWindow, current);
            EXPECT_EQ(g.CurrentWindowStack.Size, windows);
            EXPECT_EQ(g.BeginPopupStack.Size, popups);
        }

        /// The middle of an item of the open menu. The menu must have no separators.
        [[nodiscard]] static glm::vec2 menuItem(int index)
        {
            const auto& stack = ImGui::GetCurrentContext()->OpenPopupStack;
            if (stack.empty() || !stack.back().Window)
            {
                ADD_FAILURE() << "No menu is open";
                return {};
            }
            const float line = ImGui::GetTextLineHeight();
            const float step = line + ImGui::GetStyle().ItemSpacing.y;
            return glm::vec2(stack.back().Window->ContentRegionRect.Min)
                   + glm::vec2(20.f, line / 2.f + step * static_cast<float>(index));
        }

        /// Closes every collapsing header with this title, as a click on it does.
        static void collapse(const char* title)
        {
            for (auto* window : ImGui::GetCurrentContext()->Windows)
            {
                window->StateStorage.SetInt(window->GetID(title), 0);
            }
        }

        /// What ImGui does when another popup is opened at the same level.
        static void closeEveryPopup() { ImGui::ClosePopupToLevel(0, false); }

        std::vector<std::string> _errors;
        SceneFilesGuard _sceneFiles;
    };
} // namespace EditorTestUtils
