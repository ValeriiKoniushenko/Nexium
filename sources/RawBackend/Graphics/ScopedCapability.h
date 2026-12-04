// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::RawBackend::Graphics

#pragma once

#include "ModifiedValue.h"
#include "Platform/Graphics/Graphics.h"

#include <utility>

namespace RawBackend::GL
{

    /// Enables an OpenGL capability and disables it at the end of the scope.
    /// @code
    /// const RawBackend::GL::StateGuard depthTest{ GL_DEPTH_TEST };
    /// @endcode
    /// @warning The previous state is not restored: the capability always ends up disabled.
    /// Use it only for capabilities that are off by default (not for GL_BLEND, GL_CULL_FACE or
    /// GL_STENCIL_TEST, which Runtime keeps on), and don't nest guards for the same capability.
    /// Otherwise use RestoringStateGuard.
    class [[nodiscard]] StateGuard final
    {
    public:
        StateGuard() = default;
        explicit StateGuard(GLenum capability) noexcept { set(capability); }
        explicit StateGuard(ModifiedValue capability) noexcept
        {
            set(static_cast<GLenum>(capability));
        }
        ~StateGuard() noexcept { release(); }

        StateGuard(const StateGuard&) = delete;
        StateGuard& operator=(const StateGuard&) = delete;
        StateGuard(StateGuard&& other) noexcept
            : _capability(std::exchange(other._capability, GL_NONE))
        {
        }
        /// Releases the current capability and takes over the other's. If both guards hold the same
        /// one, it stays enabled.
        StateGuard& operator=(StateGuard&& other) noexcept
        {
            if (this != &other) [[likely]]
            {
                if (_capability != other._capability)
                {
                    release();
                }
                _capability = std::exchange(other._capability, GL_NONE);
            }
            return *this;
        }

        void set(ModifiedValue capability) { set(static_cast<GLenum>(capability)); }

        void set(GLenum capability)
        {
            release();
            _capability = capability;
            glEnable(_capability);
        }

        /// Disables the capability before the end of the scope. Later calls do nothing.
        void release() noexcept
        {
            if (_capability != GL_NONE)
            {
                glDisable(std::exchange(_capability, GL_NONE));
            }
        }

        /// Exchanges what the guards will disable. Doesn't change any GL state.
        friend void swap(StateGuard& a, StateGuard& b) noexcept
        {
            std::swap(a._capability, b._capability);
        }

    private:
        GLenum _capability = GL_NONE;
    };

    /// Sets an OpenGL capability and restores its previous state at the end of the scope.
    /// Works for any capability, whatever its default, and can be nested.
    /// @code
    /// const RawBackend::GL::RestoringStateGuard depthTest{ GL_DEPTH_TEST };
    /// const RawBackend::GL::RestoringStateGuard noCulling{ GL_CULL_FACE, false };
    /// @endcode
    /// @note Queries GL (glIsEnabled), so avoid it in per-object code. Prefer StateGuard for
    /// capabilities that are off by default.
    class [[nodiscard]] RestoringStateGuard final
    {
    public:
        /// @param enable State to set for the scope: true enables the capability, false disables
        /// it.
        explicit RestoringStateGuard(GLenum capability, bool enable = true) noexcept
            : _capability(capability),
              _wasEnabled(glIsEnabled(capability) == GL_TRUE)
        {
            set(enable);
        }
        ~RestoringStateGuard() noexcept { release(); }

        RestoringStateGuard(const RestoringStateGuard&) = delete;
        RestoringStateGuard& operator=(const RestoringStateGuard&) = delete;
        RestoringStateGuard(RestoringStateGuard&& other) noexcept
            : _capability(std::exchange(other._capability, GL_NONE)),
              _wasEnabled(other._wasEnabled)
        {
        }
        /// Restores the current capability and takes over the other's. If both guards hold the same
        /// one, its state doesn't change and this guard still restores the state it saved itself,
        /// so `other` must be the newer guard, e.g. a temporary.
        RestoringStateGuard& operator=(RestoringStateGuard&& other) noexcept
        {
            if (this != &other) [[likely]]
            {
                if (_capability != other._capability)
                {
                    release();
                    _wasEnabled = other._wasEnabled;
                }
                _capability = std::exchange(other._capability, GL_NONE);
            }
            return *this;
        }

        /// Restores the previous state before the end of the scope. Later calls do nothing.
        void release() noexcept
        {
            if (_capability != GL_NONE)
            {
                set(_wasEnabled);
                _capability = GL_NONE;
            }
        }

        /// Exchanges what the guards will restore. Doesn't change any GL state.
        friend void swap(RestoringStateGuard& a, RestoringStateGuard& b) noexcept
        {
            std::swap(a._capability, b._capability);
            std::swap(a._wasEnabled, b._wasEnabled);
        }

    private:
        void set(bool enable) const noexcept
        {
            enable ? glEnable(_capability) : glDisable(_capability);
        }

        GLenum _capability = GL_NONE;
        bool _wasEnabled = false;
    };

} // namespace RawBackend::GL
