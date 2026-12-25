// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"

#include "gtest/gtest.h"
#include <vector>

namespace
{
    NX::Animation::FrameByFrameAnimation MakeAnimation(const Core::StringAtom& name)
    {
        NX::Animation::FrameByFrameAnimation animation;
        animation.setComponentName(name);
        animation.setAtlasName("animation atlas"_atom);
        animation.addFrame(name + " frame"_atom);
        return animation;
    }
} // namespace

TEST(FrameByFrameAnimatorTests, TickBeforeSelectingAnimationPreservesRectangle)
{
    NX::SceneObj::RectangleAnimated rectangle;
    rectangle.setAtlas("initial atlas"_atom);
    rectangle.setTexture("initial texture"_atom);
    auto* animator = rectangle.addChildComponent<NX::Animation::FrameByFrameAnimator>();

    EXPECT_EQ(animator->getActiveAnimation(), nullptr);
    animator->tick(0.016f);

    EXPECT_EQ(rectangle.getAtlasName(), "initial atlas"_atom);
    EXPECT_EQ(rectangle.getTextureName(), "initial texture"_atom);
    EXPECT_EQ(animator->getActiveAnimation(), nullptr);
}

TEST(FrameByFrameAnimatorTests, AnimationNamesAreSorted)
{
    NX::Animation::FrameByFrameAnimator animator;
    EXPECT_TRUE(animator.getAnimationsAsVector().empty());

    for (const auto& name : { "run"_atom, "idle"_atom, "walk"_atom, "attack"_atom })
    {
        animator.addAnimation(MakeAnimation(name));
    }
    EXPECT_EQ(
        animator.getAnimationsAsVector(),
        (std::vector<Core::StringAtom>{ "attack"_atom, "idle"_atom, "run"_atom, "walk"_atom }));
}

// While an animation is played, it overwrites the atlas and the texture of the rectangle.
TEST(FrameByFrameAnimatorTests, OnlyAnEnabledAndSelectedAnimationIsPlayed)
{
    NX::SceneObj::RectangleAnimated rectangle;
    EXPECT_EQ(rectangle.getPlayedAnimation(), nullptr);

    auto* animator = rectangle.addChildComponent<NX::Animation::FrameByFrameAnimator>();
    animator->addAnimation(MakeAnimation("idle"_atom));
    EXPECT_EQ(rectangle.getPlayedAnimation(), nullptr);

    animator->startAnimation("idle"_atom);
    EXPECT_EQ(rectangle.getPlayedAnimation(), animator->getActiveAnimation());
    EXPECT_EQ(rectangle.getTextureName(), "idle frame"_atom);

    rectangle.setAnimationEnabled(false);
    EXPECT_EQ(rectangle.getPlayedAnimation(), nullptr);

    rectangle.setAnimationEnabled(true);
    EXPECT_NE(rectangle.getPlayedAnimation(), nullptr);
    animator->setEnabled(false);
    EXPECT_EQ(rectangle.getPlayedAnimation(), nullptr);
}

// The asset editor can turn the animation off. The scene object must not start it again.
TEST(FrameByFrameAnimatorTests, ADisabledAnimationIsSavedWithTheRectangle)
{
    NX::SceneObj::RectangleAnimated rectangle;
    auto* animator = rectangle.addChildComponent<NX::Animation::FrameByFrameAnimator>();
    animator->addAnimation(MakeAnimation("idle"_atom));
    animator->startAnimation("idle"_atom);
    rectangle.setAnimationEnabled(false);

    NX::SceneObj::RectangleAnimated loaded;
    const auto json = rectangle.serialize();
    RResourceStream<RJsonResourceStream> stream(json);
    loaded.deserialize(stream);
    EXPECT_FALSE(loaded.isAnimationEnabled());

    loaded.applyTypeSpecificSceneData(nlohmann::json::object());
    EXPECT_FALSE(loaded.isAnimationEnabled());
    EXPECT_EQ(loaded.getPlayedAnimation(), nullptr);
}
