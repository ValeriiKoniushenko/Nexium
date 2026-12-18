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
#include "EditorWindowFixture.h"

#include "gtest/gtest.h"
#include <functional>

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

    class ModalPopUpTests : public EditorTestUtils::EditorWindowTest
    {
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

    // The editor saves which windows are open, pop-ups included, and enables them on the next
    // start.
    TEST_F(ModalPopUpTests, APopupEnabledWithoutBeingOpenedClosesItself)
    {
        TestModal modal;
        modal.openWindow();

        tick(modal);

        EXPECT_FALSE(modal.isEnabled());
        EXPECT_EQ(modal.draws, 0);
        EXPECT_EQ(modal.closes, 1);

        nextFrame();
        modal.open("Modal"_atom);
        tick(modal);
        EXPECT_TRUE(modal.isEnabled());
        EXPECT_EQ(modal.draws, 1);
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
