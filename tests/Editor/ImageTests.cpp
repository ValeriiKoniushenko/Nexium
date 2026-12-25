// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/Image.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"
#include "ImGuiFrameFixture.h"
#include "NxFundamental/TextureAtlas/TextureAtlas.h"

#include "gtest/gtest.h"

using namespace EditorTestUtils;
using NX::Gui::Image;

namespace
{
    void ExpectNear(glm::vec2 actual, glm::vec2 expected)
    {
        EXPECT_NEAR(actual.x, expected.x, 1.e-3f);
        EXPECT_NEAR(actual.y, expected.y, 1.e-3f);
    }

    class ImageTests : public ImGuiFrameTest
    {
    protected:
        void SetUp() override
        {
            ImGuiFrameTest::SetUp();
            image.initialize();
            image.setSize({ 60.f, 40.f });
        }

        std::vector<DrawnImage> draw()
        {
            nextFrame();
            image.tick(0.f);
            return GetDrawnImages(FakeAtlasTexture::id);
        }

        static void pack(NX::TextureAtlas& atlas, std::initializer_list<std::string_view> names)
        {
            const auto folder = MakeTemporaryDirectory();
            WriteImages(folder, names);
            atlas.generateTextureAtlas(folder);
            std::filesystem::remove_all(folder);
        }

        Image image;
        FakeAtlasTexture _texture;
    };

    TEST_F(ImageTests, WithoutATextureItOnlyTakesItsPlace)
    {
        EXPECT_FALSE(image.hasTexture());
        EXPECT_TRUE(draw().empty());
        ExpectNear(ImGui::GetItemRectSize(), { 60.f, 40.f });
    }

    TEST_F(ImageTests, TheTextureIsDrawnUntilItIsReset)
    {
        image.setTexture(FakeAtlasTexture::id, { 0.25f, 0.5f }, { 0.75f, 1.f });
        const auto drawn = draw();
        ASSERT_EQ(drawn.size(), 1U);
        ExpectNear(drawn.front().size, { 60.f, 40.f });
        ExpectNear(drawn.front().uvTopLeft, { 0.25f, 0.5f });
        ExpectNear(drawn.front().uvBottomRight, { 0.75f, 1.f });

        image.resetTexture();
        EXPECT_TRUE(draw().empty());
    }

    // An atlas is stored bottom-up, as Rectangle draws it, while ImGui draws top-down.
    TEST_F(ImageTests, AnAtlasTextureIsDrawnTheRightWayUp)
    {
        NX::TextureAtlas atlas;
        pack(atlas, { "a.png", "b.png", "c.png" });
        const auto* region = atlas.findRect("b.png"_atom);
        ASSERT_NE(region, nullptr);
        const glm::vec2 start = region->getLeftTop();
        const glm::vec2 end = region->getRightBottom();

        image.setAtlasTexture(atlas, "b.png"_atom);
        const auto drawn = draw();
        ASSERT_EQ(drawn.size(), 1U);
        ExpectNear(drawn.front().uvTopLeft, { start.x, end.y });
        ExpectNear(drawn.front().uvBottomRight, { end.x, start.y });
    }

    // Sprite sheet animations show their frames this way.
    TEST_F(ImageTests, APartOfAnAtlasTextureCanBeShown)
    {
        NX::TextureAtlas atlas;
        pack(atlas, { "a.png", "b.png", "c.png" });
        const auto* region = atlas.findRect("b.png"_atom);
        ASSERT_NE(region, nullptr);
        const glm::vec2 start = region->getLeftTop();
        const glm::vec2 size = region->getRightBottom() - region->getLeftTop();

        image.setAtlasTexture(atlas, "b.png"_atom, { 0.5f, 0.f }, { 0.5f, 0.25f });
        const auto drawn = draw();
        ASSERT_EQ(drawn.size(), 1U);
        ExpectNear(drawn.front().uvTopLeft, start + size * glm::vec2(0.5f, 0.25f));
        ExpectNear(drawn.front().uvBottomRight, start + size * glm::vec2(1.f, 0.f));
    }

    TEST_F(ImageTests, AnUnknownAtlasTextureShowsTheWholeAtlas)
    {
        NX::TextureAtlas atlas;
        pack(atlas, { "a.png", "b.png" });

        image.setAtlasTexture(atlas, "missing.png"_atom);
        const auto drawn = draw();
        ASSERT_EQ(drawn.size(), 1U);
        ExpectNear(drawn.front().uvTopLeft, { 0.f, 1.f });
        ExpectNear(drawn.front().uvBottomRight, { 1.f, 0.f });
    }

    TEST_F(ImageTests, AnAtlasWithoutImagesHasNothingToShow)
    {
        const NX::TextureAtlas atlas;
        image.setTexture(FakeAtlasTexture::id);
        image.setAtlasTexture(atlas, "a.png"_atom);
        EXPECT_FALSE(image.hasTexture());
        EXPECT_TRUE(draw().empty());
    }

    TEST_F(ImageTests, TheFittedSizeKeepsTheProportions)
    {
        ExpectNear(Image::FitSize({ 200.f, 100.f }, { 1.f, 1.f }), { 100.f, 100.f });
        ExpectNear(Image::FitSize({ 200.f, 100.f }, { 400.f, 100.f }), { 200.f, 50.f });
        ExpectNear(Image::FitSize({ 200.f, 100.f }, { 1.f, 4.f }), { 25.f, 100.f });

        // Neither an object scaled to nothing nor a closed window has a size to fit.
        ExpectNear(Image::FitSize({ 200.f, 100.f }, { 0.f, 1.f }), { 0.f, 0.f });
        ExpectNear(Image::FitSize({ -5.f, 100.f }, { 1.f, 1.f }), { 0.f, 0.f });
    }
} // namespace
