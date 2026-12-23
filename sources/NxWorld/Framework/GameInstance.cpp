// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "GameInstance.h"

#include "Core/Size.h"
#include "Foundation/Configs.h"
#include "Foundation/Debug/Latency.h"
#include "InputSystem.h"
#include "NxSubsystems/Graphics/ShaderManager.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimation.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/PrivateModuleInfo.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/Rectangle.h"
#include "Platform/Input/Glfw.h"
#include "Platform/Input/Window.h"
#include "spdlog/common.h"
#include "spdlog/spdlog.h"

std::unique_ptr<NX::GameInstance> gGameInstance = nullptr;

namespace NX
{

    World* GetWorld()
    {
        if (gGameInstance) [[likely]]
        {
            return &gGameInstance->world;
        }
        return nullptr;
    }

    AssetsManager* GetAssetsManager()
    {
        if (gGameInstance) [[likely]]
        {
            return &gGameInstance->assets;
        }
        return nullptr;
    }

    Scene* GetGameScene()
    {
        if (gGameInstance) [[likely]]
        {
            return gGameInstance->scenes.getCurrentScene();
        }
        return nullptr;
    }

    BaseCamera* GetCurrentCamera()
    {
        const auto* scene = GetGameScene();
        return scene ? scene->getActiveCamera() : nullptr;
    }

    SceneManager* GetSceneManager()
    {
        if (gGameInstance) [[likely]]
        {
            return &gGameInstance->scenes;
        }
        return nullptr;
    }

    bool IsEditorMode()
    {
        return gGameInstance && gGameInstance->renderMode == GameInstance::RenderMode::Editor;
    }

    void ResetCamera()
    {
        gGameInstance->resetCamera();
    }

    void SaveAllToCache()
    {
        gGameInstance->saveAllToCache();
    }

    GameInstance::GameInstance(int argc, char** argv, std::filesystem::path projectWideAssetsPath)
        : _projectWideAssetsPath(std::move(projectWideAssetsPath))
    {
        NX_LATENCY_POINT("Game start");

        if (argc == 1)
        {
            return;
        }

        if (argc == 3 && std::string(argv[1]) == "--timeout")
        {
            _timeout = std::stof(argv[2]);
        }
        else
        {
            const char* str
                = "Invalid arguments for the game instance. Expected: --timeout <timeout in s>";
            Assert(false, str);
            errorLog(str);
        }
    }

    spdlog::logger* GameInstance::getLogger() const
    {
        return NxWorld::getLogger();
    }

    void GameInstance::setApplicationIntegration(ApplicationIntegration* integration) noexcept
    {
        _applicationIntegration = integration;
        if (!integration && renderMode == RenderMode::Editor)
        {
            renderMode = RenderMode::GameOnly;
        }
    }

    bool GameInstance::isEditorMode() const noexcept
    {
        return renderMode == RenderMode::Editor && _applicationIntegration != nullptr;
    }

    bool GameInstance::isApplicationViewportFocused() const
    {
        return !isEditorMode() || _applicationIntegration->isViewportFocused();
    }

    bool GameInstance::isApplicationViewportHovered() const
    {
        return !isEditorMode() || _applicationIntegration->isViewportHovered();
    }

    Core::ISize2 GameInstance::getRenderSize() const
    {
        if (isEditorMode())
        {
            return _applicationIntegration->getRenderSize();
        }

        return window ? window->getSize() : Core::ISize2{};
    }

    void GameInstance::initialize()
    {
#ifdef NEXIUM_DEBUG
        spdlog::set_level(spdlog::level::debug);
#endif
        std::cout << std::fixed << std::setprecision(15);
        spdlog::set_pattern(Foundation::Config::spdlogPattern);

        NX_LATENCY_POINT("onPreInitialize");

        onPreInitialize();

        NX_LATENCY_POINT("Window creation");
        //-------------------- WINDOW ---------------------
        window = &Platform::GetWindow();
        window->create(Foundation::Config::defaultWindowName,
                       Foundation::Config::defaultWindowSize);
        GetInputSystem().initialize(*window);
        _subscriptionPool << window->onFramebufferResize->subscribeAndGetID([this](Core::ISize2)
                                                                            { updateViewport(); });

        NX_LATENCY_POINT("Assets manager");

        //-------------------- ASSETS MANAGER ---------------------
        GetAssetsManager()->registerNewAssetPath(_projectWideAssetsPath);
        GetAssetsManager()->initScanFileSystem();

        NX_LATENCY_POINT("Shader manager");

        //-------------------- SHADER MANAGER ---------------------
        GetShaderManager().loadShaders(Foundation::Config::Path::shaders);
        GetShaderManager().debugLog("Was loaded {} shaders."_f
                                    << GetShaderManager().countOfShaders());
        for (const auto& notLoadedShader : GetShaderManager().getFailedShaders())
        {
            GetShaderManager().criticalLog(
                "Shader '{}' found but not loaded. It contains some error[s]. See above in the log"_f
                << notLoadedShader);
        }
        initializeShaders();

        NX_LATENCY_POINT("ECS");

        //-------------------- ECS ---------------------
        if (_applicationIntegration)
        {
            _applicationIntegration->preInitialize();
        }
        GetGlobalComponentFactory().initializeTypeToTagMap();
        if (_applicationIntegration)
        {
            _applicationIntegration->initialize();
        }

        NX_LATENCY_POINT("Start up read cache");

        startUpReadCache();

        NX_LATENCY_POINT("Load core resources");

        loadCoreResources();

        NX_LATENCY_POINT("Post initialize");

        onPostInitialize();

        NX_LATENCY_POINT("Game instance initialized");
    }

    void GameInstance::startUpReadCache()
    {
        GetCacheSystem().tryRead(Platform::GetWindow());
        // The world holds the start scene, so it is read before the scenes are opened.
        GetCacheSystem().tryRead(*GetWorld());
        scenes.readFromCache();
        scenes.openStartScene();
        // Integrations restore their own state (e.g. editor tabs) on top of the loaded scenes.
        if (_applicationIntegration)
        {
            _applicationIntegration->readFromCache();
        }
        onInitializeReadCache();
    }

    void GameInstance::saveAllToCache(CacheWriteMode mode)
    {
        if (_applicationIntegration)
        {
            _applicationIntegration->writeToCache();
        }

        GetCacheSystem().write(*GetWorld(), mode);
        scenes.writeToCache(mode);
        GetCacheSystem().write(Platform::GetWindow(), mode);

        onSaveAll();
    }

    const std::filesystem::path& GameInstance::getProjectWideAssetsPath() const
    {
        return _projectWideAssetsPath;
    }

    void GameInstance::resetCamera()
    {
        if (auto* scene = scenes.getCurrentScene())
        {
            scene->setSpectatorCamera(nullptr);
        }
        if (_applicationIntegration)
        {
            _applicationIntegration->clearSceneRenderTarget();
        }
    }

    void GameInstance::updateViewport()
    {
        if (!isEditorMode())
        {
            window->updateViewport();
        }
        else
        {
            const auto size = _applicationIntegration->getRenderSize();
            glViewport(0, 0, size.width, size.height);
        }

        // Both choices can become the active one without a viewport update in between.
        if (const auto* scene = scenes.getCurrentScene())
        {
            for (auto* camera : { scene->getMainCamera(), scene->getSpectatorCamera() })
            {
                if (camera)
                {
                    camera->invalidateCameraMatrices();
                }
            }
        }
    }

    void GameInstance::toggleRenderMode()
    {
        using R = RenderMode;
        renderMode = renderMode == R::GameOnly && _applicationIntegration ? R::Editor : R::GameOnly;
        gGameInstance->updateViewport();
    }

    void GameInstance::initializeShaders()
    {
        if (auto* s = GetShaderManager().getShaderProgram("defaultTextured"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if (event & ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);

                        glEnableVertexAttribArray(1);
                        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                              reinterpret_cast<void*>(3 * sizeof(float)));

                        glEnableVertexAttribArray(2);
                        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                              reinterpret_cast<void*>(6 * sizeof(float)));
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("outline"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);

                        glEnableVertexAttribArray(1);
                        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                              reinterpret_cast<void*>(3 * sizeof(float)));
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("objectIdentifier"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("pickUpColorFiller"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);

                        glEnableVertexAttribArray(2);
                        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                              reinterpret_cast<void*>(6 * sizeof(float)));
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("skybox"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("2d_rect"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
                    }
                    else if ((event & ShaderProgram::Event::OnSetTextureVertexBuffer)
                             == ShaderProgram::Event::OnSetTextureVertexBuffer)
                    {
                        glEnableVertexAttribArray(1);
                        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("line"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("text"_atom); Verify(s))
        {
            s->setSetEventCallback(
                [](ShaderProgram::Event event)
                {
                    if ((event & ShaderProgram::Event::OnSetVertexBuffer)
                        == ShaderProgram::Event::OnSetVertexBuffer)
                    {
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
                    }
                });
        }

        if (auto* s = GetShaderManager().getShaderProgram("grid"_atom); Verify(s))
        {
            // Fake event to suprress debug tracker. This shader doesn't use any Vertex stuff. So,
            // it's totally safe.
            s->callSetEvent(ShaderProgram::Event::None);
        }

        if (auto* s = GetShaderManager().getShaderProgram("line"_atom); Verify(s))
        {
            // Fake event to suprress debug tracker. This shader doesn't use any Vertex stuff. So,
            // it's totally safe.
            s->callSetEvent(ShaderProgram::Event::None);
        }

        onLoadShaders();
    }

    Core::StringAtom GameInstance::getCacheHash() const
    {
        return "GameInstance"_atom;
    }

    void GameInstance::loadCoreResources()
    {
        GetAssetsManager()->generateTextureAtlas(Foundation::Config::Path::images / "atlas");
        GetAssetsManager()->generateTextureAtlas("santa_walk"_atom, Foundation::Config::Path::images
                                                                        / "Santa/Santa_Walk");
        GetAssetsManager()->generateTextureAtlas(
            "player_walk"_atom, Foundation::Config::Path::images / "Player_SpriteSheet");
        onLoadCoreResources();
    }
} // namespace NX
