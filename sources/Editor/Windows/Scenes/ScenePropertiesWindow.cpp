// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ScenePropertiesWindow.h"

#include "Editor/EditorIntegration.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/Windows/Scenes/SceneTreeWindow.h"
#include "ImGui/imgui.h"
#include "ImGui/misc/cpp/imgui_stdlib.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"

#include <functional>

using namespace NX;

namespace
{
    constexpr float kLabelColumnWidth = 140.f;

    [[nodiscard]] const char* DisplayName(const BaseComponent* object, std::string& storage)
    {
        storage = object && !object->getComponentName().isEmpty()
                      ? std::string{ object->getComponentName().c_str() }
                      : std::string{ "<no name>" };
        return storage.c_str();
    }

    // Visits every object of the scene: each root and then its descendants (forEach skips the
    // component it is called on). A const scene hands out const objects, so the callback must
    // accept them.
    template<class SceneT, class FuncT>
    void ForEachObject(SceneT& scene, FuncT&& callback)
    {
        for (auto& object : scene.getObjects())
        {
            callback(object.get());
            object->forEach(callback);
        }
    }

    void BeginRow(const char* label)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::TableNextColumn();
    }

    void HighlightInSceneTree(const SceneObject* object)
    {
        if (auto* sceneTree = GetEditor()->getWindow<SceneTreeWindowEWC>())
        {
            sceneTree->highlightSpecificObject(object);
        }
    }

    /// A combo with a "<None>" entry plus `candidates`, and a button that shows the current one
    /// in the scene tree. `choose` is called with the new choice (null for "<None>").
    template<class T>
    void DrawObjectChooser(const char* id, T* current, const std::vector<T*>& candidates,
                           const std::function<void(T*)>& choose)
    {
        constexpr float buttonWidth = 30.f;
        const float spacing = ImGui::GetStyle().ItemSpacing.x;

        std::string preview;
        ImGui::SetNextItemWidth(-(buttonWidth + spacing));
        if (ImGui::BeginCombo(id, current ? DisplayName(current, preview) : "<None>"))
        {
            if (ImGui::Selectable("<None>", current == nullptr))
            {
                choose(nullptr);
            }
            for (auto* candidate : candidates)
            {
                ImGui::PushID(candidate);
                std::string name;
                if (ImGui::Selectable(DisplayName(candidate, name), candidate == current))
                {
                    choose(candidate);
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(!current);
        ImGui::PushID(id);
        if (ImGui::Button(ICON_FA_EYE, { buttonWidth, 0.f }))
        {
            HighlightInSceneTree(current);
        }
        ImGui::PopID();
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Show in the scene tree");
    }
} // namespace

namespace NX
{
    ECS_IMPL(ScenePropertiesWindowEWC);

    ScenePropertiesWindowEWC::ScenePropertiesWindowEWC(const StringAtom& name)
        : BaseFloatEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Scene properties"_atom);
        }
    }

    const char* ScenePropertiesWindowEWC::getIcon()
    {
        return ICON_FA_SLIDERS;
    }

    void ScenePropertiesWindowEWC::open()
    {
        openWindow();
    }

    std::size_t ScenePropertiesWindowEWC::CountObjects(const Scene& scene)
    {
        std::size_t count = 0;
        ForEachObject(scene, [&count](const BaseComponent*) { ++count; });
        return count;
    }

    std::vector<BaseCamera*> ScenePropertiesWindowEWC::FindCameras(Scene& scene)
    {
        std::vector<BaseCamera*> cameras;
        ForEachObject(scene,
                      [&cameras](BaseComponent* object)
                      {
                          if (auto* camera = object->tryCastTo<BaseCamera>())
                          {
                              cameras.push_back(camera);
                          }
                      });
        return cameras;
    }

    std::vector<BaseSpectator*> ScenePropertiesWindowEWC::FindSpectators(Scene& scene)
    {
        std::vector<BaseSpectator*> spectators;
        ForEachObject(scene,
                      [&spectators](BaseComponent* object)
                      {
                          if (auto* spectator = object->tryCastTo<BaseSpectator>())
                          {
                              spectators.push_back(spectator);
                          }
                      });
        return spectators;
    }

    void ScenePropertiesWindowEWC::onDraw()
    {
        auto* scenes = GetSceneManager();
        auto* scene = scenes ? scenes->getCurrentScene() : nullptr;
        if (!scene)
        {
            _isEditingSceneName = false;
            ImGui::TextDisabled("No scene is chosen.");
            return;
        }

        if (!ImGui::BeginTable("##sceneProperties", 2, ImGuiTableFlags_SizingFixedFit))
        {
            return;
        }
        ImGui::TableSetupColumn("##label", ImGuiTableColumnFlags_WidthFixed, kLabelColumnWidth);
        ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch);

        drawSceneName(*scene);
        drawStartScene(*scene);
        drawMainCamera(*scene);
        drawSpectatorCamera(*scene);
        drawSpectator(*scene);
        drawObjectsCount(*scene);

        ImGui::EndTable();
    }

    void ScenePropertiesWindowEWC::drawSceneName(Scene& scene)
    {
        BeginRow("Scene name");

        // The typed text lives across frames; it follows the scene only while not being edited.
        if (!_isEditingSceneName)
        {
            _sceneNameBuffer = scene.getSceneName().toStdString();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText("##sceneName", &_sceneNameBuffer);
        if (ImGui::IsItemActivated())
        {
            _sceneBeingRenamed = scene.getSceneName();
        }
        _isEditingSceneName = ImGui::IsItemActive();

        // Rename once editing finishes, so intermediate names never reach the disk.
        if (ImGui::IsItemDeactivatedAfterEdit() && !_sceneNameBuffer.empty())
        {
            auto* scenes = GetSceneManager();
            if (auto* renamed = scenes->getScene(_sceneBeingRenamed))
            {
                scenes->renameScene(renamed, StringAtom::Intern(_sceneNameBuffer));
            }
        }
        if (!_isEditingSceneName)
        {
            _sceneBeingRenamed = StringAtom{};
        }
    }

    void ScenePropertiesWindowEWC::drawStartScene(const Scene& scene)
    {
        BeginRow("Starting scene");

        // The world holds a single start scene, so choosing this one unchooses the previous.
        auto* world = GetWorld();
        bool isStartScene = world && world->startScene == scene.getSceneName();
        ImGui::BeginDisabled(!world);
        if (ImGui::Checkbox("##startScene", &isStartScene) && world)
        {
            world->startScene = isStartScene ? scene.getSceneName() : StringAtom{};
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip(
            "The game starts with this scene. Only one scene can be the "
            "starting one. Unset: the first scene by file name.");
    }

    void ScenePropertiesWindowEWC::drawMainCamera(Scene& scene)
    {
        BeginRow("Main camera");
        DrawObjectChooser<BaseCamera>("##mainCamera", scene.getMainCamera(), FindCameras(scene),
                                      [&scene](BaseCamera* camera)
                                      { scene.setMainCamera(camera); });
        ImGui::SetItemTooltip(
            "The game starts with this camera, and the scene is played through "
            "it. The spectator camera is only the editor's view.");
    }

    void ScenePropertiesWindowEWC::drawSpectatorCamera(Scene& scene)
    {
        BeginRow("Spectator camera");
        DrawObjectChooser<BaseCamera>("##spectatorCamera", scene.getSpectatorCamera(),
                                      FindCameras(scene), [&scene](BaseCamera* camera)
                                      { scene.setSpectatorCamera(camera); });
    }

    void ScenePropertiesWindowEWC::drawSpectator(Scene& scene)
    {
        BeginRow("Spectator");
        DrawObjectChooser<BaseSpectator>("##spectator", scene.getSpectator(), FindSpectators(scene),
                                         [&scene](BaseSpectator* spectator)
                                         { scene.setSpectator(spectator); });
    }

    void ScenePropertiesWindowEWC::drawObjectsCount(const Scene& scene)
    {
        BeginRow("Objects");
        ImGui::Text("%zu", CountObjects(scene));
        ImGui::SetItemTooltip("Every object on the scene, children included. Top-level: %zu.",
                              scene.getObjects().size());
    }
} // namespace NX
