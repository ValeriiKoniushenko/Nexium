// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Tests in this file document behaviour that the scene hierarchy promises; each comment explains
// why the asserted behaviour is the one a user of the engine relies on.

#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/Rectangle.h"
#include "NxWorld/Scene/SceneObjects/SceneObject.h"

#include "gtest/gtest.h"
#include <vector>

TEST(SceneHierarchyGaps, MovingOnlyAChildUpdatesItsModelMatrix)
{
    // Matrices are recalculated top-down from whoever calls tryToRecalculateMatrices() on the
    // root (Rectangle::onDraw, the gizmo, ...), and a clean root skips its subtree. Moving only a
    // child (properties window, gameplay code) must therefore mark its ancestors dirty as well,
    // or the child keeps its previous matrix.
    NX::SceneObject parent;
    parent.setPosition(NX::GPos3{ 100.f, 0.f, 0.f });
    auto* child = parent.addChildComponent<NX::SceneObj::Rectangle>();
    parent.tryToRecalculateMatrices();
    ASSERT_FLOAT_EQ(child->getModelMatrix()[3].x, 100.f);

    child->setPosition(NX::GPos3{ 10.f, 0.f, 0.f });
    parent.tryToRecalculateMatrices();

    EXPECT_FLOAT_EQ(child->getModelMatrix()[3].x, 110.f);
}

namespace
{
    class CountingDrawable : public NX::SceneObject
    {
    public:
        int draws = 0;
        std::vector<const NX::SceneObject*>* log = nullptr;

    protected:
        void onDraw(NX::BaseCamera&) override
        {
            ++draws;
            if (log)
            {
                log->push_back(this);
            }
        }
    };
} // namespace

TEST(SceneHierarchyGaps, DrawingAParentDrawsItsDrawableChildren)
{
    // The editor lets any SceneObject (Rectangle included) be attached as a child of another
    // scene object. Scene::directDraw iterates only top-level objects, so drawing a parent must
    // draw its enabled children as well, or a sprite parented to another object is invisible.
    NX::OrthographicCamera camera;
    NX::SceneObject parent;
    auto* child = parent.addChildComponent<CountingDrawable>();
    auto* grandChild = child->addChildComponent<CountingDrawable>();

    parent.draw(camera);

    EXPECT_EQ(child->draws, 1);
    EXPECT_EQ(grandChild->draws, 1);
}

TEST(SceneHierarchyGaps, DisabledChildIsNotDrawnEvenIfParentIs)
{
    // Counterpart of the test above: isEnabled() already gates SceneObject::draw for the object
    // itself; a child's own flag must gate the child.
    NX::OrthographicCamera camera;
    NX::SceneObject parent;
    auto* child = parent.addChildComponent<CountingDrawable>();
    child->setEnabled(false);

    parent.draw(camera);

    EXPECT_EQ(child->draws, 0);
}

TEST(SceneHierarchyGaps, DisabledParentHidesItsChildren)
{
    NX::OrthographicCamera camera;
    NX::SceneObject parent;
    auto* child = parent.addChildComponent<CountingDrawable>();
    parent.setEnabled(false);

    parent.draw(camera);

    EXPECT_EQ(child->draws, 0);
}

TEST(SceneHierarchyGaps, ChildrenAreDrawnAfterTheirParentInHierarchyOrder)
{
    NX::OrthographicCamera camera;
    std::vector<const NX::SceneObject*> drawn;
    CountingDrawable parent;
    auto* first = parent.addChildComponent<CountingDrawable>();
    auto* firstChild = first->addChildComponent<CountingDrawable>();
    auto* second = parent.addChildComponent<CountingDrawable>();
    for (auto* object : { &parent, first, firstChild, second })
    {
        object->log = &drawn;
    }

    parent.draw(camera);

    EXPECT_EQ(drawn, (std::vector<const NX::SceneObject*>{ &parent, first, firstChild, second }));
}

TEST(SceneHierarchyGaps, DrawingPlacesAChildAddedToAnAlreadyDrawnParent)
{
    // The parent's matrices are up to date after the first draw; adding a child must still make
    // the next one place that child relative to the parent.
    NX::OrthographicCamera camera;
    NX::SceneObject parent;
    parent.setPosition(NX::GPos3{ 100.f, 0.f, 0.f });
    parent.draw(camera);

    auto* child = parent.addChildComponent<CountingDrawable>();
    parent.draw(camera);

    EXPECT_FLOAT_EQ(child->getModelMatrix()[3].x, 100.f);
}

TEST(SceneHierarchyGaps, GlobalPositionFollowsTheParentsRotationAndScale)
{
    // A child at local (100, 0, 0) under a parent rotated 90 degrees around Z and scaled by 2 sits
    // at world (0, 200, 0): the global position has to agree with the model matrix (and the
    // rendered sprite), not add up the positions of the parent chain.
    NX::SceneObject parent;
    parent.setRotationZ(90.f);
    parent.setScale({ 2.f, 2.f, 1.f });
    auto* child = parent.addChildComponent<NX::SceneObj::Rectangle>();
    child->setPosition(NX::GPos3{ 100.f, 0.f, 0.f });
    parent.recalculateMatrices();

    const glm::vec3 fromMatrix = child->getModelMatrix()[3];
    const glm::vec3 reported = child->getGlobalPosition();
    EXPECT_NEAR(reported.x, fromMatrix.x, 1.e-3f);
    EXPECT_NEAR(reported.y, fromMatrix.y, 1.e-3f);
    EXPECT_NEAR(fromMatrix.y, 200.f, 1.e-3f); // sanity: the matrix really rotates and scales
}

TEST(SceneHierarchyGaps, GlobalPositionIsTheWorldPositionOfThePivot)
{
    NX::SceneObject root;
    root.setPosition(NX::GPos3{ 10.f, 20.f, 30.f });
    root.setRotation({ 20.f, 30.f, 40.f });
    root.setOrigin({ 5.f, 6.f, 7.f });
    auto* parent = root.addChildComponent<NX::SceneObject>();
    parent->setPosition(NX::GPos3{ 1.f, 2.f, 3.f });
    parent->setRotationX(50.f);
    parent->setScale({ 2.f, 3.f, 4.f });
    auto* child = parent->addChildComponent<NX::SceneObject>();
    child->setPosition(NX::GPos3{ 7.f, 8.f, 9.f });
    child->setOrigin({ 3.f, 2.f, 1.f });

    // Does not depend on the cached matrices being up to date.
    const glm::vec3 reported = child->getGlobalPosition();
    root.recalculateMatrices();

    const glm::vec3 pivot = child->getModelMatrix() * glm::vec4(child->getOrigin(), 1.f);
    EXPECT_NEAR(reported.x, pivot.x, 1.e-3f);
    EXPECT_NEAR(reported.y, pivot.y, 1.e-3f);
    EXPECT_NEAR(reported.z, pivot.z, 1.e-3f);
}

TEST(SceneHierarchyGaps, GlobalRotationComposesTheParentsRotation)
{
    // Euler angles of different axes do not add, so compare the resulting rotations.
    NX::SceneObject parent;
    parent.setRotation({ 0.f, 90.f, 30.f });
    auto* child = parent.addChildComponent<NX::SceneObject>();
    child->setRotation({ 45.f, 0.f, 10.f });
    parent.recalculateMatrices();

    NX::Transformable reported;
    reported.setRotation(child->getGlobalRotation());
    reported.recalculateMatrices();

    for (int column = 0; column < 3; ++column)
    {
        for (int row = 0; row < 3; ++row)
        {
            EXPECT_NEAR(reported.getModelMatrix()[column][row],
                        child->getModelMatrix()[column][row], 1.e-4f);
        }
    }
}

TEST(SceneHierarchyGaps, CameraFollowsTheParentsRotationAndScale)
{
    // Like Spectator -> camera: the view has to be taken from where the hierarchy puts the camera.
    NX::SceneObject spectator;
    spectator.setPosition(NX::GPos3{ 10.f, 0.f, 0.f });
    spectator.setRotationZ(90.f);
    spectator.setScale({ 2.f, 2.f, 1.f });
    auto* camera = spectator.addChildComponent<NX::OrthographicCamera>();
    camera->setPosition(NX::GPos3{ 100.f, 0.f, 0.f });

    camera->tryToRecalculateCameraMatrices();

    const glm::vec3 position = camera->getGlobalPosition();
    EXPECT_NEAR(position.x, 10.f, 1.e-3f);
    EXPECT_NEAR(position.y, 200.f, 1.e-3f);
    EXPECT_NEAR(camera->getGlobalRotation().z, 90.f, 1.e-3f);

    // The camera's position is the origin of the view space, and the view is not scaled.
    const glm::mat4& view = camera->getModelMatrix();
    EXPECT_NEAR(glm::length(glm::vec3(view * glm::vec4(position, 1.f))), 0.f, 1.e-3f);
    EXPECT_NEAR(glm::length(glm::vec3(view[0])), 1.f, 1.e-4f);
}

TEST(SceneHierarchyGaps, TurningTheSpectatorTurnsTheViewLikeTurningTheCamera)
{
    // Spectator3D yaws and pitches itself, also beyond 90 degrees, and its camera has to follow.
    NX::SceneObject spectator;
    spectator.setRotation({ 30.f, 135.f, 0.f });
    auto* child = spectator.addChildComponent<NX::PerspectiveCamera>();
    NX::PerspectiveCamera standalone;
    standalone.setRotation({ 30.f, 135.f, 0.f });

    child->tryToRecalculateCameraMatrices();
    standalone.tryToRecalculateCameraMatrices();

    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            EXPECT_NEAR(child->getModelMatrix()[column][row],
                        standalone.getModelMatrix()[column][row], 1.e-4f);
        }
    }
}
