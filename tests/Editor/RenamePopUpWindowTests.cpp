// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/AssetsExplorer/RenamePopUpWindow.h"
#include "EditorWindowFixture.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    constexpr const char* gCaption = "Rename file name";

    class RenamePopUpWindowTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // as in the editor

            _directory = EditorTestUtils::MakeTemporaryDirectory();
            _popup = NX::RenamePopUpWindow::Create();
            std::ignore = takeErrorLogs();
        }

        void TearDown() override
        {
            _popup.reset();
            fs::remove_all(_directory);
            EditorWindowTest::TearDown();
        }

        [[nodiscard]] fs::path path(const std::string& name) const { return _directory / name; }

        void createFile(const std::string& name) const { std::ofstream(path(name)) << name; }

        /// Opens the pop-up for the file and waits until its input has the keyboard.
        void open(const std::string& name)
        {
            _popup->open(gCaption, path(name), [this](const fs::path& from, const fs::path& to)
                         { _renames.emplace_back(from, to); });
            frames(4);
        }

        void frames(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                tick(*_popup);
            }
        }

        void press(ImGuiKey key)
        {
            ImGui::GetIO().AddKeyEvent(key, true);
            frames(1);
            ImGui::GetIO().AddKeyEvent(key, false);
            frames(1);
        }

        /// The input selects the old name when it gets the keyboard, so this replaces it.
        void type(const std::string& text)
        {
            ImGui::GetIO().AddInputCharactersUTF8(text.c_str());
            frames(1);
        }

        /// Puts the cursor behind the text of the input that has the focus.
        void clickFocusedInput()
        {
            const auto* window = ImGui::FindWindowByName(gCaption);
            const auto center = ImGui::WindowRectRelToAbs(const_cast<ImGuiWindow*>(window),
                                                          window->NavRectRel[ImGuiNavLayer_Main])
                                    .GetCenter();
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(center.x, center.y);
            frames(1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frames(1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frames(1);
        }

        /// The text drawn by the pop-up in one frame.
        [[nodiscard]] std::string shownText()
        {
            nextFrame();
            ImGui::LogToBuffer();
            tick(*_popup);
            std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            return text;
        }

        /// How many failed renames were logged since the last call.
        [[nodiscard]] static int takeErrorLogs()
        {
            return EditorTestUtils::TakeLogs("Can't rename file");
        }

        void expectRenamedOnce(const std::string& from, const std::string& to)
        {
            EXPECT_FALSE(fs::exists(path(from)));
            EXPECT_TRUE(fs::exists(path(to)));
            ASSERT_EQ(_renames.size(), 1U);
            EXPECT_EQ(_renames.front().first, path(from));
            EXPECT_EQ(_renames.front().second, path(to));
            EXPECT_EQ(takeErrorLogs(), 0);
            expectClosed();
        }

        void expectNotRenamed(const std::string& name)
        {
            EXPECT_TRUE(fs::exists(path(name)));
            EXPECT_EQ(std::distance(fs::directory_iterator(_directory), {}), 1);
            EXPECT_TRUE(_renames.empty());
            EXPECT_EQ(takeErrorLogs(), 0);
        }

        void expectClosed()
        {
            EXPECT_FALSE(_popup->isEnabled());
            frames(2);
            EXPECT_FALSE(ImGui::IsPopupOpen(gCaption));
        }

        Core::IntrusivePtr<NX::RenamePopUpWindow> _popup;
        fs::path _directory;
        std::vector<std::pair<fs::path, fs::path>> _renames;
    };

    // ===================== Renaming =====================

    TEST_F(RenamePopUpWindowTests, EnterRenamesOnce)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Enter);
        expectRenamedOnce("old.txt", "new.txt");
    }

    TEST_F(RenamePopUpWindowTests, KeypadEnterRenamesOnce)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_KeypadEnter);
        expectRenamedOnce("old.txt", "new.txt");
    }

    TEST_F(RenamePopUpWindowTests, ApplyButtonRenamesOnce)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Tab);
        press(ImGuiKey_Space);
        expectRenamedOnce("old.txt", "new.txt");
    }

    // Enter presses the focused button too.
    TEST_F(RenamePopUpWindowTests, EnterOnTheApplyButtonRenamesOnce)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Tab);
        press(ImGuiKey_Enter);
        expectRenamedOnce("old.txt", "new.txt");
    }

    TEST_F(RenamePopUpWindowTests, SpacesAroundTheNameAreTrimmed)
    {
        createFile("old.txt");
        open("old.txt");
        type("  new name.txt ");
        press(ImGuiKey_KeypadEnter);
        expectRenamedOnce("old.txt", "new name.txt");
    }

    // ===================== Not renaming =====================

    TEST_F(RenamePopUpWindowTests, EscapeCancels)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Escape);
        expectNotRenamed("old.txt");
        expectClosed();
    }

    TEST_F(RenamePopUpWindowTests, CancelButtonCancels)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Tab);
        press(ImGuiKey_Tab);
        press(ImGuiKey_Space);
        expectNotRenamed("old.txt");
        expectClosed();
    }

    TEST_F(RenamePopUpWindowTests, EnterOnTheCancelButtonCancels)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        press(ImGuiKey_Tab);
        press(ImGuiKey_Tab);
        press(ImGuiKey_Enter);
        expectNotRenamed("old.txt");
        expectClosed();
    }

    TEST_F(RenamePopUpWindowTests, KeepingTheNameOnlyCloses)
    {
        createFile("old.txt");
        open("old.txt");
        press(ImGuiKey_Enter);
        expectNotRenamed("old.txt");
        expectClosed();
    }

    // ===================== Errors =====================

    TEST_F(RenamePopUpWindowTests, InvalidNamesAreExplainedAndKeepThePopUpOpen)
    {
        const std::vector<std::pair<std::string, std::string>> cases = {
            { "   ", "Name can't be empty." },
            { std::string(256, 'a'), "Name is too long." },
            { "a?b", "Name contains invalid characters." },
            { "a/b", "Name contains invalid characters." },
            { "name.", "Name can't end with a dot." },
        };
        createFile("old.txt");
        for (const auto& [name, error] : cases)
        {
            SCOPED_TRACE(error);
            open("old.txt");
            type(name);
            press(ImGuiKey_Enter);

            EXPECT_TRUE(_popup->isEnabled());
            EXPECT_NE(shownText().find(error), std::string::npos);
            expectNotRenamed("old.txt");
            press(ImGuiKey_Escape);
            frames(2);
        }
    }

    // The pop-up gets its height when it opens, and the error comes later.
    TEST_F(RenamePopUpWindowTests, AnErrorFitsIntoThePopUp)
    {
        createFile("old.txt");
        open("old.txt");
        type("a?b");
        press(ImGuiKey_Enter);
        frames(3);

        const auto* window = ImGui::FindWindowByName(gCaption);
        ASSERT_NE(window, nullptr);
        EXPECT_FLOAT_EQ(window->ScrollMax.y, 0);
    }

    TEST_F(RenamePopUpWindowTests, AnExistingNameIsRefused)
    {
        createFile("old.txt");
        createFile("taken.txt");
        open("old.txt");
        type("taken.txt");
        press(ImGuiKey_Enter);

        EXPECT_TRUE(_popup->isEnabled());
        EXPECT_NE(shownText().find("already exists"), std::string::npos);
        EXPECT_TRUE(fs::exists(path("old.txt")));
        EXPECT_TRUE(_renames.empty());
    }

    TEST_F(RenamePopUpWindowTests, TheNameCanBeCorrectedAfterAnError)
    {
        createFile("old.txt");
        open("old.txt");
        type("new?");
        press(ImGuiKey_KeypadEnter);
        ASSERT_TRUE(_popup->isEnabled());

        clickFocusedInput();
        press(ImGuiKey_Backspace);
        press(ImGuiKey_KeypadEnter);

        expectRenamedOnce("old.txt", "new");
    }

    TEST_F(RenamePopUpWindowTests, AFailedRenameIsTriedAndLoggedOnce)
    {
        createFile("old.txt");
        open("old.txt");
        type("new.txt");
        fs::remove(path("old.txt"));

        press(ImGuiKey_Enter);

        EXPECT_TRUE(_popup->isEnabled());
        EXPECT_EQ(takeErrorLogs(), 1);
        EXPECT_TRUE(_renames.empty());
    }

    // ===================== Window =====================

    TEST_F(RenamePopUpWindowTests, OpensForTheNextFileWithoutTheOldError)
    {
        createFile("first.txt");
        createFile("second.txt");
        open("first.txt");
        type("a?b");
        press(ImGuiKey_Enter);
        press(ImGuiKey_Escape);
        frames(2);

        open("second.txt");

        const auto text = shownText();
        EXPECT_NE(text.find("second.txt"), std::string::npos) << text;
        EXPECT_EQ(text.find("invalid"), std::string::npos) << text;
    }

    TEST_F(RenamePopUpWindowTests, TheEnterThatOpensItDoesNotCloseIt)
    {
        createFile("old.txt");
        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
        nextFrame();
        _popup->open(gCaption, path("old.txt"), {});
        tick(*_popup);
        frames(3);

        EXPECT_TRUE(_popup->isEnabled());
        EXPECT_TRUE(ImGui::IsPopupOpen(gCaption));
    }

    TEST_F(RenamePopUpWindowTests, ASecondRequestInTheSameFrameIsIgnored)
    {
        createFile("first.txt");
        createFile("second.txt");
        _popup->open(gCaption, path("first.txt"), {});
        _popup->open(gCaption, path("second.txt"), {});
        frames(4);
        type("new.txt");
        press(ImGuiKey_Enter);

        EXPECT_FALSE(fs::exists(path("first.txt")));
        EXPECT_TRUE(fs::exists(path("second.txt")));
        EXPECT_TRUE(fs::exists(path("new.txt")));
    }

    TEST_F(RenamePopUpWindowTests, OpeningItAgainWhileOpenStartsOver)
    {
        createFile("first.txt");
        createFile("second.txt");
        open("first.txt");
        type("a?b");
        press(ImGuiKey_KeypadEnter);
        ASSERT_NE(shownText().find("invalid"), std::string::npos);

        open("second.txt");
        EXPECT_EQ(shownText().find("invalid"), std::string::npos);
        type("new.txt");
        press(ImGuiKey_KeypadEnter);

        EXPECT_TRUE(fs::exists(path("first.txt")));
        EXPECT_FALSE(fs::exists(path("second.txt")));
        EXPECT_TRUE(fs::exists(path("new.txt")));
    }

    // Without this ImGui blocks the windows below for one more frame.
    TEST_F(RenamePopUpWindowTests, ClosesImGuisPopupInTheSameFrame)
    {
        createFile("old.txt");
        for (const auto key : { ImGuiKey_Escape, ImGuiKey_KeypadEnter })
        {
            open("old.txt");
            ASSERT_TRUE(ImGui::IsPopupOpen(gCaption));
            ImGui::GetIO().AddKeyEvent(key, true);
            frames(1);
            EXPECT_FALSE(ImGui::IsPopupOpen(gCaption));
            ImGui::GetIO().AddKeyEvent(key, false);
            frames(2);
        }
    }

    TEST_F(RenamePopUpWindowTests, KeepsItsWidth)
    {
        createFile("old.txt");
        open("old.txt");
        const auto* window = ImGui::FindWindowByName(gCaption);
        ASSERT_NE(window, nullptr);
        EXPECT_FLOAT_EQ(window->Size.x, 400);
    }

    TEST_F(RenamePopUpWindowTests, ClosesWhenImGuiClosesThePopup)
    {
        createFile("old.txt");
        open("old.txt");
        closeEveryPopup();
        frames(1);
        expectNotRenamed("old.txt");
        expectClosed();
    }

    TEST_F(RenamePopUpWindowTests, IsNotRestoredAsOpenOnStart)
    {
        _popup->openWindow();
        frames(1);
        EXPECT_FALSE(_popup->isEnabled());
    }
} // namespace
