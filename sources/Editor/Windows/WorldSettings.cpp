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
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/Windows/BaseWindow.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "Scenes/SceneTreeWindow.h"

#include <JustReflectMe/Adapter.h>

using namespace NX;

namespace
{
    // The lighting is stored per scene; the settings window edits the current scene's.
    [[nodiscard]] LightningProps* CurrentLightning()
    {
        auto* scene = GetGameScene();
        return scene ? &scene->lightning : nullptr;
    }

} // namespace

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

        constexpr float defaultWidth = 120.f;
        // ===================== GLOBAL =========================
        {
            auto* h = _globalLayout.addChildComponent<Gui::LabelRow<Gui::HorizontalLayout>>();
            h->label->setText("Camera");
            h->label->setWidth(defaultWidth);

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
            h->label->setWidth(defaultWidth);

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
        {
            auto* h = _lightningLayout.addChildComponent<Gui::HorizontalLayout>();
            h->setHorizontalAlign(Gui::Align::SpaceBetween);
            h->addChildComponent<Gui::Label>("Light color");
            _color3Input = h->addChildComponent<Gui::Color3Input>();
            _subscriptionPool << _color3Input->onInput->subscribeAndGetID(
                [](Color3 color)
                {
                    if (auto* lightning = CurrentLightning())
                    {
                        lightning->color = color.toNorm();
                    }
                });
        }
        refreshLightningInputs();
    }

    void WorldSettingsEWC::refreshLightningInputs()
    {
        _lightningScene = GetGameScene();
        const LightningProps defaults;
        const auto* current = CurrentLightning();
        const auto& lightning = current ? *current : defaults;
        if (_color3Input)
        {
            _color3Input->setInputtedData(lightning.color);
        }

        // The rows refer to the scene's own lighting, so another scene needs new ones.
        gg.despawnEverything();
        if (auto* props = CurrentLightning())
        {
            static const auto fields = R<LightningProps>::GetFieldsMap();
            gg.spawn("specularStrength", props->specularStrength, fields.at("specularStrength"));
            gg.spawn("minLightStrength", props->minLightStrength, fields.at("minLightStrength"));
            gg.spawn("ambientStrength", props->ambientStrength, fields.at("ambientStrength"));
            gg.spawn("specularPow", props->specularPow, fields.at("specularPow"));
            gg.spawn("sunDirection", props->sunDirection, fields.at("sunDirection"));
        }
    }

    void WorldSettingsEWC::onClose()
    {
        BaseEWC::onClose();

        gg.despawnEverything();

        _globalLayout.removeAllChildren();
        _cameraInputField = nullptr;
        _changeCameraButton = nullptr;
        _showCameraButton = nullptr;
        _resetCameraButton = nullptr;

        _spectatorInputField = nullptr;
        _showSpectatorButton = nullptr;

        _lightningLayout.removeAllChildren();
        _color3Input = nullptr;
        _lightningScene = nullptr;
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

        // The lighting belongs to the current scene: show the new scene's values after a switch.
        if (_lightningScene != GetGameScene())
        {
            refreshLightningInputs();
        }
        if (Gui::CollapsingHeader("Lightning", ImGuiTreeNodeFlags_DefaultOpen))
        {
            _lightningLayout.tick(GetWorld()->getTimeDelta());
            gg.tick(GetWorld()->getTimeDelta());
        }
    }

} // namespace NX
