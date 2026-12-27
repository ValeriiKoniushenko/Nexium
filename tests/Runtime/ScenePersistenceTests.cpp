// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GameEditor.h"
#include "Editor/Windows/Scenes/SceneTabs/SceneTabsCache.h"
#include "Foundation/Configs.h"
#include "NxFundamental/ResourceManagement/AtomicFile.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/ApplicationIntegration.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManagerSaver.h"
#include "Runtime/SceneFilesGuard.h"

#include "gtest/gtest.h"
#include <chrono>
#include <fstream>
#include <optional>

namespace
{
    class EditorViewport : public NX::ApplicationIntegration
    {
    public:
        void preInitialize() override {}
        void initialize() override {}
        void readFromCache() override {}
        void writeToCache() override {}
        void tick(float) override {}
        void updateSceneInteraction(NX::Scene&) override {}
        [[nodiscard]] bool isViewportFocused() const override { return true; }
        [[nodiscard]] bool isViewportHovered() const override { return true; }
        void beforeSceneDraw() override {}
        void afterSceneDraw() override {}
        void clearSceneRenderTarget() override {}
        [[nodiscard]] Core::ISize2 getRenderSize() const override
        {
            return Core::ISize2{ 800, 600 };
        }
    };

    class ScenePersistenceTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            char executable[] = "Nexium_Tests";
            char* arguments[] = { executable };
            gGameInstance = std::make_unique<NX::GameInstance>(1, arguments);
            root
                = std::filesystem::temp_directory_path()
                  / ("nexium_scene_tests_"
                     + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(root);
        }

        void TearDown() override
        {
            gGameInstance.reset();
            for (const auto& [path, contents] : savedFiles)
            {
                if (contents)
                {
                    NX::WriteFileAtomically(path, *contents);
                }
                else
                {
                    std::filesystem::remove(path);
                }
            }
            std::filesystem::remove_all(root);
        }

        Core::StringAtom makeAsset()
        {
            const NX::SceneObject object("Template"_atom);
            const auto path = root / "object.nx";
            const nlohmann::json data = {
                { "type", NX::SceneObject::componentType },
                { "name", "Template" },
                { "tags", "WorldObject" },
                { "data", object.serialize() },
            };
            std::ofstream(path) << data.dump();
            gGameInstance->assets.registerNewAssetPath(root);
            gGameInstance->assets.initScanFileSystem();
            return Core::StringAtom::Intern(
                std::filesystem::relative(path, Foundation::Config::Path::projectAbsPath)
                    .generic_string());
        }

        void preserveFile(const std::filesystem::path& path)
        {
            std::optional<std::string> contents;
            if (std::filesystem::exists(path))
            {
                std::ifstream file(path, std::ios::binary);
                contents = std::string(std::istreambuf_iterator<char>(file),
                                       std::istreambuf_iterator<char>());
            }
            savedFiles.emplace_back(path, std::move(contents));
        }

        [[nodiscard]] static std::string readFile(const std::filesystem::path& path)
        {
            std::ifstream file(path, std::ios::binary);
            return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
        }

        [[nodiscard]] static std::filesystem::path sceneFile(const std::string& name)
        {
            return Foundation::Config::Path::gameAssetsPath / "scenes" / (name + ".json");
        }

        // Unique per test run, so it never matches a real scene file.
        [[nodiscard]] std::string uniqueName(const std::string& suffix) const
        {
            return root.filename().generic_string() + "_" + suffix;
        }

        SceneFilesGuard sceneFiles;
        std::filesystem::path root;
        std::vector<std::pair<std::filesystem::path, std::optional<std::string>>> savedFiles;
    };
} // namespace

TEST_F(ScenePersistenceTest, NewScenesSkipNamesOfUnloadedSceneFiles)
{
    NX::SceneManager manager;
    const auto unloaded = sceneFile("Scene_1");
    preserveFile(unloaded);
    std::filesystem::create_directories(unloaded.parent_path());
    NX::WriteFileAtomically(unloaded, "unloaded scene");

    const auto& added = manager.createNewScene();

    EXPECT_NE(added.getSceneName(), "Scene_1"_atom);
    EXPECT_EQ(readFile(unloaded), "unloaded scene");
    EXPECT_TRUE(std::filesystem::exists(sceneFile(added.getSceneName().toStdString())));
}

TEST_F(ScenePersistenceTest, RenameDoesNotReplaceUnloadedSceneFiles)
{
    NX::SceneManager manager;
    auto& added = manager.createNewScene();
    const auto oldName = added.getSceneName();
    const auto taken = uniqueName("Taken");
    const auto unloaded = sceneFile(taken);
    preserveFile(unloaded);
    NX::WriteFileAtomically(unloaded, "unloaded scene");

    EXPECT_FALSE(manager.renameScene(&added, Core::StringAtom::Intern(taken)));

    EXPECT_EQ(added.getSceneName(), oldName);
    EXPECT_EQ(readFile(unloaded), "unloaded scene");
    EXPECT_TRUE(std::filesystem::exists(sceneFile(oldName.toStdString())));
}

TEST_F(ScenePersistenceTest, SceneWithoutOwnFileNeverDeletesTheFileMatchingItsName)
{
    const auto name = Core::StringAtom::Intern(uniqueName("Unloaded"));
    const auto unloaded = sceneFile(name.toStdString());
    preserveFile(unloaded);
    NX::WriteFileAtomically(unloaded, "unloaded scene");
    {
        // Mirrors the placeholder scene kept after a failed import.
        NX::SceneManager manager;
        auto* placeholder = manager.getCurrentScene();
        placeholder->setSceneName(name);
        ASSERT_TRUE(
            manager.renameScene(placeholder, Core::StringAtom::Intern(uniqueName("Renamed"))));
        EXPECT_EQ(readFile(unloaded), "unloaded scene");
    }
    {
        NX::SceneManager manager;
        auto* placeholder = manager.getCurrentScene();
        placeholder->setSceneName(name);
        manager.createNewScene();
        ASSERT_TRUE(manager.removeScene(placeholder));
        EXPECT_EQ(readFile(unloaded), "unloaded scene");
    }
}

TEST_F(ScenePersistenceTest, RenameMovesOwnedSceneFileIncludingToTheSamePath)
{
    NX::SceneManager manager;
    auto& added = manager.createNewScene();
    const auto oldFile = sceneFile(added.getSceneName().toStdString());
    const auto spaced = uniqueName("Main Menu");
    const auto underscored = uniqueName("Main_Menu");

    ASSERT_TRUE(manager.renameScene(&added, Core::StringAtom::Intern(spaced)));
    EXPECT_FALSE(std::filesystem::exists(oldFile));
    EXPECT_TRUE(std::filesystem::exists(sceneFile(underscored)));

    // Both names share one file, which already belongs to this scene.
    ASSERT_TRUE(manager.renameScene(&added, Core::StringAtom::Intern(underscored)));
    EXPECT_TRUE(std::filesystem::exists(sceneFile(underscored)));
}

TEST_F(ScenePersistenceTest, AssetInstanceNamesAndTransformsSurviveRepeatedLoading)
{
    const auto asset = makeAsset();
    NX::Scene source;
    for (const auto& name : { "First"_atom, "Second"_atom })
    {
        auto object = NX::SceneObject::Create();
        object->setComponentName(name);
        object->_setReferencedAsset(asset);
        object->setPosition({ 12.f, 34.f, 0.f });
        source.addObjectToScene(object);
    }
    auto data = RResourceStream<RJsonResourceStream>(source.serialize());
    NX::Scene restored;
    restored.addObjectToScene(NX::SceneObject::Create());
    restored.deserialize(data);
    restored.deserialize(data);
    ASSERT_EQ(restored.getObjects().size(), 2u);
    EXPECT_EQ(restored.getObjects()[0]->getComponentName(), "First"_atom);
    EXPECT_EQ(restored.getObjects()[1]->getComponentName(), "Second"_atom);
    EXPECT_EQ(restored.getObjects()[1]->getPosition(), glm::vec3(12.f, 34.f, 0.f));
}

TEST_F(ScenePersistenceTest, InlineObjectsPreserveTheirComponentTrees)
{
    NX::Scene source;
    auto object = NX::SceneObject::Create();
    object->setComponentName("Inline"_atom);
    object->addChildComponent<NX::SceneObject>("Child"_atom)->disable();
    source.addObjectToScene(object);
    auto data = RResourceStream<RJsonResourceStream>(source.serialize());
    NX::Scene restored;
    restored.deserialize(data);
    ASSERT_EQ(restored.getObjects().size(), 1u);
    EXPECT_EQ(restored.getObjects()[0]->serialize(), object->serialize());
    EXPECT_FALSE(restored.getObjects()[0]->hasReferencedAsset());
}

TEST_F(ScenePersistenceTest, InvalidLoadPreservesExistingScene)
{
    NX::Scene source;
    auto object = NX::SceneObject::Create();
    object->setComponentName("Kept"_atom);
    source.addObjectToScene(object);
    auto json = source.serialize();
    json["_sceneName"] = "Do not apply";
    json["sceneObjects"].push_back(json["sceneObjects"][0]);
    json["sceneObjects"][1]["componentData"]["_type"] = "UnregisteredSceneObject";
    auto data = RResourceStream<RJsonResourceStream>(json);
    EXPECT_THROW(source.deserialize(data), std::runtime_error);
    EXPECT_EQ(source.getSceneName(), "Default"_atom);
    ASSERT_EQ(source.getObjects().size(), 1u);
    EXPECT_EQ(source.getObjects()[0].get(), object.get());
}

TEST_F(ScenePersistenceTest, ReadsLegacyAssetsAndRejectsFutureVersions)
{
    const auto asset = makeAsset();
    auto object = NX::SceneObject::Create();
    object->setComponentName("Legacy"_atom);
    object->_setReferencedAsset(asset);
    nlohmann::json json
        = { { "_sceneName", "LegacyScene" }, { "sceneObjects", { object->getSceneState() } } };
    NX::Scene restored;
    auto legacy = RResourceStream<RJsonResourceStream>(json);
    restored.deserialize(legacy);
    ASSERT_EQ(restored.getObjects().size(), 1u);
    EXPECT_EQ(restored.getObjects()[0]->getComponentName(), "Legacy"_atom);
    json["formatVersion"] = 999;
    auto future = RResourceStream<RJsonResourceStream>(json);
    EXPECT_THROW(restored.deserialize(future), std::runtime_error);
    EXPECT_EQ(restored.getObjects().size(), 1u);
}

TEST_F(ScenePersistenceTest, EmptyDocumentReplacesSceneAndMalformedDocumentDoesNot)
{
    NX::Scene scene;
    scene.addObjectToScene(NX::SceneObject::Create());
    auto invalid = RResourceStream<RJsonResourceStream>(nlohmann::json::object());
    EXPECT_THROW(scene.deserialize(invalid), std::runtime_error);
    ASSERT_EQ(scene.getObjects().size(), 1u);
    NX::Scene empty;
    auto data = RResourceStream<RJsonResourceStream>(empty.serialize());
    scene.deserialize(data);
    EXPECT_TRUE(scene.getObjects().empty());
}

TEST_F(ScenePersistenceTest, SceneFilesPreserveObjectsInClosedScenes)
{
    NX::SceneManager manager;
    auto* initial = manager.getCurrentScene();
    auto object = NX::SceneObject::Create();
    object->setComponentName("Retained"_atom);
    object->setPosition({ 12.f, 34.f, 0.f });
    initial->addObjectToScene(object);
    auto& added = manager.createNewScene();
    manager.setCurrentScene(&added);
    ASSERT_TRUE(manager.closeScene(initial));
    const auto tabs = NX::SceneTabsCache(manager).serialize();
    EXPECT_FALSE(tabs.contains("scenes"));
    EXPECT_EQ(tabs.at("current"), added.getSceneName().c_str());
    for (const auto& scene : manager.getScenes())
    {
        std::ofstream(root / (std::string(scene->getSceneName().c_str()) + ".json"))
            << scene->serialize().dump();
    }
    NX::SceneManager restored;
    restored.importScenes(root);
    NX::SceneTabsCache(restored).deserialize(tabs);
    auto* closed = restored.getScene("Default"_atom);
    ASSERT_NE(closed, nullptr);
    EXPECT_FALSE(restored.isSceneOpen(closed));
    EXPECT_FALSE(closed->isInitialized());
    ASSERT_EQ(closed->getObjects().size(), 1);
    EXPECT_EQ(closed->getObjects()[0]->getComponentName(), "Retained"_atom);
    EXPECT_EQ(closed->getObjects()[0]->getPosition(), glm::vec3(12.f, 34.f, 0.f));
    EXPECT_FALSE(closed->getObjects()[0]->isInitialized());
    ASSERT_TRUE(restored.setCurrentScene(closed));
    EXPECT_TRUE(closed->isInitialized());
    EXPECT_TRUE(closed->getObjects()[0]->isInitialized());
    EXPECT_EQ(restored.getCurrentScene(), closed);
}

TEST_F(ScenePersistenceTest, ImportSkipsBrokenSceneFilesWithoutDeletingAnything)
{
    const NX::Scene first;
    NX::Scene second;
    second.setSceneName("Another"_atom);
    std::ofstream(root / "Default.json") << first.serialize().dump();
    std::ofstream(root / "Another.json") << second.serialize().dump();
    NX::SceneManager manager;
    manager.importScenes(root);
    EXPECT_EQ(manager.getScenes().size(), 2);
    EXPECT_NE(manager.getScene("Default"_atom), nullptr);
    EXPECT_NE(manager.getScene("Another"_atom), nullptr);
    EXPECT_TRUE(std::filesystem::exists(root / "Default.json"));
    EXPECT_TRUE(std::filesystem::exists(root / "Another.json"));
    EXPECT_FALSE(manager.hasImportError());
    std::ofstream(root / "Broken.json") << "invalid JSON";
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_TRUE(manager.hasImportError());
    EXPECT_EQ(manager.getSkippedSceneFiles(), std::vector{ root / "Broken.json" });
    EXPECT_EQ(manager.getScenes().size(), 2);
    EXPECT_NE(manager.getScene("Default"_atom), nullptr);
    EXPECT_NE(manager.getScene("Another"_atom), nullptr);
    EXPECT_TRUE(std::filesystem::exists(root / "Broken.json"));
}

TEST_F(ScenePersistenceTest, OnlyBrokenSceneFilesKeepTheCurrentScenes)
{
    std::ofstream(root / "Broken.json") << "invalid JSON";
    NX::SceneManager manager;
    auto* current = manager.getCurrentScene();
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_TRUE(manager.hasImportError());
    EXPECT_EQ(manager.getCurrentScene(), current);
}

TEST_F(ScenePersistenceTest, MissingSceneReferencesDoNotDiscardLoadedScenes)
{
    NX::SceneManager manager;
    auto* initial = manager.getCurrentScene();
    const nlohmann::json tabs = {
        { "formatVersion", 1 },
        { "open", { "DeletedScene", "Default" } },
        { "current", "DeletedScene" },
    };
    NX::SceneTabsCache(manager).deserialize(tabs);
    EXPECT_EQ(manager.getCurrentScene(), initial);
    ASSERT_EQ(manager.getOpenScenes().size(), 1u);
    EXPECT_EQ(manager.getOpenScenes().front(), initial);
}

TEST_F(ScenePersistenceTest, RestoringTabsSelectsTheStartSceneEvenWhenAllTabsAreOpen)
{
    NX::World world;
    NX::SceneManager manager{ &world };
    auto* first = manager.getCurrentScene();
    auto& start = manager.createNewScene();
    auto& last = manager.createNewScene();
    world.startScene = start.getSceneName();
    const auto tabs = nlohmann::json{
        { "formatVersion", 1 },
        {
            "open",
            {
                first->getSceneName().c_str(),
                start.getSceneName().c_str(),
                last.getSceneName().c_str(),
            },
        },
        { "current", last.getSceneName().c_str() },
    };

    NX::SceneTabsCache(manager).deserialize(tabs);

    EXPECT_EQ(manager.getCurrentScene(), &start);
    EXPECT_EQ(manager.getOpenScenes(), (std::vector<NX::Scene*>{ first, &start, &last }));
}

TEST_F(ScenePersistenceTest, RestoringTabsOpensTheStartSceneWhenItWasClosed)
{
    NX::World world;
    NX::SceneManager manager{ &world };
    auto* first = manager.getCurrentScene();
    auto& start = manager.createNewScene();
    world.startScene = start.getSceneName();
    const auto tabs = nlohmann::json{
        { "formatVersion", 1 },
        { "open", { first->getSceneName().c_str() } },
        { "current", first->getSceneName().c_str() },
    };

    NX::SceneTabsCache(manager).deserialize(tabs);

    EXPECT_EQ(manager.getCurrentScene(), &start);
    EXPECT_TRUE(manager.isSceneOpen(first));
    EXPECT_TRUE(manager.isSceneOpen(&start));
}

TEST_F(ScenePersistenceTest, RestoringTabsKeepsRememberedSelectionWithoutStartScene)
{
    NX::World world;
    NX::SceneManager manager{ &world };
    auto* first = manager.getCurrentScene();
    auto& last = manager.createNewScene();
    world.startScene = "missing"_atom;
    const auto tabs = nlohmann::json{
        { "formatVersion", 1 },
        {
            "open",
            { first->getSceneName().c_str(), last.getSceneName().c_str() },
        },
        { "current", last.getSceneName().c_str() },
    };

    NX::SceneTabsCache(manager).deserialize(tabs);

    EXPECT_EQ(manager.getCurrentScene(), &last);
}

TEST_F(ScenePersistenceTest, MalformedTabsPreserveCurrentSession)
{
    NX::SceneManager manager;
    auto* initial = manager.getCurrentScene();
    const nlohmann::json tabs
        = { { "formatVersion", 1 }, { "open", { "Default", 42 } }, { "current", "Default" } };
    EXPECT_THROW(NX::SceneTabsCache(manager).deserialize(tabs), std::exception);
    EXPECT_EQ(manager.getCurrentScene(), initial);
    EXPECT_EQ(manager.getOpenScenes().size(), 1u);
}

TEST_F(ScenePersistenceTest, RestoringTabsClosesAndReopensSceneComponents)
{
    NX::SceneManager manager;
    auto* initial = manager.getCurrentScene();
    auto object = NX::SceneObject::Create();
    initial->addObjectToScene(object);
    auto& added = manager.createNewScene();
    ASSERT_TRUE(manager.setCurrentScene(&added));
    const auto tabs = nlohmann::json{
        { "formatVersion", 1 },
        { "open", { added.getSceneName().c_str() } },
        { "current", added.getSceneName().c_str() },
    };
    NX::SceneTabsCache(manager).deserialize(tabs);
    EXPECT_FALSE(initial->isInitialized());
    EXPECT_FALSE(object->isInitialized());
    EXPECT_TRUE(added.isInitialized());
    ASSERT_TRUE(manager.setCurrentScene(initial));
    EXPECT_TRUE(initial->isInitialized());
    EXPECT_TRUE(object->isInitialized());
}

TEST_F(ScenePersistenceTest, StreamAndJsonRestoreTheSameTabs)
{
    NX::SceneManager fromJson;
    NX::SceneManager fromStream;
    auto& jsonScene = fromJson.createNewScene();
    auto& streamScene = fromStream.createNewScene();
    // The second manager cannot take the first one's file, so align the names in memory.
    streamScene.setSceneName(jsonScene.getSceneName());
    const nlohmann::json tabs = {
        { "formatVersion", 1 },
        { "open", { jsonScene.getSceneName().c_str() } },
        { "current", jsonScene.getSceneName().c_str() },
    };
    NX::SceneTabsCache(fromJson).deserialize(tabs);
    auto stream = RResourceStream<RJsonResourceStream>(tabs);
    NX::SceneTabsCache(fromStream).deserialize(stream);
    EXPECT_EQ(NX::SceneTabsCache(fromJson).serialize(), tabs);
    EXPECT_EQ(NX::SceneTabsCache(fromStream).serialize(), NX::SceneTabsCache(fromJson).serialize());
    EXPECT_FALSE(fromJson.getScene("Default"_atom)->isInitialized());
    EXPECT_FALSE(fromStream.getScene("Default"_atom)->isInitialized());
    EXPECT_TRUE(jsonScene.isInitialized());
    EXPECT_TRUE(streamScene.isInitialized());
}

TEST_F(ScenePersistenceTest, SceneOwnsCameraSelectionWithoutGameInstanceInitialization)
{
    auto& manager = gGameInstance->scenes;
    auto* initial = manager.getCurrentScene();
    auto first = NX::SceneObject::Create();
    auto* firstCamera = first->addChildComponent<NX::OrthographicCamera>("FirstCamera"_atom);
    initial->addObjectToScene(first);
    // The scene never picks a camera on its own.
    EXPECT_EQ(NX::GetCurrentCamera(), nullptr);
    initial->setMainCamera(firstCamera);
    EXPECT_EQ(NX::GetCurrentCamera(), firstCamera);

    auto& next = manager.createNewScene();
    auto second = NX::SceneObject::Create();
    auto* secondCamera = second->addChildComponent<NX::OrthographicCamera>("SecondCamera"_atom);
    next.addObjectToScene(second);
    next.setMainCamera(secondCamera);
    EXPECT_EQ(NX::GetCurrentCamera(), firstCamera);
    EXPECT_EQ(next.getMainCamera(), secondCamera);
    ASSERT_TRUE(manager.setCurrentScene(&next));
    EXPECT_EQ(NX::GetCurrentCamera(), secondCamera);
    ASSERT_TRUE(manager.removeScene(&next));
    EXPECT_EQ(NX::GetCurrentCamera(), firstCamera);
}

TEST_F(ScenePersistenceTest, ReloadingCurrentSceneRestoresTheSavedCameraFromTheNewObjects)
{
    auto* scene = gGameInstance->scenes.getCurrentScene();
    auto original = NX::SceneObject::Create();
    auto* oldCamera = original->addChildComponent<NX::OrthographicCamera>("OriginalCamera"_atom);
    scene->addObjectToScene(original);
    scene->setMainCamera(oldCamera);
    ASSERT_EQ(scene->getMainCamera(), oldCamera);
    const auto saved = scene->serialize();
    auto stream = RResourceStream<RJsonResourceStream>(saved);
    scene->deserialize(stream);
    ASSERT_NE(scene->getMainCamera(), nullptr);
    EXPECT_NE(scene->getMainCamera(), oldCamera);
    EXPECT_EQ(scene->getMainCamera(),
              scene->getObjects().front()->findFirstChildOf<NX::OrthographicCamera>());

    auto empty = RResourceStream<RJsonResourceStream>(NX::Scene{}.serialize());
    scene->deserialize(empty);
    EXPECT_EQ(scene->getMainCamera(), nullptr);
}

TEST_F(ScenePersistenceTest, MainAndSpectatorCamerasAreSeparateChoicesAndBothPersist)
{
    auto* scene = gGameInstance->scenes.getCurrentScene();
    auto first = NX::SceneObject::Create();
    auto* mainCamera = first->addChildComponent<NX::OrthographicCamera>("MainCamera"_atom);
    auto second = NX::SceneObject::Create();
    auto* spectatorCamera
        = second->addChildComponent<NX::OrthographicCamera>("SpectatorCamera"_atom);
    scene->addObjectToScene(first);
    scene->addObjectToScene(second);

    scene->setMainCamera(mainCamera);
    EXPECT_EQ(scene->getSpectatorCamera(), nullptr);
    scene->setSpectatorCamera(spectatorCamera);
    EXPECT_EQ(scene->getMainCamera(), mainCamera);
    EXPECT_TRUE(scene->isMainCamera(mainCamera));
    EXPECT_FALSE(scene->isMainCamera(spectatorCamera));

    const auto saved = scene->serialize();
    auto stream = RResourceStream<RJsonResourceStream>(saved);
    scene->deserialize(stream);
    EXPECT_EQ(scene->getMainCamera()->getComponentName(), "MainCamera"_atom);
    EXPECT_EQ(scene->getSpectatorCamera()->getComponentName(), "SpectatorCamera"_atom);

    // Removing one choice's object leaves the other.
    ASSERT_TRUE(scene->deleteFromScene(scene->getObjects().front().get()));
    EXPECT_EQ(scene->getMainCamera(), nullptr);
    EXPECT_NE(scene->getSpectatorCamera(), nullptr);
}

TEST_F(ScenePersistenceTest, SceneSavedBeforeTheSpectatorCameraViewsThroughTheMainOne)
{
    auto* scene = gGameInstance->scenes.getCurrentScene();
    auto object = NX::SceneObject::Create();
    auto* camera = object->addChildComponent<NX::OrthographicCamera>("OnlyCamera"_atom);
    scene->addObjectToScene(object);
    scene->setMainCamera(camera);
    scene->setSpectatorCamera(camera);

    auto legacy = scene->serialize();
    ASSERT_TRUE(legacy.contains("spectatorCameraRef"));
    legacy.erase("spectatorCameraRef");
    auto stream = RResourceStream<RJsonResourceStream>(legacy);
    scene->deserialize(stream);

    ASSERT_NE(scene->getMainCamera(), nullptr);
    EXPECT_EQ(scene->getSpectatorCamera(), scene->getMainCamera());
}

TEST_F(ScenePersistenceTest, ActiveCameraIsTheMainOneUnlessAnEditorIsEditingTheScene)
{
    EditorViewport viewport;
    auto* scene = gGameInstance->scenes.getCurrentScene();
    auto first = NX::SceneObject::Create();
    auto* mainCamera = first->addChildComponent<NX::OrthographicCamera>("MainCamera"_atom);
    auto second = NX::SceneObject::Create();
    auto* spectatorCamera
        = second->addChildComponent<NX::OrthographicCamera>("SpectatorCamera"_atom);
    scene->addObjectToScene(first);
    scene->addObjectToScene(second);
    EXPECT_EQ(scene->getActiveCamera(), nullptr);
    scene->setMainCamera(mainCamera);
    scene->setSpectatorCamera(spectatorCamera);

    // A game without an editor.
    EXPECT_EQ(scene->getActiveCamera(), mainCamera);
    EXPECT_EQ(NX::GetCurrentCamera(), mainCamera);

    gGameInstance->setApplicationIntegration(&viewport);
    gGameInstance->renderMode = NX::GameInstance::RenderMode::Editor;
    ASSERT_TRUE(gGameInstance->isEditorMode());
    EXPECT_EQ(scene->getActiveCamera(), spectatorCamera);
    // The spectator camera is not a fallback for the main one, nor the other way around.
    scene->setSpectatorCamera(nullptr);
    EXPECT_EQ(scene->getActiveCamera(), nullptr);
    scene->setSpectatorCamera(spectatorCamera);

    scene->requestPlayState(NX::Scene::PlayState::Play);
    EXPECT_EQ(scene->getActiveCamera(), mainCamera);
    scene->setMainCamera(nullptr);
    EXPECT_EQ(scene->getActiveCamera(), nullptr);
    // Stopping reloads the scene from its file, which this scene does not have.
    gGameInstance->setApplicationIntegration(nullptr);
}

TEST_F(ScenePersistenceTest, SavingWhileASceneIsPlayingKeepsItsAuthoredFile)
{
    auto& manager = gGameInstance->scenes;
    auto& scene = manager.createNewScene();
    scene.addObjectToScene(NX::SceneObject::Create());
    scene.requestPlayState(NX::Scene::PlayState::Play);
    ASSERT_TRUE(scene.isPlaying());
    const auto file = sceneFile(scene.getSceneName().toStdString());
    const auto authored = readFile(file);

    // What gameplay does to the scene.
    scene.getObjects().front()->setPosition({ 50.f, 0.f, 0.f });
    scene.addObjectToScene(NX::SceneObject::Create());

    // Quitting saves automatically, "Save all" explicitly.
    EXPECT_FALSE(manager.writeToCache(NX::CacheWriteMode::Automatic));
    EXPECT_EQ(readFile(file), authored);
    EXPECT_FALSE(manager.writeToCache(NX::CacheWriteMode::Explicit));
    EXPECT_EQ(readFile(file), authored);
}

TEST_F(ScenePersistenceTest, SaveNotificationTellsThatAPlayingSceneIsNotSaved)
{
    using Type = Editor::NotificationPopUp::Type;
    auto& manager = gGameInstance->scenes;
    auto& scene = manager.createNewScene();
    EXPECT_EQ(NX::GameEditor::MakeSaveNotification(manager).getType(), Type::Success);

    // The playing scene doesn't have to be the current one.
    scene.requestPlayState(NX::Scene::PlayState::Play);
    EXPECT_EQ(NX::GameEditor::MakeSaveNotification(manager).getType(), Type::Warning);

    scene.requestPlayState(NX::Scene::PlayState::Stop);
    EXPECT_EQ(NX::GameEditor::MakeSaveNotification(manager).getType(), Type::Success);
}

TEST_F(ScenePersistenceTest, StoppingRestoresNewAndRenamedScenes)
{
    auto& manager = gGameInstance->scenes;
    auto& scene = manager.createNewScene();
    scene.addObjectToScene(NX::SceneObject::Create());
    const auto playAndStop = [&scene](glm::vec3 authoredPosition)
    {
        scene.getObjects().front()->setPosition(NX::GPos3(authoredPosition));
        scene.requestPlayState(NX::Scene::PlayState::Play);
        ASSERT_TRUE(scene.isPlaying());
        scene.getObjects().front()->setPosition({ 50.f, 0.f, 0.f });
        scene.addObjectToScene(NX::SceneObject::Create());

        scene.requestPlayState(NX::Scene::PlayState::Stop);
        EXPECT_FALSE(scene.isPlaying());
        ASSERT_EQ(scene.getObjects().size(), 1u);
        EXPECT_EQ(scene.getObjects().front()->getPosition(), authoredPosition);
    };

    // Neither scene was loaded from the file it is saved to.
    playAndStop({ 1.f, 0.f, 0.f });
    ASSERT_TRUE(manager.renameScene(&scene, Core::StringAtom::Intern(uniqueName("Renamed"))));
    playAndStop({ 2.f, 0.f, 0.f });
    EXPECT_TRUE(manager.writeToCache());
}

TEST_F(ScenePersistenceTest, PlayingSceneKeepsItsNameAndFile)
{
    auto& manager = gGameInstance->scenes;
    auto& scene = manager.createNewScene();
    const auto name = scene.getSceneName();
    const auto renamed = uniqueName("Renamed");
    scene.requestPlayState(NX::Scene::PlayState::Play);
    const auto authored = readFile(sceneFile(name.toStdString()));

    EXPECT_FALSE(manager.renameScene(&scene, Core::StringAtom::Intern(renamed)));

    EXPECT_EQ(scene.getSceneName(), name);
    EXPECT_EQ(readFile(sceneFile(name.toStdString())), authored);
    EXPECT_FALSE(std::filesystem::exists(sceneFile(renamed)));
}

TEST_F(ScenePersistenceTest, SceneThatCannotBeSavedDoesNotStartPlaying)
{
    auto* scene = gGameInstance->scenes.getCurrentScene();
    const auto name = uniqueName("Unloaded");
    scene->setSceneName(Core::StringAtom::Intern(name));
    // A file this manager never loaded blocks the save that stopping would restore.
    const auto unloaded = sceneFile(name);
    preserveFile(unloaded);
    NX::WriteFileAtomically(unloaded, "unloaded scene");

    scene->requestPlayState(NX::Scene::PlayState::Play);

    EXPECT_FALSE(scene->isPlaying());
    EXPECT_EQ(readFile(unloaded), "unloaded scene");
}

TEST_F(ScenePersistenceTest, RequestingTheCurrentPlayStateChangesNothing)
{
    auto& scene = gGameInstance->scenes.createNewScene();
    scene.addObjectToScene(NX::SceneObject::Create());

    // Reloading the file would drop the object, which is not saved yet.
    scene.requestPlayState(NX::Scene::PlayState::Stop);
    ASSERT_EQ(scene.getObjects().size(), 1u);

    scene.requestPlayState(NX::Scene::PlayState::Play);
    const auto file = sceneFile(scene.getSceneName().toStdString());
    const auto authored = readFile(file);
    scene.getObjects().front()->setPosition({ 50.f, 0.f, 0.f });
    scene.requestPlayState(NX::Scene::PlayState::Play);
    EXPECT_EQ(readFile(file), authored);
}

TEST_F(ScenePersistenceTest, DuplicateImportNamesPreferTheFileNamedAfterTheScene)
{
    NX::Scene original;
    original.setSceneName("Duplicated"_atom);
    NX::Scene copy;
    copy.setSceneName("Duplicated"_atom);
    copy.addObjectToScene(NX::SceneObject::Create());
    // The copy sorts before the original file.
    std::ofstream(root / "Duplicated copy.json") << copy.serialize().dump();
    std::ofstream(root / "Duplicated.json") << original.serialize().dump();
    NX::SceneManager manager;
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_TRUE(manager.hasImportError());
    EXPECT_EQ(manager.getSkippedSceneFiles(), std::vector{ root / "Duplicated copy.json" });
    ASSERT_EQ(manager.getScenes().size(), 1);
    EXPECT_TRUE(manager.getScene("Duplicated"_atom)->getObjects().empty());
}

namespace
{
    void expectSameLightning(const NX::LightningProps& actual, const NX::LightningProps& expected)
    {
        EXPECT_EQ(actual.ambientStrength, expected.ambientStrength);
        EXPECT_EQ(actual.minLightStrength, expected.minLightStrength);
        EXPECT_EQ(actual.specularStrength, expected.specularStrength);
        EXPECT_EQ(actual.specularPow, expected.specularPow);
        EXPECT_EQ(actual.sunDirection, expected.sunDirection);
        EXPECT_EQ(glm::vec3(actual.color), glm::vec3(expected.color));
    }

    NX::LightningProps customLightning()
    {
        NX::LightningProps lightning;
        lightning.ambientStrength = 2.5f;
        lightning.minLightStrength = 0.75f;
        lightning.specularStrength = 1.25f;
        lightning.specularPow = 64.f;
        lightning.sunDirection = glm::vec3(-0.25f, 0.5f, 1.f);
        lightning.color = Core::NormColor3(0.25f, 0.5f, 0.75f);
        return lightning;
    }
} // namespace

TEST_F(ScenePersistenceTest, SceneSavesAndRestoresItsLightning)
{
    NX::Scene scene;
    scene.lightning = customLightning();
    const auto saved = scene.serialize();
    ASSERT_TRUE(saved.contains("lightning"));

    NX::Scene restored;
    auto stream = RResourceStream<RJsonResourceStream>(saved);
    restored.deserialize(stream);

    expectSameLightning(restored.lightning, customLightning());
}

TEST_F(ScenePersistenceTest, SceneFileWithoutLightningRestoresTheDefaults)
{
    NX::Scene scene;
    scene.lightning = customLightning();
    auto saved = scene.serialize();
    saved.erase("lightning");

    auto stream = RResourceStream<RJsonResourceStream>(saved);
    scene.deserialize(stream);

    expectSameLightning(scene.lightning, NX::LightningProps{});
}

TEST_F(ScenePersistenceTest, InvalidLightningPreservesTheAuthoredScene)
{
    NX::Scene scene;
    scene.lightning = customLightning();
    const auto saved = scene.serialize();
    auto invalid = saved;
    invalid["lightning"] = 42;

    auto stream = RResourceStream<RJsonResourceStream>(invalid);
    EXPECT_THROW(scene.deserialize(stream), std::runtime_error);
    EXPECT_EQ(scene.serialize(), saved);
}

TEST_F(ScenePersistenceTest, ScenesKeepIndependentLightningAcrossSwitches)
{
    auto& manager = gGameInstance->scenes;
    auto* initial = manager.getCurrentScene();
    auto& next = manager.createNewScene();
    initial->lightning = customLightning();

    ASSERT_TRUE(manager.setCurrentScene(&next));
    expectSameLightning(next.lightning, NX::LightningProps{});
    next.lightning.ambientStrength = 0.1f;
    ASSERT_TRUE(manager.setCurrentScene(initial));

    expectSameLightning(initial->lightning, customLightning());
    EXPECT_EQ(next.lightning.ambientStrength, 0.1f);
}

TEST_F(ScenePersistenceTest, SceneRestoresItsMainCameraAfterSwitchingScenes)
{
    auto& manager = gGameInstance->scenes;
    auto* initial = manager.getCurrentScene();
    auto first = NX::SceneObject::Create();
    auto* firstCamera = first->addChildComponent<NX::OrthographicCamera>("FirstCamera"_atom);
    auto second = NX::SceneObject::Create();
    auto* secondCamera = second->addChildComponent<NX::OrthographicCamera>("SecondCamera"_atom);
    initial->addObjectToScene(first);
    initial->addObjectToScene(second);
    ASSERT_EQ(NX::GetCurrentCamera(), nullptr);

    initial->setMainCamera(firstCamera);
    ASSERT_EQ(NX::GetCurrentCamera(), firstCamera);
    initial->setMainCamera(secondCamera);
    EXPECT_EQ(NX::GetCurrentCamera(), secondCamera);
    auto& next = manager.createNewScene();
    ASSERT_TRUE(manager.setCurrentScene(&next));
    EXPECT_EQ(NX::GetCurrentCamera(), nullptr);
    EXPECT_EQ(initial->getMainCamera(), secondCamera);
    ASSERT_TRUE(manager.setCurrentScene(initial));
    EXPECT_EQ(NX::GetCurrentCamera(), secondCamera);

    // Clearing the choice stays cleared while the scene is not current.
    initial->setMainCamera(nullptr);
    EXPECT_EQ(NX::GetCurrentCamera(), nullptr);
    initial->setMainCamera(firstCamera);
    ASSERT_TRUE(manager.setCurrentScene(&next));
    ASSERT_TRUE(manager.setCurrentScene(initial));
    EXPECT_EQ(NX::GetCurrentCamera(), firstCamera);
}

TEST_F(ScenePersistenceTest, MainCameraClearsWhenRemovedAndRejectsForeignCameras)
{
    auto& manager = gGameInstance->scenes;
    auto* initial = manager.getCurrentScene();
    auto first = NX::SceneObject::Create();
    auto* firstCamera = first->addChildComponent<NX::OrthographicCamera>("FirstCamera"_atom);
    auto second = NX::SceneObject::Create();
    auto* secondCamera = second->addChildComponent<NX::OrthographicCamera>("SecondCamera"_atom);
    initial->addObjectToScene(first);
    initial->addObjectToScene(second);
    auto foreign = NX::SceneObject::Create();
    auto* foreignCamera = foreign->addChildComponent<NX::OrthographicCamera>("Foreign"_atom);

    initial->setMainCamera(firstCamera);
    initial->setMainCamera(foreignCamera);
    EXPECT_EQ(initial->getMainCamera(), firstCamera);

    initial->setMainCamera(secondCamera);
    ASSERT_TRUE(initial->deleteFromScene(second.get()));
    // Cleared right away, even though `second` still keeps the removed camera alive, and no
    // other camera takes its place.
    EXPECT_EQ(initial->getMainCamera(), nullptr);
    auto& next = manager.createNewScene();
    ASSERT_TRUE(manager.setCurrentScene(&next));
    ASSERT_TRUE(manager.setCurrentScene(initial));
    EXPECT_EQ(initial->getMainCamera(), nullptr);
}

TEST_F(ScenePersistenceTest, DuplicateImportNamesSkipTheLaterFileAndCanRecover)
{
    NX::Scene source;
    source.setSceneName("Duplicated"_atom);
    std::ofstream(root / "First.json") << source.serialize().dump();
    std::ofstream(root / "Second.json") << source.serialize().dump();
    NX::SceneManager manager;
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_TRUE(manager.hasImportError());
    EXPECT_EQ(manager.getSkippedSceneFiles(), std::vector{ root / "Second.json" });
    EXPECT_EQ(manager.getScenes().size(), 1);
    EXPECT_NE(manager.getScene("Duplicated"_atom), nullptr);
    std::filesystem::remove(root / "Second.json");
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_FALSE(manager.hasImportError());
    EXPECT_NE(manager.getScene("Duplicated"_atom), nullptr);
}

TEST_F(ScenePersistenceTest, InvalidReflectedTabFieldsPreserveCurrentSession)
{
    NX::SceneManager manager;
    auto* initial = manager.getCurrentScene();
    const auto valid = NX::SceneTabsCache(manager).serialize();
    for (const auto* field : { "formatVersion", "open", "current" })
    {
        auto missing = valid;
        missing.erase(field);
        EXPECT_THROW(NX::SceneTabsCache(manager).deserialize(missing), std::exception);
        EXPECT_EQ(manager.getCurrentScene(), initial);
        EXPECT_EQ(NX::SceneTabsCache(manager).serialize(), valid);
    }
    for (const auto& invalid :
         { nlohmann::json(1.5), nlohmann::json("1"), nlohmann::json(4'294'967'297ULL) })
    {
        auto tabs = valid;
        tabs["formatVersion"] = invalid;
        EXPECT_THROW(NX::SceneTabsCache(manager).deserialize(tabs), std::exception);
        EXPECT_EQ(NX::SceneTabsCache(manager).serialize(), valid);
    }
    for (const auto* field : { "open", "current" })
    {
        auto tabs = valid;
        tabs[field] = 42;
        EXPECT_THROW(NX::SceneTabsCache(manager).deserialize(tabs), std::exception);
        EXPECT_EQ(NX::SceneTabsCache(manager).serialize(), valid);
    }
}

TEST_F(ScenePersistenceTest, ObjectWithoutAssetAndDataPreservesAuthoredScene)
{
    NX::Scene scene;
    auto object = NX::SceneObject::Create();
    object->setComponentName("Kept"_atom);
    scene.addObjectToScene(object);
    const auto saved = scene.serialize();
    auto missingObject = saved;
    missingObject["sceneObjects"][0].erase("componentData");

    auto stream = RResourceStream<RJsonResourceStream>(missingObject);
    EXPECT_THROW(scene.deserialize(stream), std::runtime_error);
    EXPECT_EQ(scene.serialize(), saved);
    ASSERT_EQ(scene.getObjects().size(), 1u);
    EXPECT_EQ(scene.getObjects().front().get(), object.get());
}

TEST_F(ScenePersistenceTest, EmptyAndDuplicateObjectNamesAreReplacedOnLoad)
{
    NX::Scene scene;
    auto object = NX::SceneObject::Create();
    object->setComponentName("Kept"_atom);
    scene.addObjectToScene(object);
    auto json = scene.serialize();
    const auto kept = json["sceneObjects"][0];
    auto unnamed = kept;
    unnamed["name"] = "";
    json["sceneObjects"] = { kept, kept, unnamed };

    auto stream = RResourceStream<RJsonResourceStream>(json);
    ASSERT_NO_THROW(scene.deserialize(stream));

    const auto& objects = scene.getObjects();
    ASSERT_EQ(objects.size(), 3u);
    EXPECT_EQ(objects[0]->getComponentName(), "Kept"_atom);
    EXPECT_EQ(objects[1]->getComponentName(), "Kept_0"_atom);
    EXPECT_FALSE(objects[2]->getComponentName().isEmpty());
    EXPECT_NE(objects[2]->getComponentName(), objects[0]->getComponentName());
    EXPECT_NE(objects[2]->getComponentName(), objects[1]->getComponentName());
}

TEST_F(ScenePersistenceTest, ObjectWithDeletedAssetIsSkippedAndTheRestOfTheSceneLoads)
{
    NX::Scene scene;
    auto object = NX::SceneObject::Create();
    object->setComponentName("Kept"_atom);
    scene.addObjectToScene(object);
    auto json = scene.serialize();
    auto deleted = json["sceneObjects"].front();
    deleted["name"] = "Deleted";
    deleted["referenceAsset"] = "data/assets/deleted.nx";
    deleted.erase("componentData");
    json["sceneObjects"].push_back(deleted);
    auto stream = RResourceStream<RJsonResourceStream>(json);
    ASSERT_NO_THROW(scene.deserialize(stream));
    ASSERT_EQ(scene.getObjects().size(), 1u);
    EXPECT_EQ(scene.getObjects().front()->getComponentName(), "Kept"_atom);
}

TEST_F(ScenePersistenceTest, SavesWorkAfterSkippedFilesButNeverOverwriteUnloadedFiles)
{
    const auto good = Core::StringAtom::Intern(uniqueName("Good"));
    NX::Scene source;
    source.setSceneName(good);
    std::ofstream(root / "Good.json") << source.serialize().dump();
    std::ofstream(root / "Broken.json") << "unreadable scene";
    NX::SceneManager manager;
    ASSERT_NO_THROW(manager.importScenes(root));
    EXPECT_TRUE(manager.hasImportError());
    auto* loaded = manager.getScene(good);
    ASSERT_NE(loaded, nullptr);

    // A file this manager never loaded sits at the loaded scene's save path.
    const auto unloaded = sceneFile(good.toStdString());
    preserveFile(unloaded);
    preserveFile(Foundation::Config::Path::data / "cache" / "SceneTabs.json");
    NX::WriteFileAtomically(unloaded, "unloaded scene");
    EXPECT_FALSE(manager.writeToCache());
    EXPECT_FALSE(manager.writeToCache(NX::CacheWriteMode::Explicit));
    EXPECT_EQ(readFile(unloaded), "unloaded scene");

    std::filesystem::remove(unloaded);
    loaded->addObjectToScene(NX::SceneObject::Create());
    ASSERT_TRUE(manager.writeToCache());
    EXPECT_EQ(nlohmann::json::parse(readFile(unloaded)).at("sceneObjects").size(), 1u);
    EXPECT_EQ(readFile(root / "Broken.json"), "unreadable scene");
}

TEST_F(ScenePersistenceTest, SaverReturnsReadScenesAndReportsSkippedFiles)
{
    NX::Scene source;
    source.setSceneName("Loaded"_atom);
    std::ofstream(root / "Loaded.json") << source.serialize().dump();
    std::ofstream(root / "Broken.json") << "invalid JSON";
    NX::SceneManagerSaver saver;
    const auto scenes = saver.readScenes(root);
    ASSERT_EQ(scenes.size(), 1u);
    EXPECT_EQ(scenes.front()->getSceneName(), "Loaded"_atom);
    EXPECT_FALSE(scenes.front()->isInitialized());
    EXPECT_TRUE(saver.hasImportError());
    EXPECT_EQ(saver.getSkippedSceneFiles(), std::vector{ root / "Broken.json" });

    EXPECT_TRUE(saver.readScenes(root / "missing").empty());
    EXPECT_FALSE(saver.hasImportError());
    EXPECT_TRUE(saver.getSkippedSceneFiles().empty());
}

TEST_F(ScenePersistenceTest, SaverReplacesAndDeletesOnlyFilesItsScenesOwn)
{
    const auto name = Core::StringAtom::Intern(uniqueName("Owned"));
    const auto file = sceneFile(name.toStdString());
    preserveFile(file);
    NX::Scene scene;
    scene.setSceneName(name);
    NX::SceneManagerSaver saver;

    NX::WriteFileAtomically(file, "another scene");
    EXPECT_TRUE(saver.isSceneFileTaken(scene, name));
    EXPECT_FALSE(saver.writeSceneFile(scene, NX::CacheWriteMode::Explicit));
    saver.clearSceneFile(scene);
    EXPECT_EQ(readFile(file), "another scene");

    std::filesystem::remove(file);
    ASSERT_TRUE(saver.writeSceneFile(scene, NX::CacheWriteMode::Explicit));
    EXPECT_FALSE(saver.isSceneFileTaken(scene, name));
    saver.forgetScenes();
    saver.clearSceneFile(scene);
    EXPECT_TRUE(std::filesystem::exists(file));

    std::filesystem::remove(file);
    ASSERT_TRUE(saver.writeSceneFile(scene, NX::CacheWriteMode::Explicit));
    saver.clearSceneFile(scene);
    EXPECT_FALSE(std::filesystem::exists(file));
}

TEST_F(ScenePersistenceTest, ScenesAreReadBackFromTheFolderTheyAreSavedTo)
{
    const auto name = Core::StringAtom::Intern(uniqueName("Saved"));
    const auto file = sceneFile(name.toStdString());
    preserveFile(file);
    NX::SceneManager manager;
    auto& scene = manager.createNewScene();
    ASSERT_TRUE(manager.renameScene(&scene, name));
    EXPECT_TRUE(std::filesystem::exists(file));

    NX::SceneManager restarted;
    restarted.readFromCache();
    auto* restored = restarted.getScene(name);
    ASSERT_NE(restored, nullptr);
    restored->addObjectToScene(NX::SceneObject::Create());
    EXPECT_TRUE(restarted.writeSceneFile(*restored, NX::CacheWriteMode::Explicit));
    EXPECT_EQ(nlohmann::json::parse(readFile(file)).at("sceneObjects").size(), 1u);
}
