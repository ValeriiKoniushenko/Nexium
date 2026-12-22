// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/List.h"
#include "Editor/Windows/ModalCreateBlueprint.h"
#include "EditorWindowFixture.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

namespace fs = std::filesystem;

namespace
{
    class TestCreateBlueprint : public NX::ModalCreateBlueprintEWC
    {
    public:
        void typeName(const std::string& text) { type(*_nameField->input, text); }
        void typePath(const std::string& text) { type(*_pathField->input, text); }

        [[nodiscard]] std::string shownError() const
        {
            return _errorOutput->getText().toStdString();
        }

    protected:
        void onOpen() override
        {
            BaseModalPopUp::onOpen(); // the real one asks the editor for the opened folder
            createGui();
            _list->setCurrentIndex(0);
            _typeField->input->setInputtedData(_list->tryGetCurrentDataAsString().toStdString());
        }

    private:
        static void type(NX::Gui::TextInput& input, const std::string& text)
        {
            input.setInputtedData(text);
            input.onInput->trigger(text.c_str());
        }
    };

    class ModalCreateBlueprintTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            NX::GetGlobalComponentFactory().initializeTypeToTagMap();
            _directory = EditorTestUtils::MakeTemporaryDirectory();
            _popup.open("Create a blueprint");
            frames(3);
            _popup.typePath(_directory.string());
        }

        void TearDown() override
        {
            fs::remove_all(_directory);
            EditorWindowTest::TearDown();
        }

        void frames(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                tick(_popup);
            }
        }

        void pressEnter()
        {
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
            frames(1);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
            frames(1);
        }

        [[nodiscard]] std::set<std::string> files() const
        {
            std::set<std::string> names;
            for (const auto& entry : fs::directory_iterator(_directory))
            {
                names.insert(entry.path().filename().string());
            }
            return names;
        }

        void expectRefused()
        {
            pressEnter();
            EXPECT_TRUE(_popup.isEnabled());
            EXPECT_FALSE(_popup.isEnabled() && _popup.shownError().empty());
        }

        TestCreateBlueprint _popup;
        fs::path _directory;
    };

    TEST_F(ModalCreateBlueprintTests, CreatesTheFileAndCloses)
    {
        _popup.typeName("Player");
        EXPECT_EQ(_popup.shownError(), "");

        pressEnter();

        EXPECT_FALSE(_popup.isEnabled());
        EXPECT_EQ(files(), std::set<std::string>{ "Player.nx" });
    }

    // The file system refuses to look for such a name, which is not the same as "not found".
    TEST_F(ModalCreateBlueprintTests, ATooLongNameIsRefused)
    {
        EXPECT_NO_THROW(_popup.typeName(std::string(300, 'a')));
        EXPECT_NE(_popup.shownError(), "");

        EXPECT_NO_THROW(expectRefused());
        EXPECT_TRUE(files().empty());
    }

    TEST_F(ModalCreateBlueprintTests, AFolderThatCannotBeCheckedIsRefused)
    {
        _popup.typeName("Player");
        EXPECT_NO_THROW(_popup.typePath((_directory / std::string(300, 'a')).string()));
        EXPECT_NE(_popup.shownError(), "");

        EXPECT_NO_THROW(expectRefused());
    }

    TEST_F(ModalCreateBlueprintTests, AFileIsNotAFolder)
    {
        std::ofstream(_directory / "file") << "text";
        _popup.typeName("Player");
        _popup.typePath((_directory / "file").string());

        expectRefused();
    }

    TEST_F(ModalCreateBlueprintTests, WarnsAboutAnExistingFileWhateverSpacesAreTyped)
    {
        std::ofstream(_directory / "Player.nx") << "existing";
        for (const char* name : { "Player", " Player", "Player ", "  Player  " })
        {
            SCOPED_TRACE(name);
            _popup.typeName("");
            ASSERT_EQ(_popup.shownError(), "");

            _popup.typeName(name);

            EXPECT_NE(_popup.shownError(), "");
        }
    }

    TEST_F(ModalCreateBlueprintTests, SpacesAroundTheNameAreNotInTheFile)
    {
        _popup.typeName(" Player ");
        pressEnter();

        EXPECT_FALSE(_popup.isEnabled());
        EXPECT_EQ(files(), std::set<std::string>{ "Player.nx" });
    }

    TEST_F(ModalCreateBlueprintTests, ANameOfSpacesIsEmpty)
    {
        _popup.typeName("   ");

        expectRefused();
        EXPECT_TRUE(files().empty());
    }

    TEST_F(ModalCreateBlueprintTests, AFileThatCannotBeWrittenIsReported)
    {
        fs::create_directory(_directory / "Player.nx"); // a folder has the name already
        _popup.typeName("Player");

        EXPECT_NO_THROW(expectRefused());
        EXPECT_EQ(files(), std::set<std::string>{ "Player.nx" });
    }
} // namespace
