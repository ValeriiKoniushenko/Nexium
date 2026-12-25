// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/ImageViewer.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"

#include "gtest/gtest.h"

using namespace EditorTestUtils;

namespace
{
    /// Two images: small.png (100x50) and big.png (4000x1000).
    class ImageViewerTests : public EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            WriteImage(_folder / "small.png", 100, 50);
            WriteImage(_folder / "big.png", 4000, 1000);
            // Its own name, so the window is not restored from the cache in data/.
            _window = new NX::ImageViewerEWC("ImageViewerTests"_atom);
        }

        void TearDown() override
        {
            _window.reset();
            EditorWindowTest::TearDown();
            std::filesystem::remove_all(_folder);
        }

        /// Opens the image the way the assets explorer does.
        void open(const std::string& name)
        {
            _window->openWindow(Core::StringAtom::Intern((_folder / name).generic_string()));
        }

        [[nodiscard]] bool isTitleOf(const std::string& name) const
        {
            return _window->getWindowTitle().toStdString().contains(
                (_folder / name).generic_string());
        }

        std::vector<DrawnImage> draw()
        {
            nextFrame();
            ImGui::SetNextWindowPos(glm::vec2(0));
            ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
            tick(*_window);
            return GetDrawnImages(FakeAtlasTexture::id);
        }

        FakeAtlasTexture _gl;
        std::filesystem::path _folder = MakeTemporaryDirectory();
        Core::IntrusivePtr<NX::ImageViewerEWC> _window;
    };

    TEST_F(ImageViewerTests, WithoutAnImageNothingIsShown)
    {
        _window->openWindow();
        EXPECT_TRUE(draw().empty());
        EXPECT_EQ(_window->getWindowTitle(), "ImageViewerTests"_atom);
    }

    TEST_F(ImageViewerTests, OpeningAnImageShowsItAndItsPath)
    {
        open("small.png");
        EXPECT_TRUE(isTitleOf("small.png"));

        const auto images = draw();
        ASSERT_EQ(images.size(), 1U);
        EXPECT_NEAR(images.front().size.x, 100.f, 0.1f);
        EXPECT_NEAR(images.front().size.y, 50.f, 0.1f);
    }

    TEST_F(ImageViewerTests, ABigImageIsMadeSmallerToFit)
    {
        open("big.png");
        const auto images = draw();
        ASSERT_EQ(images.size(), 1U);
        EXPECT_LE(images.front().size.x, ImGui::GetIO().DisplaySize.x);
        EXPECT_GT(images.front().size.x, ImGui::GetIO().DisplaySize.x * 0.9f);
        EXPECT_NEAR(images.front().size.x, images.front().size.y * 4.f, 0.1f);
    }

    TEST_F(ImageViewerTests, OpeningAnotherImageReplacesTheFirst)
    {
        open("big.png");
        draw();
        open("small.png");
        EXPECT_TRUE(isTitleOf("small.png"));
        EXPECT_FALSE(isTitleOf("big.png"));

        const auto images = draw();
        ASSERT_EQ(images.size(), 1U);
        EXPECT_NEAR(images.front().size.x, 100.f, 0.1f);
    }

    TEST_F(ImageViewerTests, AMissingImageKeepsTheShownOne)
    {
        open("missing.png");
        EXPECT_TRUE(draw().empty());

        open("small.png");
        open("missing.png");
        EXPECT_TRUE(isTitleOf("small.png"));
        EXPECT_EQ(draw().size(), 1U);
    }

    TEST_F(ImageViewerTests, AReopenedWindowIsEmpty)
    {
        open("small.png");
        draw();
        _window->closeWindow();
        _window->openWindow();
        EXPECT_TRUE(draw().empty());
    }

    TEST_F(ImageViewerTests, AReopenedWindowDoesNotShowTheOldPath)
    {
        open("small.png");
        draw();
        _window->closeWindow();
        _window->openWindow();
        draw();
        EXPECT_FALSE(isTitleOf("small.png"));
    }
} // namespace
