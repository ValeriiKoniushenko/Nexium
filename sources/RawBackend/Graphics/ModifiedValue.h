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

#include "JustReflectMe/Adapter.h"
#include "Platform/Graphics/Graphics.h"

namespace RawBackend::GL
{
    /// OpenGL capabilities that can be switched with glEnable/glDisable.
    ENUM_CLASS();
    enum class ModifiedValue : GLenum
    {
        None = 0,
        Blend = GL_BLEND,
        CullFace = GL_CULL_FACE,
        DepthTest = GL_DEPTH_TEST,
        Dither = GL_DITHER,
        PolygonOffsetFill = GL_POLYGON_OFFSET_FILL,
        PolygonOffsetLine = GL_POLYGON_OFFSET_LINE,
        PolygonOffsetPoint = GL_POLYGON_OFFSET_POINT,
        PrimitiveRestart = GL_PRIMITIVE_RESTART,
        PrimitiveRestartFixedIndex = GL_PRIMITIVE_RESTART_FIXED_INDEX,
        RasterizerDiscard = GL_RASTERIZER_DISCARD,
        SampleAlphaToCoverage = GL_SAMPLE_ALPHA_TO_COVERAGE,
        SampleAlphaToOne = GL_SAMPLE_ALPHA_TO_ONE,
        SampleCoverage = GL_SAMPLE_COVERAGE,
        SampleMask = GL_SAMPLE_MASK,
        ScissorTest = GL_SCISSOR_TEST,
        StencilTest = GL_STENCIL_TEST,
        Multisample = GL_MULTISAMPLE,
        FramebufferSrgb = GL_FRAMEBUFFER_SRGB,
        ProgramPointSize = GL_PROGRAM_POINT_SIZE,
    };

    /// Enables or disables the capability. ModifiedValue::None is ignored.
    inline void SetEnabled(ModifiedValue value, bool enable) noexcept
    {
        if (value == ModifiedValue::None)
        {
            return;
        }

        if (enable)
        {
            glEnable(static_cast<GLenum>(value));
        }
        else
        {
            glDisable(static_cast<GLenum>(value));
        }
    }
} // namespace RawBackend::GL

#include "ModifiedValue.generated.h" // added by the code generator. Better don't move it.
