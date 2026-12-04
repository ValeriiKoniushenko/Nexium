// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "RawBackend/Graphics/ModifiedValue.h"
#include "RawBackend/Graphics/ScopedCapability.h"

#include "gtest/gtest.h"
#include <set>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    using RawBackend::GL::RestoringStateGuard;
    using RawBackend::GL::StateGuard;

    static_assert(!std::is_convertible_v<GLenum, StateGuard>);
    static_assert(!std::is_copy_constructible_v<StateGuard>);
    static_assert(!std::is_copy_assignable_v<StateGuard>);
    static_assert(std::is_nothrow_move_constructible_v<StateGuard>);
    static_assert(std::is_nothrow_move_assignable_v<StateGuard>);

    static_assert(!std::is_convertible_v<GLenum, RestoringStateGuard>);
    static_assert(!std::is_copy_constructible_v<RestoringStateGuard>);
    static_assert(!std::is_copy_assignable_v<RestoringStateGuard>);
    static_assert(std::is_nothrow_move_constructible_v<RestoringStateGuard>);
    static_assert(std::is_nothrow_move_assignable_v<RestoringStateGuard>);

    enum class Call
    {
        Enable,
        Disable,
    };

    using CallLog = std::vector<std::pair<Call, GLenum>>;

    CallLog calls;
    std::set<GLenum> enabledCapabilities;

    void APIENTRY recordEnable(GLenum capability)
    {
        calls.emplace_back(Call::Enable, capability);
        enabledCapabilities.insert(capability);
    }

    void APIENTRY recordDisable(GLenum capability)
    {
        calls.emplace_back(Call::Disable, capability);
        enabledCapabilities.erase(capability);
    }

    GLboolean APIENTRY fakeIsEnabled(GLenum capability)
    {
        return enabledCapabilities.contains(capability) ? GL_TRUE : GL_FALSE;
    }

    /// Replaces glad's function pointers with recorders, so the tests need no GL context and
    /// also run in headless CI.
    class ScopedCapabilityTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            calls.clear();
            _enable = std::exchange(glad_glEnable, &recordEnable);
            _disable = std::exchange(glad_glDisable, &recordDisable);
            _isEnabled = std::exchange(glad_glIsEnabled, &fakeIsEnabled);
            enabledCapabilities.clear();
        }

        void TearDown() override
        {
            glad_glEnable = _enable;
            glad_glDisable = _disable;
            glad_glIsEnabled = _isEnabled;
        }

    private:
        PFNGLENABLEPROC _enable = nullptr;
        PFNGLDISABLEPROC _disable = nullptr;
        PFNGLISENABLEDPROC _isEnabled = nullptr;
    };
} // namespace

TEST_F(ScopedCapabilityTests, EnablesForTheScopeAndDisablesAtItsEnd)
{
    {
        const StateGuard guard{ GL_DEPTH_TEST };
        EXPECT_EQ(calls, (CallLog{ { Call::Enable, GL_DEPTH_TEST } }));
    }

    EXPECT_EQ(calls,
              (CallLog{ { Call::Enable, GL_DEPTH_TEST }, { Call::Disable, GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, DisablesOnEarlyReturn)
{
    const auto draw = [](bool hasCamera)
    {
        const StateGuard guard{ GL_DEPTH_TEST };
        if (!hasCamera)
        {
            return;
        }
        calls.clear(); // Must not be reached.
    };

    draw(false);

    EXPECT_EQ(calls,
              (CallLog{ { Call::Enable, GL_DEPTH_TEST }, { Call::Disable, GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, ReleaseDisablesImmediatelyAndOnlyOnce)
{
    const CallLog expected{ { Call::Enable, GL_DEPTH_TEST }, { Call::Disable, GL_DEPTH_TEST } };
    {
        StateGuard guard{ GL_DEPTH_TEST };
        guard.release();
        EXPECT_EQ(calls, expected);

        guard.release();
        EXPECT_EQ(calls, expected);
    }

    // The destructor must not disable a capability someone else may have enabled since.
    EXPECT_EQ(calls, expected);
}

TEST_F(ScopedCapabilityTests, GuardsForDifferentCapabilitiesAreIndependent)
{
    {
        const StateGuard depth{ GL_DEPTH_TEST };
        {
            const StateGuard scissor{ GL_SCISSOR_TEST };
        }
        EXPECT_EQ(calls, (CallLog{ { Call::Enable, GL_DEPTH_TEST },
                                   { Call::Enable, GL_SCISSOR_TEST },
                                   { Call::Disable, GL_SCISSOR_TEST } }));
    }

    ASSERT_EQ(calls.size(), 4u);
    EXPECT_EQ(calls.back(), (std::pair{ Call::Disable, GLenum{ GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, SwapExchangesCapabilitiesWithoutTouchingGLState)
{
    StateGuard first{ GL_DEPTH_TEST };
    StateGuard second{ GL_SCISSOR_TEST };
    calls.clear();

    swap(first, second);
    EXPECT_TRUE(calls.empty());

    first.release();
    EXPECT_EQ(calls, (CallLog{ { Call::Disable, GL_SCISSOR_TEST } }));
}

TEST_F(ScopedCapabilityTests, RestoringGuardDisablesACapabilityThatWasOff)
{
    {
        const RestoringStateGuard guard{ GL_DEPTH_TEST };
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    }

    EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
}

TEST_F(ScopedCapabilityTests, RestoringGuardKeepsACapabilityThatWasOn)
{
    glEnable(GL_BLEND);
    {
        const RestoringStateGuard guard{ GL_BLEND };
        EXPECT_TRUE(glIsEnabled(GL_BLEND));
    }

    EXPECT_TRUE(glIsEnabled(GL_BLEND));
}

TEST_F(ScopedCapabilityTests, RestoringGuardCanDisableTemporarily)
{
    glEnable(GL_CULL_FACE);
    {
        const RestoringStateGuard guard{ GL_CULL_FACE, false };
        EXPECT_FALSE(glIsEnabled(GL_CULL_FACE));
    }

    EXPECT_TRUE(glIsEnabled(GL_CULL_FACE));
}

TEST_F(ScopedCapabilityTests, RestoringGuardsForTheSameCapabilityCanBeNested)
{
    {
        const RestoringStateGuard outer{ GL_DEPTH_TEST };
        {
            const RestoringStateGuard inner{ GL_DEPTH_TEST };
        }
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    }

    EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
}

TEST_F(ScopedCapabilityTests, RestoringGuardReleaseRestoresImmediatelyAndOnlyOnce)
{
    {
        RestoringStateGuard guard{ GL_DEPTH_TEST };
        guard.release();
        EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));

        glEnable(GL_DEPTH_TEST); // Someone else's change, which the guard must leave alone.
        guard.release();
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    }

    EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
}

TEST_F(ScopedCapabilityTests, RestoringGuardSwapExchangesCapabilityAndPreviousState)
{
    glEnable(GL_BLEND);
    RestoringStateGuard depth{ GL_DEPTH_TEST };   // Was off.
    RestoringStateGuard blend{ GL_BLEND, false }; // Was on.
    calls.clear();

    swap(depth, blend);
    EXPECT_TRUE(calls.empty());

    depth.release();
    EXPECT_EQ(calls, (CallLog{ { Call::Enable, GL_BLEND } }));

    blend.release();
    EXPECT_EQ(calls, (CallLog{ { Call::Enable, GL_BLEND }, { Call::Disable, GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, SetEnabledSwitchesTheCapability)
{
    RawBackend::GL::SetEnabled(RawBackend::GL::ModifiedValue::DepthTest, true);
    RawBackend::GL::SetEnabled(RawBackend::GL::ModifiedValue::DepthTest, false);

    EXPECT_EQ(calls,
              (CallLog{ { Call::Enable, GL_DEPTH_TEST }, { Call::Disable, GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, SetEnabledIgnoresNone)
{
    // glEnable(0) and glDisable(0) raise GL_INVALID_ENUM.
    RawBackend::GL::SetEnabled(RawBackend::GL::ModifiedValue::None, true);
    RawBackend::GL::SetEnabled(RawBackend::GL::ModifiedValue::None, false);

    EXPECT_TRUE(calls.empty());
}

TEST_F(ScopedCapabilityTests, MoveConstructionTransfersOwnership)
{
    {
        StateGuard source{ GL_DEPTH_TEST };
        {
            const StateGuard target{ std::move(source) };
            EXPECT_EQ(calls, (CallLog{ { Call::Enable, GL_DEPTH_TEST } }));
        }
        EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
    }

    // The moved-from guard must not disable anything.
    EXPECT_EQ(calls,
              (CallLog{ { Call::Enable, GL_DEPTH_TEST }, { Call::Disable, GL_DEPTH_TEST } }));
}

TEST_F(ScopedCapabilityTests, MoveAssignmentReleasesTheOldCapability)
{
    {
        StateGuard guard{ GL_DEPTH_TEST };
        guard = StateGuard{ GL_SCISSOR_TEST };
        EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
        EXPECT_TRUE(glIsEnabled(GL_SCISSOR_TEST));
    }

    EXPECT_FALSE(glIsEnabled(GL_SCISSOR_TEST));
}

TEST_F(ScopedCapabilityTests, MoveAssignmentKeepsASharedCapabilityEnabled)
{
    {
        StateGuard guard{ GL_DEPTH_TEST };
        guard = StateGuard{ GL_DEPTH_TEST };
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    }

    EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
}

TEST_F(ScopedCapabilityTests, SetReplacesTheCapability)
{
    {
        StateGuard guard;
        EXPECT_TRUE(calls.empty());

        guard.set(GL_DEPTH_TEST);
        guard.set(GL_SCISSOR_TEST);
        EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
        EXPECT_TRUE(glIsEnabled(GL_SCISSOR_TEST));
    }

    EXPECT_FALSE(glIsEnabled(GL_SCISSOR_TEST));
}

TEST_F(ScopedCapabilityTests, GuardsSurviveVectorReallocation)
{
    {
        std::vector<StateGuard> guards;
        for (const GLenum capability :
             { GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_DITHER, GL_MULTISAMPLE })
        {
            guards.emplace_back(capability);
        }
        EXPECT_EQ(calls.size(), 4u); // Only the enables.
        EXPECT_EQ(enabledCapabilities.size(), 4u);
    }

    EXPECT_TRUE(enabledCapabilities.empty());
}

TEST_F(ScopedCapabilityTests, RestoringGuardMoveConstructionTransfersOwnership)
{
    glEnable(GL_BLEND);
    {
        RestoringStateGuard source{ GL_BLEND, false };
        {
            const RestoringStateGuard target{ std::move(source) };
            EXPECT_FALSE(glIsEnabled(GL_BLEND));
        }
        EXPECT_TRUE(glIsEnabled(GL_BLEND));

        glDisable(GL_BLEND); // The moved-from guard must leave this alone.
    }

    EXPECT_FALSE(glIsEnabled(GL_BLEND));
}

TEST_F(ScopedCapabilityTests, RestoringGuardMoveAssignmentRestoresTheOldCapability)
{
    glEnable(GL_BLEND);
    {
        RestoringStateGuard guard{ GL_BLEND, false };
        guard = RestoringStateGuard{ GL_DEPTH_TEST };
        EXPECT_TRUE(glIsEnabled(GL_BLEND));
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    }

    EXPECT_TRUE(glIsEnabled(GL_BLEND));
    EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
}

TEST_F(ScopedCapabilityTests, RestoringGuardMoveAssignmentKeepsTheOriginalStateOfASharedCapability)
{
    glEnable(GL_BLEND);
    {
        RestoringStateGuard guard{ GL_BLEND, false };
        guard = RestoringStateGuard{ GL_BLEND, false };
        EXPECT_FALSE(glIsEnabled(GL_BLEND));
    }

    EXPECT_TRUE(glIsEnabled(GL_BLEND));
}
