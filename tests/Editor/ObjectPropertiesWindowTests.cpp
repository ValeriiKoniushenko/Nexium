// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorPropertyCustomizations.h"
#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/EnumInputs.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/PropertyGrid.h"
#include "Editor/Windows/ObjectPropertiesWindow.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

#include "gtest/gtest.h"
#include <string>
#include <utility>

namespace
{
    constexpr GLuint gVaoId = 1111;
    constexpr GLuint gVboId = 2222;
    constexpr GLuint gEboId = 3333;
    constexpr GLuint gTextureId = 4444;

    void APIENTRY fakeGenVertexArrays(GLsizei /*count*/, GLuint* ids)
    {
        *ids = gVaoId;
    }

    /// generate() asks for the vertex buffer first.
    GLuint nextBufferId = gVboId;
    void APIENTRY fakeGenBuffers(GLsizei /*count*/, GLuint* ids)
    {
        *ids = std::exchange(nextBufferId, gEboId);
    }

    void APIENTRY fakeGenTextures(GLsizei /*count*/, GLuint* ids)
    {
        *ids = gTextureId;
    }

    void APIENTRY fakeDelete(GLsizei /*count*/, const GLuint* /*ids*/)
    {
    }

    class TestObjectPropertiesWindow : public NX::ObjectPropertiesWindowEWC
    {
    public:
        using ObjectPropertiesWindowEWC::createGui;
        using ObjectPropertiesWindowEWC::onClose;
        using ObjectPropertiesWindowEWC::onDraw;
    };

    /// Replaces the OpenGL functions that create and delete objects, so no GL context is needed.
    class ObjectPropertiesWindowTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            nextBufferId = gVboId;
            _genVertexArrays = std::exchange(glad_glGenVertexArrays, &fakeGenVertexArrays);
            _genBuffers = std::exchange(glad_glGenBuffers, &fakeGenBuffers);
            _genTextures = std::exchange(glad_glGenTextures, &fakeGenTextures);
            _deleteVertexArrays = std::exchange(glad_glDeleteVertexArrays, &fakeDelete);
            _deleteBuffers = std::exchange(glad_glDeleteBuffers, &fakeDelete);
            _deleteTextures = std::exchange(glad_glDeleteTextures, &fakeDelete);
        }

        void TearDown() override
        {
            glad_glGenVertexArrays = _genVertexArrays;
            glad_glGenBuffers = _genBuffers;
            glad_glGenTextures = _genTextures;
            glad_glDeleteVertexArrays = _deleteVertexArrays;
            glad_glDeleteBuffers = _deleteBuffers;
            glad_glDeleteTextures = _deleteTextures;
            EditorWindowTest::TearDown();
        }

    private:
        PFNGLGENVERTEXARRAYSPROC _genVertexArrays = nullptr;
        PFNGLGENBUFFERSPROC _genBuffers = nullptr;
        PFNGLGENTEXTURESPROC _genTextures = nullptr;
        PFNGLDELETEVERTEXARRAYSPROC _deleteVertexArrays = nullptr;
        PFNGLDELETEBUFFERSPROC _deleteBuffers = nullptr;
        PFNGLDELETETEXTURESPROC _deleteTextures = nullptr;
    };

    TEST_F(ObjectPropertiesWindowTests, EveryGraphicsIdIsShownInItsOwnRow)
    {
        NX::ShaderProgram shader;
        NX::InterleavedGraphicsData data;
        data.generate();
        data.setShader(&shader, true);

        auto grid = NX::Gui::PropertyGrid::Create();
        grid->setCustomizations(NX::GetEditorPropertyCustomizations(NX::PanelKind::SceneObject));
        grid->setTarget([&data] { return NX::Reflection::ObjectRef(data); });
        grid->unhandledDraw();

        const auto shownIn = [&grid](const char* row)
        {
            const auto* found = grid->findRow(Core::StringAtom::Intern(row));
            const auto* input
                = found ? found->findFirstChildOf<NX::Gui::NumInput<GLuint>>() : nullptr;
            return input ? input->getInputtedData() : 0U;
        };
        EXPECT_EQ(shownIn("vbo"), gVboId);
        EXPECT_EQ(shownIn("vao"), gVaoId);
        EXPECT_EQ(shownIn("ebo"), gEboId);
        EXPECT_EQ(shownIn("texture"), gTextureId);
    }

    /// The properties of rectangles, with an atlas "fruits" of two textures. The window tracks its
    /// target weakly, so the tests create objects that have an owner.
    class RectanglePropertiesTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            const auto folder = EditorTestUtils::MakeTemporaryDirectory();
            EditorTestUtils::WriteImages(folder, { "pear.png", "apple.png" });
            NX::GetAssetsManager()->generateTextureAtlas("fruits"_atom, folder);
            std::filesystem::remove_all(folder);
            _window.createGui();
        }

        void TearDown() override
        {
            _window.onClose();
            EditorWindowTest::TearDown();
        }

        std::vector<EditorTestUtils::DrawnImage> draw(NX::SceneObj::Rectangle& rectangle)
        {
            nextFrame();
            _window.setTargetObject(&rectangle);
            ImGui::SetNextWindowSize(glm::vec2(600, 1200));
            ImGui::Begin("Properties");
            _window.onDraw();
            ImGui::End();
            return EditorTestUtils::GetDrawnImages(EditorTestUtils::FakeAtlasTexture::id);
        }

        [[nodiscard]] NX::Gui::PropertyRow& row(const char* name) const
        {
            return *_window.getPropertyGrid()->findRow(Core::StringAtom::Intern(name));
        }

        template<class WidgetT>
        [[nodiscard]] WidgetT& in(const char* name) const
        {
            return *row(name).findFirstChildOf<WidgetT>();
        }

        [[nodiscard]] NX::Gui::ChoiceCombo& atlas() const
        {
            return in<NX::Gui::ChoiceCombo>("_atlasName");
        }
        [[nodiscard]] NX::Gui::ChoiceCombo& texture() const
        {
            return in<NX::Gui::ChoiceCombo>("_textureNameInAtlas");
        }
        [[nodiscard]] NX::Gui::CheckBox& blending() const
        {
            return in<NX::Gui::CheckBox>("_blendingEnabled");
        }
        [[nodiscard]] NX::Gui::CheckBox& animate() const
        {
            return in<NX::Gui::CheckBox>("animate");
        }
        [[nodiscard]] NX::Gui::ChoiceCombo& animationName() const
        {
            return in<NX::Gui::ChoiceCombo>("animation");
        }

        static void setPear(NX::SceneObj::Rectangle& rectangle)
        {
            rectangle.setAtlas("fruits"_atom);
            rectangle.setTexture("pear.png"_atom);
        }

        EditorTestUtils::FakeAtlasTexture _texture;
        TestObjectPropertiesWindow _window;
    };

    TEST_F(RectanglePropertiesTests, EveryRectangleShowsItsOwnValues)
    {
        auto pearObject = NX::SceneObj::Rectangle::Create();
        auto& pear = *pearObject;
        setPear(pear);
        pear.setBlendingEnabled(false);
        EXPECT_EQ(draw(pear).size(), 1U);
        EXPECT_EQ(atlas().getValue(), "fruits"_atom);
        EXPECT_EQ(texture().getValue(), "pear.png"_atom);
        EXPECT_FALSE(blending().getValue());

        // The atlas doesn't exist any more: nothing of the previous rectangle may stay visible.
        auto brokenObject = NX::SceneObj::Rectangle::Create();
        auto& broken = *brokenObject;
        broken.setAtlas("missing"_atom);
        broken.setTexture("lost.png"_atom);
        EXPECT_TRUE(draw(broken).empty());
        EXPECT_EQ(atlas().getValue(), "missing"_atom);
        EXPECT_EQ(texture().getValue(), "lost.png"_atom);
        EXPECT_TRUE(blending().getValue());
    }

    TEST_F(RectanglePropertiesTests, ARectangleIsEdited)
    {
        auto rectangleObject = NX::SceneObj::Rectangle::Create();
        auto& rectangle = *rectangleObject;
        rectangle.setAtlas("missing"_atom);
        rectangle.setTexture("lost.png"_atom);
        draw(rectangle);

        atlas().onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getAtlasName(), "fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "apple.png"_atom);

        texture().onSelect->trigger("pear.png"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);

        // Choosing the same atlas again changes nothing.
        atlas().onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);

        blending().onChange->trigger(false);
        EXPECT_FALSE(rectangle.isBlendingEnabled());
    }

    TEST_F(RectanglePropertiesTests, ThePreviewShowsWhatIsDrawnInTheScene)
    {
        auto rectangleObject = NX::SceneObj::Rectangle::Create();
        auto& rectangle = *rectangleObject;
        setPear(rectangle);
        rectangle.setScale({ 1.f, 2.f, 1.f });
        rectangle.setTextureUV({ 0.f, 0.f }, { 0.5f, 1.f });

        const auto images = draw(rectangle);
        ASSERT_EQ(images.size(), 1U);
        EXPECT_NEAR(images.front().size.y, images.front().size.x * 2.f, 0.1f);
        const auto& region
            = NX::GetAssetsManager()->getAtlas("fruits"_atom).getRect("pear.png"_atom);
        const auto width = region.getRightBottom().x - region.getLeftTop().x;
        EXPECT_NEAR(images.front().uvBottomRight.x - images.front().uvTopLeft.x, width / 2.f,
                    1.e-3f);
    }

    TEST_F(RectanglePropertiesTests, AnAnimationIsSwitchedOffAndOn)
    {
        NX::Animation::FrameByFrameAnimation animation;
        animation.setComponentName("idle"_atom);
        animation.setAtlasName("fruits"_atom);
        animation.addFrame("apple.png"_atom);
        animation.setFPS(12.f);
        auto animatedObject = NX::SceneObj::RectangleAnimated::Create();
        auto& animated = *animatedObject;
        setPear(animated);
        auto* animator = animated.addChildComponent<NX::Animation::FrameByFrameAnimator>();
        animator->addAnimation(animation);

        draw(animated);
        EXPECT_FALSE(row("animate").isDisabledWidget());
        EXPECT_FALSE(row("_textureNameInAtlas").isDisabledWidget());
        EXPECT_TRUE(row("animationFps").isDisabledWidget());

        animationName().onSelect->trigger("idle"_atom);
        draw(animated);
        EXPECT_EQ(animationName().getValue(), "idle"_atom);
        EXPECT_EQ(texture().getValue(), "apple.png"_atom);
        EXPECT_FLOAT_EQ(in<NX::Gui::FloatInput>("animationFps").getInputtedData(), 12.f);
        EXPECT_FALSE(row("animationFps").isDisabledWidget());
        // The animation would overwrite a texture chosen by hand.
        EXPECT_TRUE(row("_atlasName").isDisabledWidget());
        EXPECT_TRUE(row("_textureNameInAtlas").isDisabledWidget());

        // Both kinds of rectangles share the rows.
        auto plainObject = NX::SceneObj::Rectangle::Create();
        auto& plain = *plainObject;
        draw(plain);
        EXPECT_FALSE(row("_atlasName").isDisabledWidget());
        EXPECT_FALSE(row("_textureNameInAtlas").isDisabledWidget());

        draw(animated);
        animate().onChange->trigger(false);
        EXPECT_FALSE(animated.isAnimationEnabled());
        draw(animated);
        EXPECT_FALSE(animate().getValue());
        EXPECT_TRUE(row("animation").isDisabledWidget());
        EXPECT_FALSE(row("_textureNameInAtlas").isDisabledWidget());

        animate().onChange->trigger(true);
        EXPECT_NE(animated.getPlayedAnimation(), nullptr);
    }

    TEST_F(RectanglePropertiesTests, WithoutAnimationsThereIsNothingToAnimate)
    {
        auto animatedObject = NX::SceneObj::RectangleAnimated::Create();
        auto& animated = *animatedObject;
        draw(animated);
        EXPECT_TRUE(row("animate").isDisabledWidget());
        EXPECT_FALSE(animate().getValue());
        EXPECT_TRUE(row("animation").isDisabledWidget());
    }
} // namespace
