// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Editor/ObjectPicker.h"
#include "Editor/Windows/GameViewport.h"
#include "Foundation/Configs.h"
#include "NxRuntime/Runtime.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Framework/InputSystem.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/Rectangle.h"
#include "Platform/Input/InputDevices/Mouse.h"
#include "Runtime/SceneFilesGuard.h"
#include "glm/gtc/matrix_transform.hpp"

#include "gtest/gtest.h"
#include <array>
#include <optional>

namespace
{
    constexpr Core::ISize2 kFrameSize{ 800, 600 };

    // Minimal integration: gives the camera a render size without a window or GL context.
    class PickerViewport : public NX::ApplicationIntegration
    {
    public:
        void preInitialize() override {}
        void initialize() override {}
        void readFromCache() override {}
        void writeToCache() override {}
        void tick(float) override {}
        void updateSceneInteraction(NX::Scene&) override {}
        [[nodiscard]] bool isViewportFocused() const override { return true; }
        [[nodiscard]] bool isViewportHovered() const override { return true; }
        void beforeSceneDraw() override {}
        void afterSceneDraw() override {}
        void clearSceneRenderTarget() override {}
        [[nodiscard]] Core::ISize2 getRenderSize() const override { return kFrameSize; }
    };

    // Pixel-perfect orthographic camera at z = 1000 looking down -Z: world (x, y) == pixel (x, y).
    class PickerCamera : public NX::OrthographicCamera
    {
    public:
        const glm::mat4& getMatrix() override
        {
            _cachedProjMatrix = glm::ortho(0.f, static_cast<float>(kFrameSize.width), 0.f,
                                           static_cast<float>(kFrameSize.height), 0.1f, 10000.f);
            _cachedModelMatrix = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, -1000.f));
            _cachedCalculatedMatrix = _cachedProjMatrix * _cachedModelMatrix;
            return _cachedCalculatedMatrix;
        }
    };

    class TestPicker : public NX::RectangleBasedObjectPicker
    {
    public:
        using RectangleBasedObjectPicker::onRequest;
    };

    class ObjectPickerTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            gGameInstance = std::make_unique<NX::GameInstance>(1, _arguments.data(),
                                                               Foundation::Config::Path::data);
            gGameInstance->setApplicationIntegration(&_viewport);
        }

        void TearDown() override
        {
            gGameInstance->setApplicationIntegration(nullptr);
            gGameInstance.reset();
        }

        NX::SceneObj::Rectangle* addRectangle(glm::vec3 position, bool recalculate = true)
        {
            auto rectangle = NX::SceneObj::Rectangle::Create();
            rectangle->setPosition(NX::GPos3(position));
            if (recalculate)
            {
                rectangle->recalculateMatrices();
            }
            auto* raw = rectangle.get();
            _scene.addObjectToScene(std::move(rectangle));
            return raw;
        }

        NX::Transformable* pick(glm::vec2 pixel)
        {
            NX::Transformable* picked = nullptr;
            _picker.requestPick([&picked](NX::Transformable* object) { picked = object; });
            _picker.onRequest(_scene, &_camera, pixel);
            return picked;
        }

        std::array<char, 13> _executableName{ "Nexium_Tests" };
        std::array<char*, 1> _arguments{ _executableName.data() };
        PickerViewport _viewport;
        PickerCamera _camera;
        NX::Scene _scene;
        TestPicker _picker;
    };

    TEST_F(ObjectPickerTests, PicksRectangleUnderCursor)
    {
        auto* rectangle = addRectangle({ 100.f, 100.f, 0.f });

        EXPECT_EQ(pick({ 150.f, 150.f }), rectangle);
        EXPECT_EQ(pick({ 50.f, 50.f }), nullptr);
        EXPECT_EQ(pick({ 250.f, 150.f }), nullptr);
    }

    TEST_F(ObjectPickerTests, PicksTopMostOfOverlappingRectangles)
    {
        // At equal depth the later object is painted over the earlier one (GL_LEQUAL). Clicking
        // the overlap must select what is visible.
        auto* bottom = addRectangle({ 100.f, 100.f, 0.f });
        auto* top = addRectangle({ 150.f, 150.f, 0.f });

        EXPECT_EQ(pick({ 175.f, 175.f }), top);
        EXPECT_EQ(pick({ 110.f, 110.f }), bottom);
        EXPECT_EQ(pick({ 240.f, 240.f }), top);
    }

    TEST_F(ObjectPickerTests, PicksTheClosestOfOverlappingRectangles)
    {
        // The depth test keeps the closer rectangle visible, whatever the draw order.
        auto* front = addRectangle({ 100.f, 100.f, 5.f });
        auto* back = addRectangle({ 150.f, 150.f, 0.f });

        EXPECT_EQ(pick({ 175.f, 175.f }), front);
        EXPECT_EQ(pick({ 240.f, 240.f }), back);
    }

    TEST_F(ObjectPickerTests, PicksChildRectangles)
    {
        auto* parent = addRectangle({ 100.f, 100.f, 0.f });
        auto* child = parent->addChildComponent<NX::SceneObj::Rectangle>();
        child->setPosition(NX::GPos3{ 50.f, 50.f, 0.f });

        EXPECT_EQ(pick({ 110.f, 110.f }), parent);
        EXPECT_EQ(pick({ 175.f, 175.f }), child); // Drawn over its parent.
        EXPECT_EQ(pick({ 240.f, 240.f }), child);

        child->setEnabled(false);
        EXPECT_EQ(pick({ 175.f, 175.f }), parent);
        EXPECT_EQ(pick({ 240.f, 240.f }), nullptr);

        child->setEnabled(true);
        parent->setEnabled(false);
        EXPECT_EQ(pick({ 240.f, 240.f }), nullptr);
    }

    TEST_F(ObjectPickerTests, PicksRectanglesUnderAPlainSceneObject)
    {
        auto group = NX::SceneObject::Create();
        group->setPosition(NX::GPos3{ 300.f, 200.f, 0.f });
        auto* child = group->addChildComponent<NX::SceneObj::Rectangle>();
        _scene.addObjectToScene(std::move(group));

        EXPECT_EQ(pick({ 350.f, 250.f }), child);
        EXPECT_EQ(pick({ 50.f, 50.f }), nullptr);
    }

    TEST_F(ObjectPickerTests, PicksWithTheTransformEditedSinceTheLastDraw)
    {
        // Picking runs before the scene is drawn in a frame, so a rectangle moved by the
        // properties window (or by gameplay code) has a dirty, not yet recalculated matrix.
        // The picker must look at where the rectangle is, not where it was last drawn.
        auto* rectangle = addRectangle({ 100.f, 100.f, 0.f });
        rectangle->setPosition(NX::GPos3{ 500.f, 400.f, 0.f });

        EXPECT_EQ(pick({ 550.f, 450.f }), rectangle);
        EXPECT_EQ(pick({ 150.f, 150.f }), nullptr);

        auto* neverDrawn = addRectangle({ 300.f, 100.f, 0.f }, false);
        EXPECT_EQ(pick({ 350.f, 150.f }), neverDrawn);
    }

    TEST_F(ObjectPickerTests, PicksExactlyTheDrawnAreaOfScaledRectangles)
    {
        // The drawn quad is the 100x100 unit rectangle through the model matrix, so a scale of
        // (2, 0.5) at (100, 100) covers x in [100, 300] and y in [100, 150].
        auto* rectangle = addRectangle({ 100.f, 100.f, 0.f });
        rectangle->setScale({ 2.f, 0.5f, 1.f });

        EXPECT_EQ(pick({ 290.f, 110.f }), rectangle);
        EXPECT_EQ(pick({ 110.f, 140.f }), rectangle);
        EXPECT_EQ(pick({ 350.f, 110.f }), nullptr);
        EXPECT_EQ(pick({ 110.f, 160.f }), nullptr);
    }

    // The cursor is always over this window, at its bottom-left corner: without a real window the
    // cursor position is (0, 0).
    class HoveredViewport : public NX::GameViewportEWC
    {
    public:
        HoveredViewport() { _isHovered = true; }
    };

    class ShortcutEditor : public NX::GameEditor
    {
    public:
        using GameEditor::setupShortcuts;
    };

    // Drives the editor's own mouse shortcuts from a queued event to the selection.
    class ViewportClickTests : public ObjectPickerTests
    {
    protected:
        void SetUp() override
        {
            ObjectPickerTests::SetUp();
#ifdef NEXIUM_ENABLE_3D_MODULE
            GTEST_SKIP() << "A click in a 3D build also picks meshes, which needs OpenGL.";
#endif
            NX::GetInputSystem().resetInput();
            _runtime.emplace(*gGameInstance);
            _integration.emplace(*_runtime);
            // The integration installs itself, but only the stub has a render size.
            gGameInstance->setApplicationIntegration(&_viewport);
            _integration->getEditor().registerNewWindow(NX::BaseEWC::Ptr(new HoveredViewport));
            _editor.emplace();
            _editor->registerNewWindow(NX::BaseEWC::Ptr(new HoveredViewport));
            _editor->setupShortcuts();

            auto& scene = *gGameInstance->scenes.getCurrentScene();
            auto* camera = new PickerCamera;
            scene.addObjectToScene(NX::SceneObject::Ptr(camera));
            scene.setSpectatorCamera(camera);
            scene.setMainCamera(camera);
            _clicked = addSceneRectangle({ -50.f, -50.f, 0.f });
            _other = addSceneRectangle({ 300.f, 300.f, 0.f });
        }

        void TearDown() override
        {
            NX::GetInputSystem().resetInput();
            _editor.reset();
            _integration.reset();
            _runtime.reset();
            ObjectPickerTests::TearDown();
        }

        static NX::SceneObj::Rectangle* addSceneRectangle(glm::vec3 position)
        {
            auto rectangle = NX::SceneObj::Rectangle::Create();
            rectangle->setPosition(NX::GPos3(position));
            auto* raw = rectangle.get();
            gGameInstance->scenes.getCurrentScene()->addObjectToScene(std::move(rectangle));
            return raw;
        }

        static void click(NX::InputModifier mods = NX::InputModifier::None)
        {
            for (const auto state : { NX::InputState::Pressed, NX::InputState::Released })
            {
                NX::MouseButtonEvent event;
                event.setButton(
                    NX::InputButton(static_cast<std::uint16_t>(Platform::Mouse::Key::Left)));
                event.setState(state);
                event.setMods(mods);
                NX::GetInputSystem().queueEvent(event);
                NX::GetInputSystem().processEvents();
            }
            NX::GetObjectPicker()->update(*gGameInstance->scenes.getCurrentScene());
        }

        SceneFilesGuard _sceneFiles;
        std::optional<NX::Runtime> _runtime;
        std::optional<NX::EditorIntegration> _integration;
        std::optional<ShortcutEditor> _editor;
        NX::SceneObj::Rectangle* _clicked = nullptr;
        NX::SceneObj::Rectangle* _other = nullptr;
    };

    TEST_F(ViewportClickTests, PlainClickReplacesTheSelection)
    {
        auto& selector = *NX::GetObjectSelectorManager();
        selector.selectSingleObject(_other);

        click();

        EXPECT_TRUE(selector.isSelected(_clicked));
        EXPECT_FALSE(selector.isSelected(_other));
    }

    TEST_F(ViewportClickTests, ShiftClickExtendsTheSelection)
    {
        auto& selector = *NX::GetObjectSelectorManager();
        selector.selectSingleObject(_other);

        click(NX::InputModifier::Shift);
        EXPECT_TRUE(selector.isSelected(_clicked));
        EXPECT_TRUE(selector.isSelected(_other));

        // Clicking a selected object again takes only that object out.
        click(NX::InputModifier::Shift);
        EXPECT_FALSE(selector.isSelected(_clicked));
        EXPECT_TRUE(selector.isSelected(_other));
    }

    TEST_F(ViewportClickTests, OnlyShiftClickSelectsWhileTheSceneIsPlaying)
    {
        auto& selector = *NX::GetObjectSelectorManager();
        auto& scene = *gGameInstance->scenes.getCurrentScene();
        scene.setSceneName("ViewportClickTests"_atom);
        scene.requestPlayState(NX::Scene::PlayState::Play);
        ASSERT_TRUE(scene.isPlaying());

        // A plain click belongs to the game.
        click();
        EXPECT_TRUE(selector.getSelectedObjects().empty());

        click(NX::InputModifier::Shift);
        EXPECT_TRUE(selector.isSelected(_clicked));
    }
} // namespace
