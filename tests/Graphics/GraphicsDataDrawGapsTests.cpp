// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// BaseGraphicsData must draw more than indexed triangle meshes: splines, trails, particle
// streams and procedural animation are plain vertex streams without an index buffer.

#include "Foundation/Configs.h"
#include "Graphics/GLContextTest.h"
#include "NxSubsystems/Graphics/Font.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxSubsystems/Graphics/ShaderManager.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "glm/gtc/matrix_transform.hpp"

#include <array>
#include <filesystem>
#include <vector>

namespace
{
    constexpr int kFrame = 64;

    class FrameCamera : public NX::OrthographicCamera
    {
    public:
        const glm::mat4& getMatrix() override
        {
            constexpr auto size = static_cast<float>(kFrame);
            _cachedCalculatedMatrix = glm::ortho(0.f, size, 0.f, size, -1.f, 1.f);
            return _cachedCalculatedMatrix;
        }
    };

    class GraphicsDataDrawGapsTests : public GLContextTest
    {
    protected:
        void SetUp() override
        {
            GLContextTest::SetUp();
            if (IsSkipped())
            {
                return;
            }
            NX::GetShaderManager().loadShaders(Foundation::Config::Path::shaders);
            _line = NX::GetShaderManager().getShaderProgram("line"_atom);
            ASSERT_NE(_line, nullptr);
            // Same vertex layout GameInstance::initializeShaders installs for "line".
            _line->setSetEventCallback(
                [](NX::ShaderProgram::Event event)
                {
                    if ((event & NX::ShaderProgram::Event::OnSetVertexBuffer) != 0)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
                    }
                });
            glViewport(0, 0, kFrame, kFrame);
        }

        void TearDown() override
        {
            const auto emptyDir = std::filesystem::temp_directory_path() / "nexium-no-shaders";
            std::filesystem::create_directories(emptyDir);
            NX::GetShaderManager().loadShaders(emptyDir); // frees programs with a live context
            GLContextTest::TearDown();
        }

        [[nodiscard]] static int countNonClearPixels()
        {
            std::array<unsigned char, static_cast<std::size_t>(kFrame) * kFrame * 4> pixels{};
            glFinish();
            glReadBuffer(GL_BACK);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, kFrame, kFrame, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            int count = 0;
            for (std::size_t i = 0; i < pixels.size(); i += 4)
            {
                count += (pixels[i] != 0 || pixels[i + 1] != 0 || pixels[i + 2] != 0) ? 1 : 0;
            }
            return count;
        }

        NX::ShaderProgram* _line = nullptr;
    };
} // namespace

TEST_F(GraphicsDataDrawGapsTests, AVertexStreamWithoutIndicesIsDrawable)
{
    // A spline is a polyline: N vertices drawn as GL_LINE_STRIP, re-uploaded as the curve
    // animates. The vertex count comes from the buffer size and the shader's layout.
    const std::vector<float> clipSpaceZigZag = {
        -0.9f, -0.9f, 0.f, //
        0.9f,  -0.9f, 0.f, //
        0.9f,  0.9f,  0.f, //
        -0.9f, 0.9f,  0.f, //
    };

    NX::BaseGraphicsData polyline;
    polyline.generate();
    polyline.setShader(_line);
    polyline.setVertexBuffer(clipSpaceZigZag, GL_DYNAMIC_DRAW);
    ASSERT_TRUE(polyline.isValid());

    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    _line->use();
    _line->setUniform("uProjAndView"_atom, glm::mat4(1.f));
    _line->setUniform("uColor"_atom, Core::NormColor4(1.f, 1.f, 0.f, 1.f));
    polyline.directDraw(GL_LINE_STRIP);

    EXPECT_GT(countNonClearPixels(), 0) << "vertex-only geometry is never drawn";
    polyline.clear();
}

TEST_F(GraphicsDataDrawGapsTests, VertexCountIsDeducedFromTheLayoutInAnyCallOrder)
{
    const std::vector<float> fourVertices(std::size_t{ 4 } * 3, 0.f);

    NX::BaseGraphicsData shaderFirst;
    shaderFirst.generate();
    shaderFirst.setShader(_line);
    shaderFirst.setVertexBuffer(fourVertices);
    EXPECT_EQ(shaderFirst.getVertexCount(), 4);

    NX::BaseGraphicsData bufferFirst;
    bufferFirst.generate();
    bufferFirst.setVertexBuffer(fourVertices);
    bufferFirst.setShader(_line);
    EXPECT_EQ(bufferFirst.getVertexCount(), 4);
}

TEST_F(GraphicsDataDrawGapsTests, AReservedStreamDrawsOnlyTheVerticesInUse)
{
    // Two triangles, left and right half of the frame; only the left one is in use.
    const std::vector<float> triangles = {
        -0.9f, -0.9f, 0.f, -0.1f, -0.9f, 0.f, -0.1f, 0.9f, 0.f, //
        0.1f,  -0.9f, 0.f, 0.9f,  -0.9f, 0.f, 0.9f,  0.9f, 0.f, //
    };

    NX::BaseGraphicsData stream;
    stream.generate();
    stream.setShader(_line);
    stream.reserveVertexBuffer(sizeof(float) * triangles.size(), GL_DYNAMIC_DRAW);
    EXPECT_EQ(stream.getVertexCount(), 0) << "reserved storage has no contents yet";
    stream.setVertexSubBuffer(0, triangles);

    const auto countPixelsWith = [&](GLsizei vertexCount)
    {
        stream.setVertexCount(vertexCount);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        _line->use();
        _line->setUniform("uProjAndView"_atom, glm::mat4(1.f));
        _line->setUniform("uColor"_atom, Core::NormColor4(1.f, 1.f, 0.f, 1.f));
        stream.directDraw(GL_TRIANGLES);
        return countNonClearPixels();
    };

    const int both = countPixelsWith(6);
    const int onlyLeft = countPixelsWith(3);
    EXPECT_GT(onlyLeft, 0);
    EXPECT_LT(onlyLeft, both);
    EXPECT_EQ(countPixelsWith(0), 0);

    // A full upload defines the count again.
    stream.setVertexBuffer(triangles);
    EXPECT_EQ(stream.getVertexCount(), 6);
}

TEST_F(GraphicsDataDrawGapsTests, CountsFollowAMoveAndAreResetByClear)
{
    NX::BaseGraphicsData source;
    source.generate();
    source.setShader(_line);
    source.setVertexBuffer(std::vector<float>(std::size_t{ 4 } * 3, 0.f));
    source.setIndexBuffer({ 0, 1, 2, 2, 3, 0 });

    NX::BaseGraphicsData target;
    target = std::move(source);
    EXPECT_EQ(target.getVertexCount(), 4);
    EXPECT_EQ(target.getIndexCount(), 6);
    EXPECT_EQ(target.getTriangleCount(), 2u);

    target.clear();
    EXPECT_EQ(target.getVertexCount(), 0);
    EXPECT_EQ(target.getIndexCount(), 0);
}

TEST_F(GraphicsDataDrawGapsTests, FaceDrawsTextThroughItsVertexStream)
{
    auto* text = NX::GetShaderManager().getShaderProgram("text"_atom);
    ASSERT_NE(text, nullptr);
    // Same vertex layout GameInstance::initializeShaders installs for "text".
    text->setSetEventCallback(
        [](NX::ShaderProgram::Event event)
        {
            if ((event & NX::ShaderProgram::Event::OnSetVertexBuffer) != 0)
            {
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
            }
        });

    NX::Graphics::Face face;
    face.setSourcePath("data/internal/fonts/Inter/Inter_18pt-Black.ttf");
    ASSERT_TRUE(face.generateFace(0));
    face.setPixelSize(22);
    ASSERT_TRUE(face.generateTextureASCIIGlyphs(text));

    FrameCamera camera;
    const auto countPixelsOf = [&](std::string_view string)
    {
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        face.drawText(string, glm::vec2(4.f, 20.f), camera);
        return countNonClearPixels();
    };

    const int oneGlyph = countPixelsOf("H");
    EXPECT_GT(oneGlyph, 0);
    EXPECT_GT(countPixelsOf("HH"), oneGlyph) << "every glyph must be drawn, not only the last";
    face.release();
}
