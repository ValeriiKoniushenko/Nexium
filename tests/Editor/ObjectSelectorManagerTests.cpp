// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/ObjectSelectorManager.h"
#include "NxWorld/Scene/SceneObjects/SceneObject.h"

#include "gtest/gtest.h"

namespace
{
    class ObjectSelectorManagerPickTests : public ::testing::Test
    {
    protected:
        NX::ObjectSelectorManager manager;
        NX::SceneObject::Ptr first = NX::SceneObject::Create();
        NX::SceneObject::Ptr second = NX::SceneObject::Create();
    };
} // namespace

TEST_F(ObjectSelectorManagerPickTests, PlainPickReplacesSelection)
{
    manager.pick(first.get(), false);
    manager.pick(second.get(), false);

    EXPECT_FALSE(manager.isSelected(first.get()));
    EXPECT_TRUE(manager.isSelected(second.get()));
    EXPECT_EQ(manager.getSelectedObjects().size(), 1U);
}

TEST_F(ObjectSelectorManagerPickTests, AdditivePickExtendsSelection)
{
    manager.pick(first.get(), false);
    manager.pick(second.get(), true);

    EXPECT_TRUE(manager.isSelected(first.get()));
    EXPECT_TRUE(manager.isSelected(second.get()));
    EXPECT_EQ(manager.getSelectedObjects().size(), 2U);
}

TEST_F(ObjectSelectorManagerPickTests, AdditivePickOnSelectedObjectDeselectsIt)
{
    manager.pick(first.get(), false);
    manager.pick(second.get(), true);
    manager.pick(first.get(), true);

    EXPECT_FALSE(manager.isSelected(first.get()));
    EXPECT_TRUE(manager.isSelected(second.get()));
}

TEST_F(ObjectSelectorManagerPickTests, PlainPickOnOneOfManyKeepsOnlyIt)
{
    manager.pick(first.get(), false);
    manager.pick(second.get(), true);
    manager.pick(first.get(), false);

    EXPECT_TRUE(manager.isSelected(first.get()));
    EXPECT_FALSE(manager.isSelected(second.get()));
}

TEST_F(ObjectSelectorManagerPickTests, NullPickIsIgnored)
{
    manager.pick(first.get(), false);
    manager.pick(nullptr, true);

    EXPECT_TRUE(manager.isSelected(first.get()));
    EXPECT_EQ(manager.getSelectedObjects().size(), 1U);
}
