// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Scene-level drawing behaviour that the renderer does not deliver yet. These tests need a
// real GL context (Scene::directDraw lazily builds its font face and shaders), so they run on
// the GLContextTest fixture and are skipped on headless machines. Expected to FAIL until the
// documented behaviour exists; the comments say why it is the behaviour a game relies on.

#include "Foundation/Configs.h"
#include "Graphics/GLContextTest.h"
#include "NxSubsystems/Graphics/ShaderManager.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "Runtime/SceneFilesGuard.h"
#include "glm/gtc/matrix_transform.hpp"

#include <array>
#include <filesystem>
#include <memory>

namespace
{
    constexpr int kFrame = 64;
    constexpr std::size_t kFrameBytes = static_cast<std::size_t>(kFrame) * kFrame * 4;
    /// Offset of the RGBA pixel in the middle of the frame.
    constexpr std::size_t kCentre
        = (static_cast<std::size_t>(kFrame) / 2 * kFrame + kFrame / 2) * 4;

    class DrawTestCamera : public NX::OrthographicCamera
    {
    public:
        const glm::mat4& getMatrix() override
        {
            _cachedProjMatrix = glm::ortho(0.f, static_cast<float>(kFrame), 0.f,
                                           static_cast<float>(kFrame), 0.1f, 10000.f);
            _cachedModelMatrix = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, -1000.f));
            _cachedCalculatedMatrix = _cachedProjMatrix * _cachedModelMatrix;
            return _cachedCalculatedMatrix;
        }
    };

    /// Fills the frame with one colour at the object's z.
    class ColouredQuad : public NX::SceneObject
    {
    public:
        ColouredQuad() = default;
        ColouredQuad(const ColouredQuad&) = delete;
        ColouredQuad(ColouredQuad&&) = delete;
        ColouredQuad& operator=(const ColouredQuad&) = delete;
        ColouredQuad& operator=(ColouredQuad&&) = delete;
        ~ColouredQuad() override
        {
            glDeleteVertexArrays(1, &_vao);
            glDeleteProgram(_program);
        }

        glm::vec3 colour{ 0.f };

    protected:
        void onDraw(NX::BaseCamera& camera) override
        {
            if (_program == 0)
            {
                createProgram();
            }
            const glm::mat4 mvp = camera.getMatrix() * getModelMatrix();
            glUseProgram(_program);
            glUniformMatrix4fv(0, 1, GL_FALSE, &mvp[0][0]);
            glUniform3fv(1, 1, &colour[0]);
            glBindVertexArray(_vao);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }

    private:
        void createProgram()
        {
            constexpr const char* vertex = R"(#version 450 core
                layout(location = 0) uniform mat4 uMvp;
                void main()
                {
                    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 64.0;
                    gl_Position = uMvp * vec4(corner, 0.0, 1.0);
                })";
            constexpr const char* fragment = R"(#version 450 core
                layout(location = 1) uniform vec3 uColour;
                out vec4 FragColor;
                void main() { FragColor = vec4(uColour, 1.0); })";

            _program = glCreateProgram();
            for (const auto& [type, source] : {
                     std::pair{ GL_VERTEX_SHADER, vertex },
                     std::pair{ GL_FRAGMENT_SHADER, fragment },
                 })
            {
                const GLuint shader = glCreateShader(type);
                glShaderSource(shader, 1, &source, nullptr);
                glCompileShader(shader);
                glAttachShader(_program, shader);
                glDeleteShader(shader);
            }
            glLinkProgram(_program);
            GLint isLinked = GL_FALSE;
            glGetProgramiv(_program, GL_LINK_STATUS, &isLinked);
            ASSERT_EQ(isLinked, GL_TRUE);
            glGenVertexArrays(1, &_vao);
        }

        GLuint _program = 0;
        GLuint _vao = 0;
    };

    class SceneDrawGapsTests : public GLContextTest
    {
    protected:
        void SetUp() override
        {
            GLContextTest::SetUp();
            if (IsSkipped())
            {
                return;
            }
            gGameInstance = std::make_unique<NX::GameInstance>(1, _arguments.data(),
                                                               Foundation::Config::Path::data);
            NX::GetShaderManager().loadShaders(Foundation::Config::Path::shaders);
            // Same vertex layout GameInstance::initializeShaders installs for the text shader.
            if (auto* text = NX::GetShaderManager().getShaderProgram("text"_atom))
            {
                text->setSetEventCallback(
                    [](NX::ShaderProgram::Event event)
                    {
                        if ((event & NX::ShaderProgram::Event::OnSetVertexBuffer) != 0)
                        {
                            glEnableVertexAttribArray(0);
                            glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                                                  nullptr);
                        }
                    });
            }
            _manager = std::make_unique<NX::SceneManager>(&gGameInstance->world);
            _scene = &_manager->createNewScene();
            // Like Spectator -> camera in real scenes: the camera is a child component.
            auto cameraHolder = NX::SceneObject::Create();
            auto* camera = cameraHolder->addChildComponent<DrawTestCamera>();
            _scene->addObjectToScene(std::move(cameraHolder));
            _scene->setMainCamera(camera);
            ASSERT_TRUE(_manager->setCurrentScene(_scene));
            ASSERT_NE(_scene->getMainCamera(), nullptr);
            glViewport(0, 0, kFrame, kFrame);
        }

        void TearDown() override
        {
            // Free every GL object while the context still exists.
            _manager.reset();
            gGameInstance.reset();
            const auto emptyDir = std::filesystem::temp_directory_path() / "nexium-no-shaders";
            std::filesystem::create_directories(emptyDir);
            NX::GetShaderManager().loadShaders(emptyDir);
            GLContextTest::TearDown();
        }

        using Pixels = std::array<unsigned char, kFrameBytes>;

        static void clear()
        {
            glClearColor(0.1f, 0.2f, 0.3f, 1.f);
            glClear(GLbitfield{ GL_COLOR_BUFFER_BIT } | GLbitfield{ GL_DEPTH_BUFFER_BIT }
                    | GLbitfield{ GL_STENCIL_BUFFER_BIT });
        }

        void draw()
        {
            clear();
            _scene->directDraw(nullptr, nullptr);
            glFinish();
        }

        [[nodiscard]] static Pixels readPixels()
        {
            Pixels pixels{};
            glReadBuffer(GL_BACK);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, kFrame, kFrame, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            return pixels;
        }

        // Pixels that differ from what a bare clear produces (read back, so no rounding games).
        [[nodiscard]] static int countPixelsDifferentFromClearColour()
        {
            const Pixels drawn = readPixels();
            clear();
            glFinish();
            const Pixels cleared = readPixels();
            int different = 0;
            for (std::size_t i = 0; i < drawn.size(); i += 4)
            {
                different += (drawn[i] != cleared[i] || drawn[i + 1] != cleared[i + 1]
                              || drawn[i + 2] != cleared[i + 2])
                                 ? 1
                                 : 0;
            }
            return different;
        }

        std::array<char, 13> _executableName{ "Nexium_Tests" };
        std::array<char*, 1> _arguments{ _executableName.data() };
        SceneFilesGuard _sceneFiles;
        std::unique_ptr<NX::SceneManager> _manager;
        NX::Scene* _scene = nullptr;
    };
} // namespace

TEST_F(SceneDrawGapsTests, ASceneWithoutDrawableObjectsRendersNothing)
{
    // Scene::directDraw unconditionally draws the string "Hello world" at the world origin
    // (a text-feature leftover), in game builds as well as in the editor. A scene that
    // contains only a camera must leave the framebuffer at the clear colour; anything else is
    // content the game author never placed.
    draw();

    EXPECT_EQ(countPixelsDifferentFromClearColour(), 0);
}

TEST_F(SceneDrawGapsTests, AChildCoversItsParentAtTheSameDepth)
{
    // A child's z is relative to its parent, so by default both have the same depth. With the
    // depth test on, GL's default GL_LESS would reject the child.
    auto* parent = new ColouredQuad;
    parent->colour = { 1.f, 0.f, 0.f };
    auto* child = parent->addChildComponent<ColouredQuad>();
    child->colour = { 0.f, 1.f, 0.f };
    _scene->addObjectToScene(NX::SceneObject::Ptr(parent));

    draw();

    const Pixels pixels = readPixels();
    EXPECT_EQ(pixels[kCentre], 0);
    EXPECT_EQ(pixels[kCentre + 1], 255);
}

TEST_F(SceneDrawGapsTests, ACloserObjectStaysVisibleWhateverTheDrawOrder)
{
    auto* front = new ColouredQuad;
    front->colour = { 1.f, 0.f, 0.f };
    front->setPosition(NX::GPos3{ 0.f, 0.f, 5.f });
    auto* back = new ColouredQuad;
    back->colour = { 0.f, 1.f, 0.f };
    _scene->addObjectToScene(NX::SceneObject::Ptr(front));
    _scene->addObjectToScene(NX::SceneObject::Ptr(back));

    draw();

    const Pixels pixels = readPixels();
    EXPECT_EQ(pixels[kCentre], 255);
    EXPECT_EQ(pixels[kCentre + 1], 0);
}
