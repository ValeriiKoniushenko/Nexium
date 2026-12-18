// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/BaseWindow.h"
#include "Editor/Windows/Scenes/SceneTabs/SceneDeleteConfirmation.h"
#include "ImGui/imgui_internal.h"
#include "NxWorld/Framework/GameInstance.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace
{
    class TestModal : public NX::BaseModalPopUp
    {
    public:
        int draws = 0;
        int opens = 0;
        int closes = 0;
        std::function<void()> duringDraw;

    protected:
        void onDraw() override
        {
            ++draws;
            if (duringDraw)
            {
                duringDraw();
            }
        }

        void onOpen() override
        {
            BaseModalPopUp::onOpen();
            ++opens;
        }

        void onClose() override
        {
            BaseModalPopUp::onClose();
            ++closes;
        }
    };

    class ModalPopUpTests : public ::testing::Test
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

        /// What ImGui does when another popup is opened at the same level.
        static void closeEveryPopup() { ImGui::ClosePopupToLevel(0, false); }

        std::vector<std::string> _errors;
        SceneFilesGuard _sceneFiles;
    };

    TEST_F(ModalPopUpTests, DrawsWhileOpen)
    {
        TestModal modal;
        modal.open("Modal"_atom);
        for (int frame = 1; frame <= 3; ++frame)
        {
            tick(modal);
            EXPECT_EQ(modal.draws, frame);
            EXPECT_TRUE(ImGui::IsPopupOpen("Modal"));
            nextFrame();
        }
        EXPECT_TRUE(modal.isEnabled());
        EXPECT_EQ(modal.closes, 0);
    }

    TEST_F(ModalPopUpTests, ClosingFromItsOwnDrawIsBalanced)
    {
        TestModal modal;
        modal.duringDraw = [&]
        {
            ImGui::CloseCurrentPopup();
            modal.closeWindow();
        };
        modal.open("Modal"_atom);
        tick(modal);

        EXPECT_FALSE(modal.isEnabled());
        EXPECT_EQ(modal.closes, 1);
        nextFrame();
        tick(modal);
        EXPECT_EQ(modal.draws, 1);
    }

    // The search pop-ups close their window without closing ImGui's popup.
    TEST_F(ModalPopUpTests, ClosingOnlyTheWindowIsBalancedAndReopens)
    {
        TestModal modal;
        modal.duringDraw = [&] { modal.closeWindow(); };
        modal.open("Modal"_atom);
        tick(modal);
        EXPECT_FALSE(modal.isEnabled());
        nextFrame();
        nextFrame();

        modal.duringDraw = {};
        modal.open("Modal"_atom);
        tick(modal);
        EXPECT_TRUE(modal.isEnabled());
        EXPECT_EQ(modal.draws, 2);
        EXPECT_EQ(modal.opens, 2);
    }

    TEST_F(ModalPopUpTests, APopupClosedByImGuiDoesNotEndWhatWasNotBegun)
    {
        TestModal modal;
        modal.open("Modal"_atom);
        tick(modal);
        nextFrame();

        closeEveryPopup();
        tick(modal);

        EXPECT_EQ(modal.draws, 1);
        EXPECT_TRUE(_errors.empty());
    }

    TEST_F(ModalPopUpTests, APopupClosedByImGuiClosesItsWindowAndCanReopen)
    {
        TestModal modal;
        modal.open("Modal"_atom);
        tick(modal);
        nextFrame();

        closeEveryPopup();
        tick(modal);
        EXPECT_FALSE(modal.isEnabled());
        EXPECT_EQ(modal.closes, 1);

        nextFrame();
        modal.open("Modal"_atom);
        tick(modal);
        EXPECT_TRUE(modal.isEnabled());
        EXPECT_EQ(modal.opens, 2);
        EXPECT_EQ(modal.draws, 2);
    }

    TEST_F(ModalPopUpTests, ASecondModalReplacesTheFirst)
    {
        TestModal first;
        TestModal second;
        first.open("First"_atom);
        tick(first);
        tick(second);
        nextFrame();

        second.open("Second"_atom);
        for (int frame = 0; frame < 3; ++frame)
        {
            tick(first);
            tick(second);
            nextFrame();
        }

        EXPECT_FALSE(first.isEnabled());
        EXPECT_TRUE(second.isEnabled());
        EXPECT_EQ(second.draws, 3);
        EXPECT_TRUE(_errors.empty());
    }

    // It keeps the scene to delete until it closes, and refuses to open while it has one.
    TEST_F(ModalPopUpTests, SceneDeleteConfirmationReopensAfterImGuiClosedIt)
    {
        auto& scene = gGameInstance->scenes.createNewScene();
        NX::SceneDeleteConfirmation popup;
        popup.open(&scene);
        tick(popup);
        nextFrame();
        closeEveryPopup();
        tick(popup);
        nextFrame();

        popup.open(&scene);
        tick(popup);

        EXPECT_TRUE(popup.isEnabled());
        EXPECT_TRUE(ImGui::IsPopupOpen("Delete scene?"));
    }
} // namespace
