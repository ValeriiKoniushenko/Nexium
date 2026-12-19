// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/List.h"
#include "Editor/Windows/ModalAssetsSearchPopUp.h"
#include "Editor/Windows/ModalCreateBlueprint.h"
#include "Editor/Windows/ModalECSSearchPopUp.h"
#include "Editor/Windows/ModalPopUp.h"
#include "Editor/Windows/Scenes/SceneTabs/SceneDeleteConfirmation.h"
#include "EditorWindowFixture.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    /// A pop-up that reports where its buttons and its first input are.
    template<class PopUpT>
    class Located : public PopUpT
    {
    public:
        using Bounds = NX::Gui::Widget::Bounds;

        Bounds ok;
        Bounds cancel;
        std::optional<Bounds> input;

    protected:
        [[nodiscard]] virtual const NX::Gui::Widget* firstInput() const { return nullptr; }

        void onDraw() override
        {
            PopUpT::onDraw();
            ok = this->_okButton->getGlobalBounds();
            cancel = this->_cancelButton->getGlobalBounds();
            if (const auto* widget = firstInput())
            {
                input = widget->getGlobalBounds();
            }
        }
    };

    // Each driver opens a pop-up that is ready to be confirmed, and counts the confirmations.

    class DeleteDialog : public Located<NX::ModalPopUp>
    {
    public:
        void start(const fs::path&)
        {
            open("Delete the file?", [this](bool isOk) { answers.push_back(isOk); });
        }

        [[nodiscard]] long confirmations() const { return std::ranges::count(answers, true); }

        std::vector<bool> answers;
    };

    class AddComponent : public Located<NX::ModalECSSearchPopUpEWC>
    {
    public:
        void start(const fs::path&)
        {
            NX::GetGlobalComponentFactory().initializeTypeToTagMap();
            open("Add a component", [this](const NX::BaseComponent::Ptr&) { ++_added; });
            _nameInput->input->setInputtedData("name");
            _list->setCurrentIndex(0);
        }

        [[nodiscard]] long confirmations() const { return _added; }

    protected:
        [[nodiscard]] const NX::Gui::Widget* firstInput() const override
        {
            return _nameInput->input;
        }

    private:
        long _added = 0;
    };

    class AddObject : public Located<NX::ModalAssetsSearchPopUpEWC>
    {
    public:
        void start(const fs::path&)
        {
            open("Add an object");
            _nameField->input->setInputtedData("name");
            std::ignore = confirmations();
        }

        /// There are no assets in the test, so every confirmation logs that its asset is missing.
        [[nodiscard]] long confirmations() const
        {
            return EditorTestUtils::TakeLogs("Impossible to create a scene object");
        }

    protected:
        [[nodiscard]] const NX::Gui::Widget* firstInput() const override
        {
            return _nameField->input;
        }
    };

    /// Would replace an existing blueprint.
    class CreateBlueprint : public Located<NX::ModalCreateBlueprintEWC>
    {
    public:
        void start(const fs::path& directory)
        {
            NX::GetGlobalComponentFactory().initializeTypeToTagMap();
            _file = directory / "name.nx";
            std::ofstream(_file) << original;
            open("Create a blueprint");
            _nameField->input->setInputtedData("name");
            _list->setCurrentIndex(0);
            _typeField->input->setInputtedData(_list->tryGetCurrentDataAsString().toStdString());
            _pathField->input->setInputtedData(directory.string());
        }

        [[nodiscard]] long confirmations() const
        {
            std::ifstream file(_file);
            const std::string content{ std::istreambuf_iterator<char>(file), {} };
            return content == original ? 0 : 1;
        }

    protected:
        void onOpen() override
        {
            BaseModalPopUp::onOpen(); // the real one asks the editor for the opened folder
            createGui();
        }

        [[nodiscard]] const NX::Gui::Widget* firstInput() const override
        {
            return _nameField->input;
        }

    private:
        static constexpr const char* original = "an existing blueprint";
        fs::path _file;
    };

    class PopUpTest : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // as in the editor
        }

        static void frames(NX::BaseEWC& popup, int count)
        {
            for (int i = 0; i < count; ++i)
            {
                nextFrame();
                tick(popup);
            }
        }

        static void press(NX::BaseEWC& popup, ImGuiKey key)
        {
            ImGui::GetIO().AddKeyEvent(key, true);
            frames(popup, 1);
            ImGui::GetIO().AddKeyEvent(key, false);
            frames(popup, 1);
        }
    };

    template<class PopUpT>
    class PopUpKeyboardTests : public PopUpTest
    {
    protected:
        using Bounds = NX::Gui::Widget::Bounds;

        void SetUp() override
        {
            PopUpTest::SetUp();
            _directory = EditorTestUtils::MakeTemporaryDirectory();
            _popup = std::make_unique<PopUpT>();
            _popup->start(_directory);
            frames(*_popup, 4);
            if (_popup->input)
            {
                click(*_popup->input);
            }
        }

        void TearDown() override
        {
            _popup.reset();
            fs::remove_all(_directory);
            PopUpTest::TearDown();
        }

        void press(ImGuiKey key) { PopUpTest::press(*_popup, key); }

        void click(const Bounds& bounds)
        {
            const auto center = (bounds.topLeft + bounds.bottomRight) / 2.f;
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(center.x, center.y);
            frames(*_popup, 1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frames(*_popup, 1);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frames(*_popup, 1);
        }

        /// Moves the keyboard focus with Tab until it is on the button.
        void focus(const Bounds& button)
        {
            for (int i = 0; i < 12; ++i)
            {
                press(ImGuiKey_Tab);
                auto* window = ImGui::GetCurrentContext()->NavWindow;
                ASSERT_NE(window, nullptr);
                const auto rect
                    = ImGui::WindowRectRelToAbs(window, window->NavRectRel[ImGuiNavLayer_Main]);
                if (Bounds(button).isIntersects(rect.GetCenter()))
                {
                    return;
                }
            }
            FAIL() << "Tab does not reach the button";
        }

        void expect(long confirmations)
        {
            EXPECT_EQ(_popup->confirmations(), confirmations);
            EXPECT_FALSE(_popup->isEnabled());
        }

        std::unique_ptr<PopUpT> _popup;
        fs::path _directory;
    };

    using PopUps = ::testing::Types<DeleteDialog, AddComponent, AddObject, CreateBlueprint>;
    TYPED_TEST_SUITE(PopUpKeyboardTests, PopUps);

    TYPED_TEST(PopUpKeyboardTests, EnterConfirmsOnce)
    {
        this->press(ImGuiKey_Enter);
        this->expect(1);
    }

    TYPED_TEST(PopUpKeyboardTests, KeypadEnterConfirmsOnce)
    {
        this->press(ImGuiKey_KeypadEnter);
        this->expect(1);
    }

    TYPED_TEST(PopUpKeyboardTests, EscapeCancels)
    {
        this->press(ImGuiKey_Escape);
        this->expect(0);
    }

    // Enter presses the focused button too, so the pop-up must not answer a second time.
    TYPED_TEST(PopUpKeyboardTests, EnterOnTheOkButtonConfirmsOnce)
    {
        ASSERT_NO_FATAL_FAILURE(this->focus(this->_popup->ok));
        this->press(ImGuiKey_Enter);
        this->expect(1);
    }

    TYPED_TEST(PopUpKeyboardTests, EnterOnTheCancelButtonCancels)
    {
        ASSERT_NO_FATAL_FAILURE(this->focus(this->_popup->cancel));
        this->press(ImGuiKey_Enter);
        this->expect(0);
    }

    TYPED_TEST(PopUpKeyboardTests, SpaceOnTheCancelButtonCancels)
    {
        ASSERT_NO_FATAL_FAILURE(this->focus(this->_popup->cancel));
        this->press(ImGuiKey_Space);
        this->expect(0);
    }

    // A menu item chosen with Enter opens the pop-up in the same frame, when its window ticks
    // later.
    TYPED_TEST(PopUpKeyboardTests, TheEnterThatOpensThePopUpDoesNotConfirmIt)
    {
        this->press(ImGuiKey_Escape);
        this->frames(*this->_popup, 2);
        const long before = this->_popup->confirmations();

        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
        this->nextFrame();
        this->_popup->start(this->_directory);
        this->tick(*this->_popup);
        this->frames(*this->_popup, 3);
        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
        this->frames(*this->_popup, 2);

        EXPECT_EQ(this->_popup->confirmations(), before);
        EXPECT_TRUE(this->_popup->isEnabled());
    }

    // ===================== The place of the buttons =====================

    /// The pop-ups whose list takes all the height that is left.
    template<class PopUpT>
    class SearchPopUpLayoutTests : public PopUpKeyboardTests<PopUpT>
    {
    };

    using SearchPopUps = ::testing::Types<AddComponent, AddObject, CreateBlueprint>;
    TYPED_TEST_SUITE(SearchPopUpLayoutTests, SearchPopUps);

    TYPED_TEST(SearchPopUpLayoutTests, TheButtonsAreAtTheBottomWithoutAScrollbar)
    {
        const auto* window = ImGui::GetCurrentContext()->OpenPopupStack.back().Window;

        EXPECT_EQ(window->ScrollMax.y, 0.f);
        // VerticalLayout counts a bit more height than its separators and spacers take.
        const float tolerance = ImGui::GetStyle().ItemSpacing.y + 1.f;
        const float bottom = window->ContentRegionRect.Max.y;
        EXPECT_NEAR(this->_popup->ok.bottomRight.y, bottom, tolerance);
        EXPECT_NEAR(this->_popup->cancel.bottomRight.y, bottom, tolerance);
    }

    // ===================== The delete dialogs =====================

    using DeleteDialogTests = PopUpKeyboardTests<DeleteDialog>;

    TEST_F(DeleteDialogTests, EnterOnTheCancelButtonAnswersNoOnce)
    {
        ASSERT_NO_FATAL_FAILURE(focus(_popup->cancel));
        press(ImGuiKey_Enter);
        EXPECT_EQ(_popup->answers, std::vector<bool>{ false });
    }

    TEST_F(DeleteDialogTests, EnterOnTheOkButtonAnswersYesOnce)
    {
        ASSERT_NO_FATAL_FAILURE(focus(_popup->ok));
        press(ImGuiKey_Enter);
        EXPECT_EQ(_popup->answers, std::vector<bool>{ true });
    }

    TEST_F(DeleteDialogTests, EscapeOnTheOkButtonAnswersNoOnce)
    {
        ASSERT_NO_FATAL_FAILURE(focus(_popup->ok));
        press(ImGuiKey_Escape);
        EXPECT_EQ(_popup->answers, std::vector<bool>{ false });
    }

    TEST_F(DeleteDialogTests, ASeparatorIsBetweenTheTextAndTheButtons)
    {
        nextFrame();
        ImGui::LogToBuffer();
        tick(*_popup);
        const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();

        const auto separator = text.find("---");
        ASSERT_NE(separator, std::string::npos) << text;
        EXPECT_LT(text.find("Delete the file?"), separator) << text;
        EXPECT_GT(text.find("[ OK ] [ Cancel ]"), separator) << text;

        // One line of text, a gap, the separator, and a gap, with ImGui's spacing between them.
        const auto* window = ImGui::GetCurrentContext()->OpenPopupStack.back().Window;
        EXPECT_FLOAT_EQ(_popup->ok.topLeft.y, window->ContentRegionRect.Min.y
                                                  + ImGui::GetTextLineHeight()
                                                  + 4.f * ImGui::GetStyle().ItemSpacing.y);
    }

    // The same with a real ImGui menu, the way the asset explorer opens the dialog.
    class DeleteFromMenuTests : public PopUpTest
    {
    };

    TEST_F(DeleteFromMenuTests, ChoosingDeleteWithEnterAsksFirst)
    {
        DeleteDialog dialog;
        dialog.closeWindow();
        bool isMenuRequested = true;
        int chosen = 0;
        const auto frame = [&]
        {
            nextFrame();
            ImGui::Begin("Assets");
            if (isMenuRequested)
            {
                ImGui::OpenPopup("menu");
                isMenuRequested = false;
            }
            if (ImGui::BeginPopup("menu"))
            {
                ImGui::MenuItem("Open");
                if (ImGui::MenuItem("Delete"))
                {
                    ++chosen;
                    dialog.start({});
                }
                ImGui::EndPopup();
            }
            ImGui::End();
            tick(dialog);
        };
        const auto pressKey = [&](ImGuiKey key)
        {
            ImGui::GetIO().AddKeyEvent(key, true);
            frame();
            ImGui::GetIO().AddKeyEvent(key, false);
            frame();
        };
        for (int i = 0; i < 4; ++i)
        {
            frame();
        }

        for (int i = 0; i < 3 && chosen == 0; ++i)
        {
            pressKey(ImGuiKey_DownArrow);
            const auto& g = *ImGui::GetCurrentContext();
            if (g.NavId == ImGui::GetCurrentContext()->NavWindow->GetID("Delete"))
            {
                pressKey(ImGuiKey_Enter);
            }
        }

        ASSERT_EQ(chosen, 1);
        EXPECT_TRUE(dialog.answers.empty());
        EXPECT_TRUE(dialog.isEnabled());
        pressKey(ImGuiKey_Enter);
        EXPECT_EQ(dialog.answers, std::vector<bool>{ true });
    }

    class SceneDeleteDialogTests : public PopUpTest
    {
    protected:
        /// Presses Enter on the button that `tabs` presses of Tab lead to.
        /// @return whether the scene is still there.
        bool isSceneKeptAfterEnter(int tabs)
        {
            auto& scenes = gGameInstance->scenes;
            scenes.createNewScene(); // the last scene can't be deleted
            const Core::IntrusivePtr<NX::Scene> scene = &scenes.createNewScene();
            NX::SceneDeleteConfirmation dialog;
            dialog.open(scene.get());
            frames(dialog, 4);
            for (int i = 0; i < tabs; ++i)
            {
                press(dialog, ImGuiKey_Tab);
            }
            press(dialog, ImGuiKey_Enter);
            EXPECT_FALSE(dialog.isEnabled());
            return scenes.hasScene(scene.get());
        }
    };

    TEST_F(SceneDeleteDialogTests, EnterOnTheDeleteButtonDeletes)
    {
        EXPECT_FALSE(isSceneKeptAfterEnter(1));
    }

    TEST_F(SceneDeleteDialogTests, EnterOnTheCancelButtonKeepsTheScene)
    {
        EXPECT_TRUE(isSceneKeptAfterEnter(2));
    }

    TEST_F(SceneDeleteDialogTests, TheButtonsAreBelowBothLines)
    {
        auto& scene = gGameInstance->scenes.createNewScene();
        NX::SceneDeleteConfirmation dialog;
        dialog.open(&scene);
        frames(dialog, 4);
        press(dialog, ImGuiKey_Tab);

        auto* window = ImGui::GetCurrentContext()->NavWindow;
        ASSERT_NE(window, nullptr);
        const auto button
            = ImGui::WindowRectRelToAbs(window, window->NavRectRel[ImGuiNavLayer_Main]);
        const auto content = window->ContentRegionRect;
        const auto spacing = ImGui::GetStyle().ItemSpacing;

        // Two lines of text, the gaps of 8 and 12 pixels, and ImGui's spacing between all of them.
        EXPECT_FLOAT_EQ(button.Min.y - content.Min.y,
                        2.f * ImGui::GetTextLineHeight() + 20.f + 6.f * spacing.y);
        // Both buttons are centered in 360 pixels.
        EXPECT_FLOAT_EQ(button.Min.x - content.Min.x, (360.f - 2.f * 110.f - spacing.x) / 2.f);
    }
} // namespace
