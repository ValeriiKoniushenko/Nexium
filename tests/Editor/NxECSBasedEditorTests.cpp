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
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/Windows/ECSAdapters/EditorActorAdapter.h"
#include "Editor/Windows/ECSAdapters/EditorRectangleAdapter.h"
#include "Editor/Windows/ECSAdapters/EditorRectangleAnimatedAdapter.h"
#include "Editor/Windows/ECSAdapters/EditorTransformableAdapter.h"
#include "Editor/Windows/NxECSBasedEditor.h"
#include "EditorWindowFixture.h"
#include "FakeAtlas.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Entities/Actor.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

#include "gtest/gtest.h"
#include <fstream>

using namespace EditorTestUtils;
using NX::Animation::FrameByFrameAnimation;
using NX::Animation::FrameByFrameAnimator;
using NX::SceneObj::Rectangle;
using NX::SceneObj::RectangleAnimated;

namespace
{
    class RectangleAdapter : public NX::ECSEditorRectangleAdapter
    {
    public:
        using ECSEditorRectangleAdapter::_rectAtlas;
        using ECSEditorRectangleAdapter::_rectBlending;
        using ECSEditorRectangleAdapter::_rectPreview;
        using ECSEditorRectangleAdapter::_rectTexture;
    };

    class AnimatedAdapter : public NX::ECSEditorRectangleAnimatedAdapter
    {
    public:
        using ECSEditorRectangleAnimatedAdapter::_animationEnabled;
        using ECSEditorRectangleAnimatedAdapter::_animationName;
    };

    class TransformAdapter : public NX::ECSEditorTransformableAdapter
    {
    public:
        using ECSEditorTransformableAdapter::_position;
        using ECSEditorTransformableAdapter::_scale;
    };

    class TestAssetEditor : public NX::NxECSBasedEditorEWC
    {
    public:
        using NxECSBasedEditorEWC::NxECSBasedEditorEWC;

        void select(NX::BaseComponent* component)
        {
            _targetComponent = component;
            updateGuiBasedOnAsset();
        }

        RectangleAdapter* rectangle = nullptr;
        AnimatedAdapter* animated = nullptr;
        TransformAdapter* transform = nullptr;

    protected:
        void onOpen() override
        {
            // The window adds its own adapter only when it has none of that type yet.
            rectangle = addChildComponent<RectangleAdapter>();
            animated = addChildComponent<AnimatedAdapter>();
            transform = addChildComponent<TransformAdapter>();
            NxECSBasedEditorEWC::onOpen();
        }
    };

    template<class AdapterT>
    bool IsShown(const NX::NxECSBasedEditorEWC& window)
    {
        const auto* adapter = window.findFirstChildOf<AdapterT>();
        return adapter && adapter->isEnabled();
    }

    /// Two atlases: "fruits" and "trees". Both have pear.png.
    class NxECSBasedEditorTests : public EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            WriteImages(_folder / "fruits", { "pear.png", "apple.png" });
            WriteImages(_folder / "trees", { "pear.png", "birch.png" });
            auto& assets = *NX::GetAssetsManager();
            assets.generateTextureAtlas("fruits"_atom, _folder / "fruits");
            assets.generateTextureAtlas("trees"_atom, _folder / "trees");
            assets.registerNewAssetPath(_folder);

            // Its own name, so the window is not restored from the cache in data/.
            _window = new TestAssetEditor("NxECSBasedEditorTests"_atom);
            _window->openWindow();
        }

        void TearDown() override
        {
            _window.reset();
            EditorWindowTest::TearDown();
            std::filesystem::remove_all(_folder);
        }

        [[nodiscard]] std::filesystem::path saveAsAsset(const NX::BaseComponent& component) const
        {
            const auto path = _folder / "Asset.nx";
            NX::ECSAsset asset("Asset"_atom);
            NX::ECSAsset::PackObjectToAsset(asset, &component);
            std::ofstream(path) << asset.toJson().dump(4);
            NX::GetAssetsManager()->initScanFileSystem();
            return path;
        }

        /// Saves the component as an asset and opens that asset in the window.
        template<class ComponentT>
        ComponentT& open(const ComponentT& component)
        {
            _window->openFromPath(saveAsAsset(component));
            return dynamic_cast<ComponentT&>(*_window->getTargetComponent());
        }

        std::vector<DrawnImage> draw()
        {
            nextFrame();
            ImGui::SetNextWindowPos(glm::vec2(0));
            ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
            tick(*_window);
            return GetDrawnImages(FakeAtlasTexture::id);
        }

        [[nodiscard]] static Rectangle makePear()
        {
            Rectangle rectangle;
            rectangle.setAtlas("fruits"_atom);
            rectangle.setTexture("pear.png"_atom);
            return rectangle;
        }

        /// Has two animations, "idle" and "run", but doesn't play any of them.
        static void addAnimations(RectangleAnimated& rectangle)
        {
            auto* animator = rectangle.addChildComponent<FrameByFrameAnimator>();
            for (const auto& [name, texture] : { std::pair{ "idle"_atom, "apple.png"_atom },
                                                 std::pair{ "run"_atom, "birch.png"_atom } })
            {
                FrameByFrameAnimation animation;
                animation.setComponentName(name);
                animation.setAtlasName(name == "idle"_atom ? "fruits"_atom : "trees"_atom);
                animation.addFrame(texture);
                animator->addAnimation(animation);
            }
        }

        FakeAtlasTexture _texture;
        std::filesystem::path _folder = MakeTemporaryDirectory();
        Core::IntrusivePtr<TestAssetEditor> _window;
    };

    // Uses the adapters that the window registers itself.
    TEST_F(NxECSBasedEditorTests, EveryTypeGetsItsOwnProperties)
    {
        Core::IntrusivePtr<NX::NxECSBasedEditorEWC> window(
            new NX::NxECSBasedEditorEWC("NxECSBasedEditorTests"_atom));
        window->openWindow();

        window->openFromPath(saveAsAsset(Rectangle{}));
        EXPECT_TRUE(IsShown<NX::ECSEditorRectangleAdapter>(*window));
        EXPECT_FALSE(IsShown<NX::ECSEditorRectangleAnimatedAdapter>(*window));
        EXPECT_TRUE(IsShown<NX::ECSEditorTransformableAdapter>(*window));
        EXPECT_FALSE(IsShown<NX::ECSEditorActorAdapter>(*window));

        window->openFromPath(saveAsAsset(RectangleAnimated{}));
        EXPECT_TRUE(IsShown<NX::ECSEditorRectangleAdapter>(*window));
        EXPECT_TRUE(IsShown<NX::ECSEditorRectangleAnimatedAdapter>(*window));
        EXPECT_TRUE(IsShown<NX::ECSEditorTransformableAdapter>(*window));

        window->openFromPath(saveAsAsset(NX::Actor{}));
        EXPECT_FALSE(IsShown<NX::ECSEditorRectangleAdapter>(*window));
        EXPECT_FALSE(IsShown<NX::ECSEditorRectangleAnimatedAdapter>(*window));
        EXPECT_TRUE(IsShown<NX::ECSEditorTransformableAdapter>(*window));
        EXPECT_TRUE(IsShown<NX::ECSEditorActorAdapter>(*window));
    }

    TEST_F(NxECSBasedEditorTests, ARectangleShowsItsValues)
    {
        auto source = makePear();
        source.setBlendingEnabled(false);
        source.setPosition(NX::GPos3{ 1.f, 2.f, 3.f });
        open(source);
        draw();

        const auto& adapter = *_window->rectangle;
        EXPECT_EQ(adapter._rectAtlas->input->getSelectedString(), "fruits"_atom);
        EXPECT_EQ(adapter._rectTexture->input->getSelectedString(), "pear.png"_atom);
        EXPECT_EQ(adapter._rectTexture->input->getData(),
                  (std::vector<Core::StringAtom>{ "apple.png"_atom, "pear.png"_atom }));
        EXPECT_FALSE(adapter._rectBlending->input->getValue());
        EXPECT_EQ(_window->transform->_position->input->getInputtedData(), glm::vec3(1, 2, 3));
        EXPECT_FALSE(_window->isDirty());
    }

    TEST_F(NxECSBasedEditorTests, ChangesOfARectangleAreSavedInItsAsset)
    {
        const auto& rectangle = open(makePear());
        draw();

        _window->rectangle->_rectTexture->input->onSelect->trigger("apple.png"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "apple.png"_atom);
        EXPECT_TRUE(_window->isDirty());

        _window->rectangle->_rectBlending->input->onChange->trigger(false);
        _window->transform->_scale->input->onInput->trigger(glm::vec3(2, 3, 1));
        _window->save();
        EXPECT_FALSE(_window->isDirty());

        const auto loaded = _window->getTargetAsset()->uniqueLoad();
        const auto& saved = dynamic_cast<const Rectangle&>(*loaded);
        EXPECT_EQ(saved.getTextureName(), "apple.png"_atom);
        EXPECT_FALSE(saved.isBlendingEnabled());
        EXPECT_EQ(saved.getScale(), glm::vec3(2, 3, 1));
    }

    TEST_F(NxECSBasedEditorTests, AnotherAtlasReplacesOnlyATextureThatItLacks)
    {
        const auto& rectangle = open(makePear());
        auto& atlas = *_window->rectangle->_rectAtlas->input;

        atlas.onSelect->trigger("trees"_atom);
        EXPECT_EQ(rectangle.getAtlasName(), "trees"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);

        _window->rectangle->_rectTexture->input->onSelect->trigger("birch.png"_atom);
        atlas.onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getAtlasName(), "fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "apple.png"_atom);
    }

    TEST_F(NxECSBasedEditorTests, ThePreviewHasTheSizeOfTheRectangle)
    {
        auto source = makePear();
        source.setScale({ -2.f, 1.f, 1.f }); // mirrored
        open(source);

        const auto images = draw();
        ASSERT_EQ(images.size(), 1U);
        const auto size = Rectangle::GetDefaultDrawRectSize();
        EXPECT_NEAR(images.front().size.x, size * 2.f, 0.1f);
        EXPECT_NEAR(images.front().size.y, size, 0.1f);
        const auto& region
            = NX::GetAssetsManager()->getAtlas("fruits"_atom).getRect("pear.png"_atom);
        EXPECT_NEAR(images.front().uvTopLeft.x, region.getLeftTop().x, 1.e-3f);
        EXPECT_NEAR(images.front().uvTopLeft.y, region.getRightBottom().y, 1.e-3f);
    }

    TEST_F(NxECSBasedEditorTests, ThePreviewIsMovedAndZoomedWithTheMouse)
    {
        const auto& rectangle = open(makePear());
        draw();
        const auto start = draw().front();
        const auto center = start.position + start.size / 2.f;

        auto& io = ImGui::GetIO();
        io.AddMousePosEvent(center.x, center.y);
        draw();
        io.AddMouseWheelEvent(0.f, 2.f);
        const auto zoomed = draw().front();
        EXPECT_GT(zoomed.size.x, start.size.x);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        draw();
        io.AddMousePosEvent(center.x + 40.f, center.y + 10.f);
        const auto moved = draw().front();
        EXPECT_NEAR(moved.position.x, zoomed.position.x + 40.f, 0.1f);
        EXPECT_NEAR(moved.position.y, zoomed.position.y + 10.f, 0.1f);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        draw();
        EXPECT_FALSE(_window->isDirty());

        // Editing and saving keep the view, opening an asset resets it.
        _window->rectangle->_rectTexture->input->onSelect->trigger("apple.png"_atom);
        _window->save();
        EXPECT_NEAR(draw().front().position.x, moved.position.x, 0.1f);
        open(rectangle);
        EXPECT_NEAR(draw().front().position.x, start.position.x, 0.1f);
        EXPECT_EQ(_window->rectangle->_rectPreview.getZoom(), 1.f);
    }

    // The game skips such a rectangle, so the editor is the place to find and fix it.
    TEST_F(NxECSBasedEditorTests, AMissingAtlasIsShownByItsName)
    {
        auto source = makePear();
        source.setAtlas("missing"_atom);
        const auto& rectangle = open(source);

        EXPECT_TRUE(draw().empty());
        EXPECT_EQ(_window->rectangle->_rectAtlas->input->getSelectedString(), "missing"_atom);
        EXPECT_EQ(_window->rectangle->_rectTexture->input->getSelectedString(), "pear.png"_atom);

        _window->rectangle->_rectAtlas->input->onSelect->trigger("fruits"_atom);
        EXPECT_EQ(rectangle.getTextureName(), "pear.png"_atom);
        EXPECT_EQ(draw().size(), 1U);
    }

    TEST_F(NxECSBasedEditorTests, TheChosenAnimationIsPlayedAndReplacesTheTexture)
    {
        RectangleAnimated source;
        source.setAtlas("fruits"_atom);
        source.setTexture("pear.png"_atom);
        addAnimations(source);
        auto& rectangle = open(source);
        const auto* animator = rectangle.findFirstChildOf<FrameByFrameAnimator>();
        const auto& texture = *_window->rectangle->_rectTexture->input;
        auto& animation = *_window->animated->_animationName->input;

        // No animation is chosen yet, so the texture is chosen by hand.
        EXPECT_EQ(draw().size(), 1U);
        EXPECT_FALSE(texture.isDisabledWidget());
        EXPECT_TRUE(_window->animated->_animationEnabled->input->getValue());
        EXPECT_TRUE(animation.getSelectedString().isEmpty());

        animation.onSelect->trigger("run"_atom);
        EXPECT_EQ(animator->getActiveAnimationName(), "run"_atom);
        EXPECT_TRUE(_window->isDirty());
        EXPECT_EQ(draw().size(), 1U);
        EXPECT_EQ(animation.getSelectedString(), "run"_atom);
        EXPECT_EQ(texture.getSelectedString(), "birch.png"_atom);
        EXPECT_TRUE(texture.isDisabledWidget());
        EXPECT_TRUE(_window->rectangle->_rectAtlas->input->isDisabledWidget());

        _window->animated->_animationEnabled->input->onChange->trigger(false);
        EXPECT_FALSE(rectangle.isAnimationEnabled());
        EXPECT_EQ(draw().size(), 1U);
        EXPECT_TRUE(animation.isDisabledWidget());
        EXPECT_FALSE(texture.isDisabledWidget());
    }

    TEST_F(NxECSBasedEditorTests, WithoutAnimationsThereIsNothingToAnimate)
    {
        open(RectangleAnimated{});
        draw();
        EXPECT_TRUE(_window->animated->_animationEnabled->input->isDisabledWidget());
        EXPECT_FALSE(_window->animated->_animationEnabled->input->getValue());
        EXPECT_TRUE(_window->animated->_animationName->input->isDisabledWidget());
    }

    // The cards are drawn by hand below the layout of their section. The window creates the section
    // anew every time it opens.
    TEST_F(NxECSBasedEditorTests, CollapsedAnimationsStayHiddenAfterReopening)
    {
        RectangleAnimated source;
        addAnimations(source);
        const auto path = saveAsAsset(source);
        const auto openAnimator = [&]
        {
            _window->openWindow();
            _window->openFromPath(path);
            _window->select(_window->getTargetComponent()->getChildren().front().get());
        };

        openAnimator();
        EXPECT_FALSE(draw().empty());

        collapse("Frame-by-frame animations");
        EXPECT_TRUE(draw().empty());

        _window->closeWindow();
        openAnimator();
        EXPECT_TRUE(draw().empty());
    }

    // Saving creates the children of the asset anew, so the window goes back to the root. It must
    // not keep the properties of the child: they would edit the root.
    TEST_F(NxECSBasedEditorTests, SavingWithAChildSelectedShowsTheRootAgain)
    {
        NX::Actor source;
        source.addChildComponent<Rectangle>();
        const auto& root = open(source);
        _window->select(root.getChildren().front().get());
        ASSERT_TRUE(_window->rectangle->isEnabled());

        _window->save();
        EXPECT_EQ(_window->getTargetComponent(), &root);
        EXPECT_FALSE(_window->rectangle->isEnabled());
        EXPECT_TRUE(IsShown<NX::ECSEditorActorAdapter>(*_window));
    }
} // namespace
