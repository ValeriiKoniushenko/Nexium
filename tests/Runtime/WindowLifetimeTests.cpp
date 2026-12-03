// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Graphics/GLContextTest.h"
#include "NxWorld/Framework/InputSystem.h"
#include "Platform/Input/Window.h"

namespace
{
    class WindowLifetimeTests : public GLContextTest
    {
    };
} // namespace

TEST_F(WindowLifetimeTests, DestroyedWindowNoLongerSilencesInput)
{
    // A hidden window is never focused, so while it exists the input system is inactive.
    // Once it is destroyed there is no window left to be unfocused: input must be accepted
    // again instead of staying muted by a stale handle.
    auto& window = Platform::GetWindow();
    auto& input = NX::GetInputSystem();
    input.initialize(window);

    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    window.create("Nexium_Tests WindowLifetime"_atom, Core::ISize2{ 320, 240 });
    ASSERT_NE(window.getRawWindow(), nullptr);

    window.destroy();
    EXPECT_EQ(window.getRawWindow(), nullptr);

    input.resetInput();
    EXPECT_TRUE(input.isWindowActive());
}
