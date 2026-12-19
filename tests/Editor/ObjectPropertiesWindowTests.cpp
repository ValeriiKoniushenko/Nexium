// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/Windows/ObjectPropertiesWindow.h"
#include "EditorWindowFixture.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"

#include "gtest/gtest.h"
#include <string>
#include <utility>

namespace
{
    constexpr GLuint gVaoId = 1111;
    constexpr GLuint gVboId = 2222;
    constexpr GLuint gEboId = 3333;
    constexpr GLuint gTextureId = 4444;

    void APIENTRY fakeGenVertexArrays(GLsizei /*count*/, GLuint* ids)
    {
        *ids = gVaoId;
    }

    /// generate() asks for the vertex buffer first.
    GLuint nextBufferId = gVboId;
    void APIENTRY fakeGenBuffers(GLsizei /*count*/, GLuint* ids)
    {
        *ids = std::exchange(nextBufferId, gEboId);
    }

    void APIENTRY fakeGenTextures(GLsizei /*count*/, GLuint* ids)
    {
        *ids = gTextureId;
    }

    void APIENTRY fakeDelete(GLsizei /*count*/, const GLuint* /*ids*/)
    {
    }

    class TestObjectPropertiesWindow : public NX::ObjectPropertiesWindowEWC
    {
    public:
        using ObjectPropertiesWindowEWC::createGui;
        using ObjectPropertiesWindowEWC::onClose;
        using ObjectPropertiesWindowEWC::tryDrawInterleavedGraphicsData;
    };

    /// Replaces the OpenGL functions that create and delete objects, so no GL context is needed.
    class ObjectPropertiesWindowTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            nextBufferId = gVboId;
            _genVertexArrays = std::exchange(glad_glGenVertexArrays, &fakeGenVertexArrays);
            _genBuffers = std::exchange(glad_glGenBuffers, &fakeGenBuffers);
            _genTextures = std::exchange(glad_glGenTextures, &fakeGenTextures);
            _deleteVertexArrays = std::exchange(glad_glDeleteVertexArrays, &fakeDelete);
            _deleteBuffers = std::exchange(glad_glDeleteBuffers, &fakeDelete);
            _deleteTextures = std::exchange(glad_glDeleteTextures, &fakeDelete);
        }

        void TearDown() override
        {
            glad_glGenVertexArrays = _genVertexArrays;
            glad_glGenBuffers = _genBuffers;
            glad_glGenTextures = _genTextures;
            glad_glDeleteVertexArrays = _deleteVertexArrays;
            glad_glDeleteBuffers = _deleteBuffers;
            glad_glDeleteTextures = _deleteTextures;
            EditorWindowTest::TearDown();
        }

    private:
        PFNGLGENVERTEXARRAYSPROC _genVertexArrays = nullptr;
        PFNGLGENBUFFERSPROC _genBuffers = nullptr;
        PFNGLGENTEXTURESPROC _genTextures = nullptr;
        PFNGLDELETEVERTEXARRAYSPROC _deleteVertexArrays = nullptr;
        PFNGLDELETEBUFFERSPROC _deleteBuffers = nullptr;
        PFNGLDELETETEXTURESPROC _deleteTextures = nullptr;
    };

    TEST_F(ObjectPropertiesWindowTests, EveryGraphicsIdIsShownInItsOwnRow)
    {
        NX::ShaderProgram shader;
        NX::InterleavedGraphicsData data;
        data.generate();
        data.setShader(&shader, true);
        TestObjectPropertiesWindow window;
        window.createGui();

        ImGui::SetNextWindowSize(glm::vec2(600, 500));
        ImGui::Begin("Properties");
        ImGui::LogToBuffer();
        window.tryDrawInterleavedGraphicsData(&data);
        const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::End();
        window.onClose();

        const auto shownIn = [&text](const std::string& label)
        {
            const auto begin = text.find(label);
            const auto end = text.find("ID", begin + label.size());
            return begin == std::string::npos ? "" : text.substr(begin, end - begin);
        };
        EXPECT_TRUE(shownIn("VBO ID").contains(std::to_string(gVboId))) << text;
        EXPECT_TRUE(shownIn("VAO ID").contains(std::to_string(gVaoId))) << text;
        EXPECT_TRUE(shownIn("EBO ID").contains(std::to_string(gEboId))) << text;
        EXPECT_TRUE(shownIn("Texture ID").contains(std::to_string(gTextureId))) << text;
    }
} // namespace
