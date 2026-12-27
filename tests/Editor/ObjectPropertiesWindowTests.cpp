// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/Windows/ObjectPropertiesWindow.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Entities/Camera/Camera.h"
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
        using ObjectPropertiesWindowEWC::_activateAnimation;
        using ObjectPropertiesWindowEWC::_rectAnimationFPS;
        using ObjectPropertiesWindowEWC::_rectBlending;
        using ObjectPropertiesWindowEWC::_rectComboAnimation;
        using ObjectPropertiesWindowEWC::_rectComboAtlas;
        using ObjectPropertiesWindowEWC::_rectComboRect;
        using ObjectPropertiesWindowEWC::createGui;
        using ObjectPropertiesWindowEWC::onClose;
        using ObjectPropertiesWindowEWC::onDraw;
        using ObjectPropertiesWindowEWC::tryDrawBaseCamera;
        using ObjectPropertiesWindowEWC::tryDrawInterleavedGraphicsData;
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
        TestObjectPropertiesWindow window;
        window.createGui();

        ImGui::SetNextWindowSize(glm::vec2(600, 500));
        ImGui::Begin("Properties");
        ImGui::LogToBuffer();
        window.tryDrawInterleavedGraphicsData(&data);
        const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::End();
        window.onClose();

        const auto shownIn = [&text](const std::string& label)
        {
            const auto begin = text.find(label);
            const auto end = text.find("ID", begin + label.size());
            return begin == std::string::npos ? "" : text.substr(begin, end - begin);
        };
        EXPECT_TRUE(shownIn("VBO ID").contains(std::to_string(gVboId))) << text;
        EXPECT_TRUE(shownIn("VAO ID").contains(std::to_string(gVaoId))) << text;
        EXPECT_TRUE(shownIn("EBO ID").contains(std::to_string(gEboId))) << text;
        EXPECT_TRUE(shownIn("Texture ID").contains(std::to_string(gTextureId))) << text;
    }

    // The rows of a perspective camera are a second layout under the same header.
    TEST_F(ObjectPropertiesWindowTests, ACollapsedCameraHidesThePerspectiveRowsToo)
    {
        const auto camera = NX::PerspectiveCamera::Create();
        TestObjectPropertiesWindow window;
        window.createGui();
        const auto drawnText = [&]
        {
            nextFrame();
            ImGui::SetNextWindowSize(glm::vec2(600, 500));
            ImGui::Begin("Properties");
            ImGui::LogToBuffer();
            window.tryDrawBaseCamera(camera.get());
            std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            ImGui::End();
            return text;
        };

        const auto open = drawnText();
        EXPECT_TRUE(open.contains("Near")) << open;
        EXPECT_TRUE(open.contains("FOV")) << open;

        collapse("Camera");
        const auto collapsed = drawnText();
        EXPECT_TRUE(collapsed.contains("Camera")) << collapsed;
        EXPECT_FALSE(collapsed.contains("Near")) << collapsed;
        EXPECT_FALSE(collapsed.contains("FOV")) << collapsed;
        window.onClose();
    }

    /// The properties of rectangles, with an atlas "fruits" of two textures.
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
        NX::SceneObj::Rectangle pear;
        setPear(pear);
        pear.setBlendingEnabled(false);
        EXPECT_EQ(draw(pear).size(), 1U);
        EXPECT_EQ(_window._rectComboAtlas->getSelectedString(), "fruits"_atom);
        EXPECT_EQ(_window._rectComboRect->getSelectedString(), "pear.png"_atom);
        EXPECT_FALSE(_window._rectBlending->getValue());

        // The atlas doesn't exist any more: nothing of the previous rectangle may stay visible.
        NX::SceneObj::Rectangle broken;
        broken.setAtlas("missing"_atom);
        broken.setTexture("lost.png"_atom);
        EXPECT_TRUE(draw(broken).empty());
        EXPECT_EQ(_window._rectComboAtlas->getSelectedString(), "missing"_atom);
        EXPECT_EQ(_window._rectComboRect->getSelectedString(), "lost.png"_atom);
        EXPECT_TRUE(_window._rectBlending->getValue());
    }

    TEST_F(RectanglePropertiesTests, ARectangleIsEdited)
    {
        NX::SceneObj::Rectangle rectangle;
        rectangle.setAtlas("missing"_atom);
        rectangle.setTexture("lost.png"_atom);
        draw(rectangle);

        _window._rectComboAtlas->onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getAtlasName(), "fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "apple.png"_atom);

        _window._rectComboRect->onSelect->trigger("pear.png"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);

        // Choosing the same atlas again changes nothing.
        _window._rectComboAtlas->onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);

        _window._rectBlending->onChange->trigger(false);
        EXPECT_FALSE(rectangle.isBlendingEnabled());
    }

    TEST_F(RectanglePropertiesTests, ThePreviewShowsWhatIsDrawnInTheScene)
    {
        NX::SceneObj::Rectangle rectangle;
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
        NX::SceneObj::RectangleAnimated animated;
        setPear(animated);
        auto* animator = animated.addChildComponent<NX::Animation::FrameByFrameAnimator>();
        animator->addAnimation(animation);

        draw(animated);
        EXPECT_FALSE(_window._activateAnimation->isDisabledWidget());
        EXPECT_FALSE(_window._rectComboRect->isDisabledWidget());
        EXPECT_TRUE(_window._rectAnimationFPS->isDisabledWidget());

        _window._rectComboAnimation->onSelect->trigger("idle"_atom);
        draw(animated);
        EXPECT_EQ(_window._rectComboAnimation->getSelectedString(), "idle"_atom);
        EXPECT_EQ(_window._rectComboRect->getSelectedString(), "apple.png"_atom);
        EXPECT_FLOAT_EQ(_window._rectAnimationFPS->getInputtedData(), 12.f);
        EXPECT_FALSE(_window._rectAnimationFPS->isDisabledWidget());
        // The animation would overwrite a texture chosen by hand.
        EXPECT_TRUE(_window._rectComboAtlas->isDisabledWidget());
        EXPECT_TRUE(_window._rectComboRect->isDisabledWidget());

        // Both kinds of rectangles share the rows.
        NX::SceneObj::Rectangle plain;
        draw(plain);
        EXPECT_FALSE(_window._rectComboAtlas->isDisabledWidget());
        EXPECT_FALSE(_window._rectComboRect->isDisabledWidget());

        draw(animated);
        _window._activateAnimation->onChange->trigger(false);
        EXPECT_FALSE(animated.isAnimationEnabled());
        draw(animated);
        EXPECT_FALSE(_window._activateAnimation->getValue());
        EXPECT_TRUE(_window._rectComboAnimation->isDisabledWidget());
        EXPECT_FALSE(_window._rectComboRect->isDisabledWidget());

        _window._activateAnimation->onChange->trigger(true);
        EXPECT_NE(animated.getPlayedAnimation(), nullptr);
    }

    TEST_F(RectanglePropertiesTests, WithoutAnimationsThereIsNothingToAnimate)
    {
        NX::SceneObj::RectangleAnimated animated;
        draw(animated);
        EXPECT_TRUE(_window._activateAnimation->isDisabledWidget());
        EXPECT_FALSE(_window._activateAnimation->getValue());
        EXPECT_TRUE(_window._rectComboAnimation->isDisabledWidget());
    }
} // namespace
