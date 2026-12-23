// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::World

#pragma once

#include "ApplicationIntegration.h"
#include "GameInstanceAccess.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "Platform/Input/Window.h"
#include "UserInterface.h"
#include "World.h"

#include <memory>

namespace NX
{
    class GameInstance : public Foundation::BaseLog, public Foundation::IDataIO
    {
    public:
        ENUM_CLASS();
        enum class RenderMode
        {
            GameOnly,
            Editor,
        };

    public:
        GameInstance(int argc, char** argv, std::filesystem::path projectWideAssetsPath);
        GameInstance(const GameInstance&) = delete;
        GameInstance(GameInstance&&) = delete;
        GameInstance& operator=(const GameInstance&) = delete;
        GameInstance& operator=(GameInstance&&) = delete;
        ~GameInstance() override = default;

        [[nodiscard]] spdlog::logger* getLogger() const override;
        [[nodiscard]] const char* getPrefix() const override { return "GameInstance"; }

        void initialize();

        void tick(float delta) { onTick(delta); }

        void updateViewport();

        void toggleRenderMode();

        void saveAllToCache(CacheWriteMode mode = CacheWriteMode::Explicit);

        void setApplicationIntegration(ApplicationIntegration* integration) noexcept;
        [[nodiscard]] ApplicationIntegration* getApplicationIntegration() const noexcept
        {
            return _applicationIntegration;
        }
        [[nodiscard]] bool isEditorMode() const noexcept;
        [[nodiscard]] bool isApplicationViewportFocused() const;
        [[nodiscard]] bool isApplicationViewportHovered() const;
        [[nodiscard]] Core::ISize2 getRenderSize() const;
        [[nodiscard]] float getTimeout() const noexcept { return _timeout; }

        [[nodiscard]] const std::filesystem::path& getProjectWideAssetsPath() const;

        void resetCamera();

        [[nodiscard]] Core::StringAtom getCacheHash() const override;

    public:
        World world;
        SceneManager scenes{ &world };
        AssetsManager assets;
        UserInterface userInterface;

        RenderMode renderMode = RenderMode::Editor;
        Platform::Window* window = nullptr;

    protected:
        virtual void onSaveAll() {}
        virtual void onTick(float delta) {}
        virtual void onLoadShaders() {}
        virtual void onLoadCoreResources() {}
        virtual void onInitializeReadCache() {}
        virtual void onPreInitialize() {}
        virtual void onPostInitialize() {}

    protected:
        Core::DelegateSubscriberPoolGuard _subscriptionPool;

    private:
        void loadCoreResources();
        void startUpReadCache();
        void initializeShaders();

    private:
        ApplicationIntegration* _applicationIntegration = nullptr;

        const std::filesystem::path _projectWideAssetsPath;

        // Timeout in seconds. 0 - no timeout
        float _timeout = 0;
    };

} // namespace NX

extern std::unique_ptr<NX::GameInstance> gGameInstance;

#include "GameInstance.generated.h" // added by the code generator. Better don't move it.
