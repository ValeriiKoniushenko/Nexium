// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/Windows/Editors/NxTextureEditor.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"

#include "gtest/gtest.h"
#include <fstream>

namespace
{
    /// A texture without a file or a GL name behind it.
    class FakeTexture : public NX::TextureAsset
    {
    public:
        FakeTexture()
            : TextureAsset("fake"_atom)
        {
        }

    protected:
        void onLoadRequest() override {}
        void onUnloadRequest() override {}
    };

    class TestTextureEditor : public NX::NxTextureEditorEWC
    {
    public:
        using NxTextureEditorEWC::_absolutePathToImage;
        using NxTextureEditorEWC::_imageChannelType;
        using NxTextureEditorEWC::_imageSize;
        using NxTextureEditorEWC::_isFlipVertical;
        using NxTextureEditorEWC::_logicalPathToImage;
        using NxTextureEditorEWC::_targetAsset;
        using NxTextureEditorEWC::NxTextureEditorEWC;

        bool closeWhileDrawing = false;

    protected:
        void onDrawPreview() override
        {
            NxTextureEditorEWC::onDrawPreview();
            if (closeWhileDrawing)
            {
                closeWindow();
            }
        }
    };

    /// ImGui only records the GL name of an image and binds it when the whole frame is rendered.
    class NxTextureEditorTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            // Its own name, so the window is not restored from the cache in data/.
            _window = new TestTextureEditor("NxTextureEditorTests"_atom);
            _window->openWindow();
            _window->_targetAsset = _texture;
        }

        void TearDown() override
        {
            _window.reset();
            EditorWindowTest::TearDown();
        }

        void drawWindow()
        {
            ImGui::SetNextWindowSize(glm::vec2(700, 400));
            tick(*_window);
        }

        // The first reference is the one that AssetsManager holds: it doesn't load the texture.
        NX::NXTexture _texture{ new FakeTexture };
        Core::IntrusivePtr<TestTextureEditor> _window;
    };

    TEST_F(NxTextureEditorTests, ClosingKeepsTheDrawnTextureLoadedUntilTheFrameIsRendered)
    {
        _window->closeWhileDrawing = true;
        drawWindow();

        ASSERT_FALSE(_window->_targetAsset.isValid());
        EXPECT_TRUE(_texture->isLoaded());

        NX::GetAssetsManager()->releaseRenderedTextures();
        EXPECT_FALSE(_texture->isLoaded());
    }

    TEST_F(NxTextureEditorTests, OpeningAnotherTextureKeepsTheDrawnOneLoadedUntilTheFrameIsRendered)
    {
        drawWindow();
        _window->_targetAsset = NX::NXTexture(new FakeTexture);
        EXPECT_TRUE(_texture->isLoaded());

        NX::GetAssetsManager()->releaseRenderedTextures();
        EXPECT_FALSE(_texture->isLoaded());
    }

    /// Two texture assets with real files: Wide.nxtex (300x200) and Tall.nxtex (40x80, flipped).
    class NxTextureEditorFieldsTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            writeTexture("Wide", 300, 200, false);
            writeTexture("Tall", 40, 80, true);
            NX::GetAssetsManager()->registerNewAssetPath(_folder);
            NX::GetAssetsManager()->initScanFileSystem();
            _window = new TestTextureEditor("NxTextureEditorTests"_atom);
        }

        void TearDown() override
        {
            _window.reset();
            EditorWindowTest::TearDown();
            std::filesystem::remove_all(_folder);
        }

        void writeTexture(const std::string& name, int width, int height, bool isFlipped) const
        {
            EditorTestUtils::WriteImage(_folder / (name + ".png"), width, height);
            nlohmann::json json;
            json["assetData"]["_path"] = logicalPath(name).generic_string();
            json["assetData"]["_isFlipVertically"] = isFlipped;
            std::ofstream(_folder / (name + ".nxtex")) << json.dump(4);
        }

        /// The path of the image from the project folder.
        [[nodiscard]] std::filesystem::path logicalPath(const std::string& name) const
        {
            return (_folder / (name + ".png"))
                .lexically_relative(Foundation::Config::Path::projectAbsPath.lexically_normal());
        }

        /// Opens the asset the way the assets explorer does.
        void open(const std::string& name)
        {
            _window->openWindow(
                Core::StringAtom::Intern((_folder / (name + ".nxtex")).generic_string()));
        }

        std::vector<EditorTestUtils::DrawnImage> draw()
        {
            nextFrame();
            ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
            tick(*_window);
            return EditorTestUtils::GetDrawnImages(EditorTestUtils::FakeAtlasTexture::id);
        }

        void expectFields(const std::string& name, glm::ivec2 size, bool isFlipped) const
        {
            EXPECT_EQ(_window->_imageSize->input->getInputtedData(), size);
            EXPECT_EQ(_window->_imageChannelType->input->getInputtedData(), "RGB");
            EXPECT_EQ(_window->_logicalPathToImage->input->getInputtedData(),
                      logicalPath(name).generic_string());
            EXPECT_TRUE(
                std::filesystem::equivalent(_window->_absolutePathToImage->input->getInputtedData(),
                                            _folder / (name + ".png")));
            EXPECT_EQ(_window->_isFlipVertical->input->getValue(), isFlipped);
        }

        EditorTestUtils::FakeAtlasTexture _gl;
        std::filesystem::path _folder = EditorTestUtils::MakeTemporaryDirectory();
        Core::IntrusivePtr<TestTextureEditor> _window;
    };

    TEST_F(NxTextureEditorFieldsTests, TheFieldsAreEmptyUntilATextureIsOpened)
    {
        _window->openWindow();
        EXPECT_TRUE(draw().empty());
        EXPECT_EQ(_window->_imageSize->input->getInputtedData(), glm::ivec2(0));
        EXPECT_TRUE(_window->_imageChannelType->input->getInputtedData().empty());
        EXPECT_TRUE(_window->_logicalPathToImage->input->getInputtedData().empty());
        EXPECT_TRUE(_window->_absolutePathToImage->input->getInputtedData().empty());
        EXPECT_FALSE(_window->_isFlipVertical->input->getValue());
    }

    TEST_F(NxTextureEditorFieldsTests, OpeningATextureFillsTheFieldsAndThePreview)
    {
        open("Wide");
        expectFields("Wide", { 300, 200 }, false);

        const auto images = draw();
        ASSERT_EQ(images.size(), 1U);
        EXPECT_NEAR(images.front().size.x * 200.f, images.front().size.y * 300.f, 1.f);
        expectFields("Wide", { 300, 200 }, false); // drawing doesn't change them
        EXPECT_FALSE(_window->isDirty());
    }

    TEST_F(NxTextureEditorFieldsTests, OpeningAnotherTextureReplacesTheFields)
    {
        open("Wide");
        draw();
        open("Tall");
        draw();
        expectFields("Tall", { 40, 80 }, true);
    }

    TEST_F(NxTextureEditorFieldsTests, ReopeningTheWindowFillsTheFieldsAgain)
    {
        open("Wide");
        draw();
        _window->closeWindow();
        open("Tall");
        draw();
        expectFields("Tall", { 40, 80 }, true);
    }

    TEST_F(NxTextureEditorFieldsTests, TheFlipIsSavedInTheAsset)
    {
        open("Wide");
        draw();
        _window->_isFlipVertical->input->setValue(true);
        _window->_isFlipVertical->input->onChange->trigger(true);
        EXPECT_TRUE(_window->isDirty());
        _window->save();
        EXPECT_FALSE(_window->isDirty());

        std::ifstream file(_folder / "Wide.nxtex");
        const auto json = nlohmann::json::parse(file);
        EXPECT_TRUE(json["assetData"]["_isFlipVertically"].get<bool>());
        EXPECT_EQ(json["assetData"]["_path"], logicalPath("Wide").generic_string());
    }

    TEST_F(NxTextureEditorFieldsTests, DiscardingRestoresTheFlip)
    {
        open("Tall");
        draw();
        _window->_isFlipVertical->input->setValue(false);
        _window->_isFlipVertical->input->onChange->trigger(false);
        _window->discardChanges();
        EXPECT_FALSE(_window->isDirty());
        expectFields("Tall", { 40, 80 }, true);
    }

    // The image of a flipped texture is already loaded flipped, so the preview turns it over only
    // when the checkbox differs from that.
    TEST_F(NxTextureEditorFieldsTests, ThePreviewShowsTheFlip)
    {
        const auto isTurnedOver = [this](const std::string& what)
        {
            SCOPED_TRACE(what);
            const auto images = draw();
            EXPECT_EQ(images.size(), 1U);
            if (images.empty())
            {
                return false;
            }
            EXPECT_EQ(images.front().uvTopLeft.x, 0.f); // never mirrored
            EXPECT_EQ(images.front().uvBottomRight.x, 1.f);
            return images.front().uvTopLeft.y > images.front().uvBottomRight.y;
        };

        open("Wide");
        EXPECT_FALSE(isTurnedOver("not flipped"));
        _window->_isFlipVertical->input->setValue(true);
        EXPECT_TRUE(isTurnedOver("flipped by the checkbox"));
        _window->save();
        EXPECT_TRUE(isTurnedOver("saved, but not loaded again"));

        _window->closeWindow();
        NX::GetAssetsManager()->releaseRenderedTextures();
        open("Wide");
        EXPECT_TRUE(_window->_isFlipVertical->input->getValue());
        EXPECT_FALSE(isTurnedOver("loaded flipped"));
        _window->_isFlipVertical->input->setValue(false);
        EXPECT_TRUE(isTurnedOver("the flip is removed by the checkbox"));
    }
} // namespace
