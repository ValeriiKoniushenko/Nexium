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
#include "NxWorld/Entities/Camera/Camera.h"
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
    class SceneManager;

    CLASS();

    /// @brief A set of objects that are ticked, drawn, and saved together. SceneManager owns every
    /// scene and decides which one is current. World is its sibling: it holds no objects and no
    /// camera.
    ///
    /// Rules:
    /// - The scene owns its root objects, and every object owns its children. A root is always a
    ///   SceneObject.
    /// - The scene chooses its main camera, spectator camera, and spectator, but doesn't own them:
    ///   they belong to its objects. A choice is always explicit; the scene never makes one itself.
    /// - The scene draws only itself, through getActiveCamera(). Without that camera it draws
    ///   nothing, but it still ticks.
    /// - In the editor, a stopped scene ticks only its spectator. While it plays, and outside the
    ///   editor mode, every root ticks.
    /// - Objects of both origins can be mixed in one scene, but they are saved differently:
    ///   a) created from a C++ class: the whole component tree is saved;
    ///   b) created from a blueprint (a `.nx` asset): only the asset's path, the name, the
    ///      transform, and getTypeSpecificSceneDataAsJson() are saved. Other changes are lost on
    ///      reload.
    /// - An object doesn't have to be visible: one that doesn't override onDraw() is purely
    ///   logical (e.g. a trigger box).
    /// - Objects have no stable ID. To find a specific spawned object, combine conditions, e.g. its
    ///   name, its type, and something else. The name alone isn't reliable: a root added under a
    ///   taken name gets a numeric suffix, and a later setComponentName() isn't checked.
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

        // Camera

        /// The camera the game renders with: the scene's start view in a running game and while
        /// the scene is played in the editor. The scene owns this choice: it stays the same
        /// while the scene is not current and does not depend on any world. Null when none was
        /// chosen; the scene never picks one on its own.
        [[nodiscard]] BaseCamera* getMainCamera() const noexcept;
        /// The camera must belong to one of the scene's objects; null clears the choice. The
        /// choice is also cleared when its object is removed from the scene.
        void setMainCamera(BaseCamera* camera);

        [[nodiscard]] bool isMainCamera(const BaseCamera* camera) const noexcept;

        /// The camera the scene is edited through, the editor's view while the scene is stopped.
        /// Chosen explicitly like the main camera.
        [[nodiscard]] BaseCamera* getSpectatorCamera() const noexcept;
        /// The camera must belong to one of the scene's objects; null clears the choice. The
        /// choice is also cleared when its object is removed from the scene.
        void setSpectatorCamera(BaseCamera* camera);

        [[nodiscard]] bool isSpectatorCamera(const BaseCamera* camera) const noexcept;

        /// The camera the scene is drawn and picked with right now: the main camera in a game
        /// and while the scene is playing, the spectator camera while it is edited. It is
        /// never substituted: null when the camera that applies was not chosen.
        [[nodiscard]] BaseCamera* getActiveCamera() const noexcept;

        // Spectator

        /// The spectator that drives this scene's view and input; null when none was chosen.
        /// Like the camera it is chosen explicitly, never by any world and never automatically.
        [[nodiscard]] BaseSpectator* getSpectator() const noexcept;
        /// The spectator must belong to one of the scene's objects; null clears the choice. The
        /// choice is also cleared when its object is removed from the scene.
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

        // Working with objects
        template<IsComponent T>
        [[nodiscard]] T::Ptr getFirstOf();

        void tryAddUniqueObjectByName(SceneObject::Ptr object);
        void addObjectToScene(SceneObject::Ptr object);
        void addBlueprintObjectToScene(const Core::WeakData<ECSAsset>& asset,
                                       const Core::StringAtom& name);
        bool deleteFromScene(const Core::StringAtom& name);
        bool deleteFromScene(const BaseComponent* obj);
        bool deleteFromSceneOrFromObject(BaseComponent* obj);
        void duplicateSceneObject(const BaseComponent* obj);
        [[nodiscard]] SceneObject::Ptr findFirstOf(const BaseComponent* obj);
        [[nodiscard]] std::vector<SceneObject::Ptr> findAllOf(const BaseComponent* obj);

        void tryRenameSceneObject(BaseComponent* obj, const Core::StringAtom& newName);

        // Statuses
        [[nodiscard]] PlayState getCurrentPlayState() const noexcept;
        [[nodiscard]] bool isPlaying() const noexcept;
        /// Playing first saves the scene to its file, and stopping reloads that file, so whatever
        /// happened to the scene while it played is dropped. A scene that can't be saved stays
        /// stopped.
        void requestPlayState(PlayState newState);
        void togglePlayStopState();

        // Data source for de/serialization
        [[nodiscard]] std::filesystem::path getDataSourcePath() const;
        void setDataSourcePath(const std::filesystem::path& sourcePath);
        [[nodiscard]] nlohmann::json serialize() const;
        void deserialize(RResourceStream<RJsonResourceStream>& data);
        void deserialize();

        // Scene controls
        void activate();
        [[nodiscard]] bool isActive() const noexcept { return _isActive; }
        void deactivate();

        // The game's folder that scene files are loaded from and saved to.
        [[nodiscard]] static std::filesystem::path GetScenesDir();

        // Overrides/misc
        [[nodiscard]] std::filesystem::path getCacheDir() const override;
        [[nodiscard]] Core::StringAtom getCacheHash() const override;
        [[nodiscard]] spdlog::logger* getLogger() const override;

    private:
        // Clear the choices whose object is no longer in the scene.
        void refreshSpectator();
        void refreshSelections();
        void internal_addObjectToScene(SceneObject* object);
        [[nodiscard]] bool containsComponent(const BaseComponent* component) const;

        [[nodiscard]] bool saveThisSceneToFS();

    public:
        Grid grid;
        NXSkybox skybox;
        // Saved with the scene; a scene file without it keeps the defaults.
        LightningProps lightning;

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

        // Weak, because the scene's objects own them.
        Core::WeakPtr<BaseCamera> _mainCamera;
        Core::WeakPtr<BaseCamera> _spectatorCamera;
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
    T::Ptr Scene::getFirstOf()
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
