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

#include "Core/Delegate.h"
#include "Core/IntrusivePtr.h"
#include "NxFundamental/Assets/ECSAsset.h"
#include "NxSubsystems/AssetsManager/FontFaceAsset.h"
#include "NxSubsystems/Graphics/Font.h"
#include "NxWorld/Assets/SkyboxAsset.h"
#include "NxWorld/Scene/LightningProps.h"
#include "NxWorld/Scene/SceneObjects/Grid/Grid.h"
#include "NxWorld/Scene/SceneObjects/SceneObject.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"
#include "RawBackend/Graphics/ModifiedValue.h"

#include <JustReflectMe/Adapter.h>
#include <filesystem>
#include <unordered_set>
#include <vector>

namespace NX
{
    class Actor;
    class BaseCamera;
    class SceneManager;

    CLASS();

    class Scene :
        public Foundation::IDataIO,
        public Foundation::BaseLog,
        public Core::IntrusiveRefCounter<Scene>
    {
        R_FRIEND(Scene);
        INTRUSIVE_PTR_ADAPTERS(Scene);

    public:
        using ObjectContainerT = std::vector<SceneObject::Ptr>;

        ENUM_CLASS();
        enum class PlayState
        {
            Stop,
            Play,
        };

    public:
        Scene() = default;
        ~Scene() override;
        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;
        Scene(Scene&&) = delete;
        Scene& operator=(Scene&&) = delete;

        void initialize();
        void deinitialize();

        [[nodiscard]] bool isInitialized() const noexcept { return _isInitialized; }

        [[nodiscard]] bool isActive() const noexcept { return _isActive; }

        // The camera this scene renders with. The scene owns this choice: it stays the same
        // while the scene is not current and does not depend on any world. Null when the scene
        // has no camera.
        [[nodiscard]] BaseCamera* getMainCamera() const noexcept;
        // Compares pointers only, so it is safe to call while `camera` is being destroyed.
        [[nodiscard]] bool isMainCamera(const BaseCamera* camera) const noexcept;
        // The camera must belong to one of the scene's objects; null clears the choice until
        // the scene picks a camera again (an object with a camera is added or the scene reloads).
        void setMainCamera(BaseCamera* camera);

        // The spectator that drives this scene's view and input; null when the scene has none.
        // Like the camera it is chosen by the scene, not by any world: the first spectator root
        // that is added, replaced when it is deleted or the scene reloads.
        [[nodiscard]] BaseSpectator* getSpectator() const noexcept;
        // The spectator must belong to one of the scene's objects; null clears the choice until
        // the scene picks a spectator again.
        void setSpectator(BaseSpectator* spectator);

        void tick(float timeDelta);

        void directDraw(NX::ShaderProgram* skyboxShader = nullptr,
                        NX::ShaderProgram* gridShader = nullptr);

        void setSceneName(Core::StringAtom name);

        [[nodiscard]] const Core::StringAtom& getSceneName() const noexcept;

        [[nodiscard]] const ObjectContainerT& getObjects() const noexcept { return _sceneObjects; }

        /// @brief Get the objects mutable container.
        /// @return The mutable container of objects.
        /// @warning Don't use this method to add or remove objects from the scene. Use the
        /// add*ObjectToScene or delete*FromScene methods instead.
        [[nodiscard]] ObjectContainerT& getObjects() noexcept { return _sceneObjects; }

        void setObjectsFromOtherScene(const Scene& otherScene);

        template<IsComponent T>
        [[nodiscard]] T::Ptr gerFirstOf();

        void tryAddUniqueObjectByName(SceneObject::Ptr object);
        void addObjectToScene(SceneObject::Ptr object);
        void addBlueprintObjectToScene(const Core::WeakData<ECSAsset>& asset,
                                       const Core::StringAtom& name);
        bool deleteFromScene(const Core::StringAtom& name);
        bool deleteFromScene(const BaseComponent* obj);
        bool deleteFromSceneOrFromObject(BaseComponent* obj);
        void duplicateSceneObject(const BaseComponent* obj);
        [[nodiscard]] Core::IntrusivePtr<SceneObject> find(const BaseComponent* obj);

        [[nodiscard]] nlohmann::json serialize() const;
        void deserialize(RResourceStream<RJsonResourceStream>& data);
        void deserialize();
        [[nodiscard]] std::filesystem::path getCacheDir() const override;
        [[nodiscard]] Core::StringAtom getCacheHash() const override;
        [[nodiscard]] spdlog::logger* getLogger() const override;

        [[nodiscard]] PlayState getCurrentPlayState() const noexcept;
        [[nodiscard]] bool isPlaying() const noexcept;
        void requestPlayState(PlayState newState);

        [[nodiscard]] std::filesystem::path getDataSourcePath() const;
        void setDataSourcePath(const std::filesystem::path& sourcePath);

        void activate();
        void deactivate();

    private:
        // Drops a main camera that is gone or no longer in the scene, then picks the first
        // camera found in the objects if there is none.
        void refreshMainCamera();
        // Same for the spectator.
        void refreshSpectator();
        void refreshSelections();
        void internal_addObjectToScene(SceneObject* object);
        void selectCameraFrom(SceneObject& object);
        void selectSpectatorFrom(SceneObject& object);
        [[nodiscard]] bool containsComponent(const BaseComponent* component) const;

    public:
        Grid grid;
        NXSkybox skybox;
        // Saved with the scene; a scene file without it keeps the defaults.
        LightningProps lightning;

        NXFFace nxFace;
        bool _isFaceRequested = false;

        Core::Delegate<void(SceneObject*)>::Ptr onObjectAdded
            = Core::Delegate<void(SceneObject*)>::Create();

    protected:
        ObjectContainerT _sceneObjects;

        FIELD();
        Core::StringAtom _sceneName = "Default";

        FIELD();
        std::unordered_set<RawBackend::GL::ModifiedValue> _drawModifiers;

    private:
        std::filesystem::path _dataSourcePath;

        // Holds a BaseCamera; the base type keeps Camera.h out of this header.
        Core::WeakPtr<BaseComponent> _mainCamera;

        Core::WeakPtr<BaseSpectator> _spectator;

        // TODO: get rid of it, deprecated
        std::vector<Actor*> _postDrawBuffer;

        uint32_t _uniqueCounterName = 0;
        bool _isInitialized = false;
        bool _isActive = false;

        PlayState _playState = PlayState::Stop;

        // Only the manager decides which scene is current, so only it activates scenes.
        friend class SceneManager;
    };

    template<IsComponent T>
    T::Ptr Scene::gerFirstOf()
    {
        for (auto&& obj : _sceneObjects)
        {
            if (auto t = DynamicCast<T>(obj))
            {
                return t;
            }
        }

        return nullptr;
    }

} // namespace NX

#include "Scene.generated.h"
