// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "WorldSettings.h"

#include "Core/String.h"
#include "Editor/EditorIntegration.h"
#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/InspectorStyle.h"
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "Editor/GuiComponents/PropertyGrid.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/Windows/BaseWindow.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "Scenes/SceneTreeWindow.h"

using namespace NX;

namespace NX
{
    WorldSettingsEWC::WorldSettingsEWC(const StringAtom& name)
        : BaseFloatEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("World settings"_atom);
        }
    }

    ECS_IMPL(WorldSettingsEWC);

    const char* WorldSettingsEWC::getIcon()
    {
        return ICON_FA_SUN_O;
    }

    void WorldSettingsEWC::onInitialize()
    {
        BaseFloatEWC::onInitialize();
    }

    void WorldSettingsEWC::onOpen()
    {
        BaseFloatEWC::onOpen();

        const float labelWidth = Gui::InspectorStyle::Default().wideLabelWidth;
        // ===================== GLOBAL =========================
        {
            auto* h = _globalLayout.addChildComponent<Gui::LabelRow<Gui::HorizontalLayout>>();
            h->label->setText("Camera");
            h->label->setWidth(labelWidth);

            _cameraInputField = h->input->addChildComponent<Gui::TextInput>();
            _cameraInputField->setReadOnly(true);
            _cameraInputField->setFlex(Gui::Flex::FlexWidth);

            _changeCameraButton = h->input->addChildComponent<Gui::Button>(ICON_FA_SUN_O);
            _changeCameraButton->setWidth(30.f);
            _subscriptionPool << _changeCameraButton->onClick->subscribeAndGetID(
                []() { Editor::NotificationPopUp::Warning("Not implemented").show(); });

            _showCameraButton = h->input->addChildComponent<Gui::Button>(ICON_FA_EYE);
            _showCameraButton->setWidth(30.f);
            _subscriptionPool << _showCameraButton->onClick->subscribeAndGetID(
                []()
                {
                    auto* camera = GetCurrentCamera();
                    if (!camera)
                    {
                        return;
                    }

                    if (auto sceneTree = GetEditor()->getWindow<SceneTreeWindowEWC>())
                    {
                        sceneTree->highlightSpecificObject(camera);
                    }
                });

            _resetCameraButton = h->input->addChildComponent<Gui::Button>(ICON_FA_UNDO);
            _resetCameraButton->setWidth(30.f);
            _subscriptionPool << _resetCameraButton->onClick->subscribeAndGetID([]()
                                                                                { ResetCamera(); });
        }
        {
            auto* h = _globalLayout.addChildComponent<Gui::LabelRow<Gui::HorizontalLayout>>();
            h->label->setText("Spectator");
            h->label->setWidth(labelWidth);

            _spectatorInputField = h->input->addChildComponent<Gui::TextInput>();
            _spectatorInputField->setReadOnly(true);
            _spectatorInputField->setFlex(Gui::Flex::FlexWidth);

            _showSpectatorButton = h->input->addChildComponent<Gui::Button>(ICON_FA_EYE);
            _showSpectatorButton->setWidth(30.f);
            _subscriptionPool << _showSpectatorButton->onClick->subscribeAndGetID(
                []()
                {
                    auto* scene = GetSceneManager()->getCurrentScene();
                    if (!scene)
                    {
                        return;
                    }
                    if (auto* sceneTree = GetEditor()->getWindow<SceneTreeWindowEWC>())
                    {
                        if (auto* spectator = scene->getSpectator())
                        {
                            sceneTree->highlightSpecificObject(spectator);
                        }
                    }
                });
        }

        // ===================== LIGHTNING =========================
        Assert(!_lightningGrid);
        _lightningGrid = Gui::PropertyGrid::Create();
        _lightningGrid->setStableId("Lightning"_atom);
        _lightningGrid->setSections(Gui::PropertySections::Flat);
        _lightningGrid->setLabelWidth(labelWidth);
        // The lighting is stored per scene. The grid resolves its target on every use, so it
        // follows a scene switch.
        _lightningGrid->setTarget(
            []
            {
                auto* scene = GetGameScene();
                return scene ? Reflection::ObjectRef(scene->lightning) : Reflection::ObjectRef{};
            });
    }

    void WorldSettingsEWC::onClose()
    {
        BaseEWC::onClose();

        _lightningGrid = nullptr;

        _globalLayout.removeAllChildren();
        _cameraInputField = nullptr;
        _changeCameraButton = nullptr;
        _showCameraButton = nullptr;
        _resetCameraButton = nullptr;

        _spectatorInputField = nullptr;
        _showSpectatorButton = nullptr;

    }

    void WorldSettingsEWC::onDraw()
    {
        auto* currentCamera = GetCurrentCamera();
        if (_showCameraButton)
        {
            _showCameraButton->disableWidget(!currentCamera);
        }
        if (_changeCameraButton)
        {
            _changeCameraButton->disableWidget(!currentCamera);
        }
        if (_resetCameraButton)
        {
            _resetCameraButton->disableWidget(!currentCamera);
        }

        if (_cameraInputField)
        {
            std::string str = "";
            if (currentCamera)
            {
                str = currentCamera->getComponentName().c_str();
            }
            _cameraInputField->setInputtedData(std::move(str));
        }

        const auto* currentScene = GetGameScene();
        auto* currentSpectator = currentScene ? currentScene->getSpectator() : nullptr;
        if (_showSpectatorButton)
        {
            _showSpectatorButton->disableWidget(!currentSpectator);
        }

        if (_spectatorInputField)
        {
            std::string str = "";
            if (currentSpectator)
            {
                str = currentSpectator->getComponentName().c_str();
            }
            _spectatorInputField->setInputtedData(std::move(str));
        }

        if (Gui::CollapsingHeader("Global", ImGuiTreeNodeFlags_DefaultOpen))
        {
            _globalLayout.tick(GetWorld()->getTimeDelta());
        }

        if (Gui::CollapsingHeader("Lightning", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (_lightningGrid)
            {
                _lightningGrid->tick(GetWorld()->getTimeDelta());
            }
        }
    }

} // namespace NX
