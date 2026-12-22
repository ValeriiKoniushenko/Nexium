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
#include "Foundation/Configs.h"
#include "NxRuntime/Runtime.h"

#include "gtest/gtest.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <string_view>

namespace
{
    class TestAssetsManagerWindow : public NX::AssetsManagerWindowEWC
    {
    public:
        using AssetsManagerWindowEWC::AssetsManagerWindowEWC;

        using AssetsManagerWindowEWC::copyFrom;
        using AssetsManagerWindowEWC::createFolderAutoName;
        using AssetsManagerWindowEWC::cutFrom;
        using AssetsManagerWindowEWC::onDraw;
        using AssetsManagerWindowEWC::pasteTo;
        using AssetsManagerWindowEWC::selectPath;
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

    /// The window's saved state is committed with data/, so it must work on every machine.
    class OpenedFolderTests : public AssetsManagerWindowTests
    {
    protected:
        /// Its own name, so the window is not restored from the cache in data/.
        static constexpr const char* name = "OpenedFolderTests";

        /// Saves a window that shows `folder`.
        [[nodiscard]] static nlohmann::json saveWith(const std::filesystem::path& folder)
        {
            TestAssetsManagerWindow window{ Core::StringAtom(name) };
            window.openWindow();
            window.tryOpenPath(folder);
            EXPECT_EQ(window.getOpenedPath(), folder);
            return window.serialize();
        }

        /// The folder shown by a window restored from `saved`.
        [[nodiscard]] static std::filesystem::path restoreFrom(const nlohmann::json& saved)
        {
            TestAssetsManagerWindow window{ Core::StringAtom(name) };
            RResourceStream<RJsonResourceStream> stream(saved);
            window.deserialize(stream);
            return window.getOpenedPath();
        }

        const std::filesystem::path _project = Foundation::Config::Path::projectAbsPath;
    };

    TEST_F(OpenedFolderTests, AFolderOfTheProjectIsRestoredWithoutSavingWhereTheProjectIs)
    {
        const auto folder = _project / "data" / "assets";

        const auto saved = saveWith(folder);

        EXPECT_FALSE(saved.dump().contains(_project.generic_string())) << saved.dump(4);
        EXPECT_EQ(restoreFrom(saved), folder);
    }

    TEST_F(OpenedFolderTests, AFolderOutsideTheProjectIsNotSaved)
    {
        const auto saved = saveWith(_directory);

        EXPECT_FALSE(saved.dump().contains(_directory.filename().generic_string()))
            << saved.dump(4);
        EXPECT_EQ(restoreFrom(saved), _project);
    }

    // A game links the engine's data/ into its own folder.
    TEST_F(OpenedFolderTests, AFolderLinkedIntoTheProjectIsRestored)
    {
        const auto link = _project / "data" / _directory.filename();
        std::filesystem::create_directory_symlink(_directory, link);

        const auto restored = restoreFrom(saveWith(link));
        std::filesystem::remove(link);

        EXPECT_EQ(restored, link);
    }

    TEST_F(OpenedFolderTests, AMissingFolderIsReplacedWithTheProject)
    {
        const auto folder = _project / "data" / _directory.filename();
        std::filesystem::create_directory(folder);
        const auto saved = saveWith(folder);
        std::filesystem::remove(folder);

        EXPECT_EQ(restoreFrom(saved), _project);
    }

    TEST_F(OpenedFolderTests, ANewWindowShowsTheProject)
    {
        TestAssetsManagerWindow window{ Core::StringAtom(name) };
        window.openWindow();

        EXPECT_EQ(window.getOpenedPath(), _project);
    }

    /// The test's directory holds source/file, source/folder/inner and an empty target/.
    class PasteTests : public AssetsManagerWindowTests
    {
    protected:
        using Entries = std::set<std::string>;

        void SetUp() override
        {
            AssetsManagerWindowTests::SetUp();
            _source = _directory / "source";
            _file = _source / "file";
            _folder = _source / "folder";
            _target = _directory / "target";
            std::filesystem::create_directories(_folder);
            std::filesystem::create_directory(_target);
            write(_file, "original");
            write(_folder / "inner", "original");
        }

        static void write(const std::filesystem::path& path, std::string_view content)
        {
            std::ofstream(path) << content;
        }

        [[nodiscard]] static std::string read(const std::filesystem::path& path)
        {
            std::ifstream file(path);
            return { std::istreambuf_iterator<char>(file), {} };
        }

        /// Every file and folder below `path`, relative to it.
        [[nodiscard]] static Entries entriesOf(const std::filesystem::path& path)
        {
            Entries entries;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(path))
            {
                entries.insert(entry.path().lexically_relative(path).generic_string());
            }
            return entries;
        }

        std::filesystem::path _source;
        std::filesystem::path _file;
        std::filesystem::path _folder;
        std::filesystem::path _target;
        const Entries _everything{ "file", "folder", "folder/inner" };
    };

    TEST_F(PasteTests, ACopiedFileKeepsItsName)
    {
        _window.copyFrom(_file);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), Entries{ "file" });
        EXPECT_EQ(entriesOf(_source), _everything);
    }

    TEST_F(PasteTests, ACutFileIsMoved)
    {
        _window.cutFrom(_file);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), Entries{ "file" });
        EXPECT_EQ(entriesOf(_source), (Entries{ "folder", "folder/inner" }));
    }

    TEST_F(PasteTests, AFileWithATakenNameIsPastedIntoTheTargetUnderAnotherName)
    {
        write(_target / "file", "other");

        _window.copyFrom(_file);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), (Entries{ "file", "1_file" }));
        EXPECT_EQ(read(_target / "file"), "other");
        EXPECT_EQ(read(_target / "1_file"), "original");
        EXPECT_EQ(entriesOf(_source), _everything);
    }

    TEST_F(PasteTests, ACutFileWithATakenNameLeavesItsFolder)
    {
        write(_target / "file", "other");

        _window.cutFrom(_file);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), (Entries{ "file", "1_file" }));
        EXPECT_EQ(read(_target / "1_file"), "original");
        EXPECT_EQ(entriesOf(_source), (Entries{ "folder", "folder/inner" }));
    }

    TEST_F(PasteTests, ACopyNextToTheOriginalGetsAnotherName)
    {
        _window.copyFrom(_file);
        _window.pasteTo(_source);

        EXPECT_EQ(entriesOf(_source), (Entries{ "file", "1_file", "folder", "folder/inner" }));
    }

    TEST_F(PasteTests, ACopiedFolderIsPastedAsAFolder)
    {
        _window.copyFrom(_folder);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), (Entries{ "folder", "folder/inner" }));
        EXPECT_EQ(entriesOf(_source), _everything);
    }

    TEST_F(PasteTests, ACutFolderIsMoved)
    {
        _window.cutFrom(_folder);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), (Entries{ "folder", "folder/inner" }));
        EXPECT_EQ(entriesOf(_source), Entries{ "file" });
    }

    TEST_F(PasteTests, AFolderWithATakenNameIsNotMerged)
    {
        std::filesystem::create_directory(_target / "folder");
        write(_target / "folder/inner", "other");

        _window.copyFrom(_folder);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target),
                  (Entries{ "folder", "folder/inner", "1_folder", "1_folder/inner" }));
        EXPECT_EQ(read(_target / "folder/inner"), "other");
    }

    // Copying a folder into itself would copy the copy, and so on until the path is too long.
    TEST_F(PasteTests, AFolderIsNotPastedIntoItself)
    {
        std::filesystem::create_directory(_folder / ".hidden");
        const auto before = entriesOf(_source);

        for (const auto& target : { _folder, _folder / ".hidden" })
        {
            SCOPED_TRACE(target);
            _window.copyFrom(_folder);
            _window.pasteTo(target);
            EXPECT_EQ(entriesOf(_source).size(), before.size());

            _window.cutFrom(_folder);
            _window.pasteTo(target);
            EXPECT_EQ(entriesOf(_source).size(), before.size());
        }
    }

    TEST_F(PasteTests, AFolderCanBePastedNextToItself)
    {
        _window.copyFrom(_folder);
        _window.pasteTo(_source);

        EXPECT_EQ(entriesOf(_source),
                  (Entries{ "file", "folder", "folder/inner", "1_folder", "1_folder/inner" }));
    }

    // A click selects; only Copy and Cut choose what is pasted.
    TEST_F(PasteTests, ClickingAnotherFileAfterCutPastesTheCutOne)
    {
        write(_source / "clicked", "clicked");

        _window.cutFrom(_file);
        _window.selectPath(_source / "clicked", false);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), Entries{ "file" });
        EXPECT_EQ(read(_target / "file"), "original");
        EXPECT_EQ(entriesOf(_source), (Entries{ "clicked", "folder", "folder/inner" }));
    }

    // A right click selects the folder whose menu has "Paste".
    TEST_F(PasteTests, PasteFromTheMenuOfAFolderPastesIntoIt)
    {
        _window.copyFrom(_file);
        _window.selectPath(_target, false);
        _window.pasteTo(_target);

        EXPECT_EQ(entriesOf(_target), Entries{ "file" });
    }

    TEST_F(PasteTests, ASelectedFileIsNotPasted)
    {
        _window.selectPath(_file, false);
        _window.selectPath(_folder, true);
        _window.pasteTo(_target);

        EXPECT_TRUE(entriesOf(_target).empty());
        EXPECT_EQ(entriesOf(_source), _everything);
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
