// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "GameViewport.h"

#include "Editor/EditorIntegration.h"
#include "Editor/IconsFontAwesome.h"
#include "ImGui/imgui_internal.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/Scene.h"

using namespace NX;

namespace NX
{
    ECS_IMPL(GameViewportEWC);

    GameViewportEWC::GameViewportEWC(const StringAtom& name)
        : BaseFloatEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Viewport"_atom);
        }
    }

    GameViewportEWC::~GameViewportEWC() = default;

    const char* GameViewportEWC::getIcon()
    {
        return ICON_FA_VIDEO_CAMERA;
    }

    void GameViewportEWC::onInitialize()
    {
        BaseFloatEWC::onInitialize();
        _sceneTabs = std::make_unique<SceneTabs>();
        _sceneTabs->initialize(*GetSceneManager());
    }

    void GameViewportEWC::onDeinitialize()
    {
        BaseFloatEWC::onDeinitialize();
        _sceneTabs.reset();
    }

    void GameViewportEWC::onOpen()
    {
        BaseFloatEWC::onOpen();
    }

    void GameViewportEWC::onClose()
    {
        BaseFloatEWC::onClose();
        _canvasDrawList = nullptr;
    }

    void GameViewportEWC::onUpdate()
    {
        BaseFloatEWC::onUpdate();
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows)
            && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            ImGui::FocusWindow(ImGui::GetCurrentWindow());
        }
    }

    ImDrawList* GameViewportEWC::getCanvasDrawList() const noexcept
    {
        return _canvasFrame == ImGui::GetFrameCount() ? _canvasDrawList : nullptr;
    }

    bool GameViewportEWC::updateCanvasArea()
    {
        _canvasPosition = ImGui::GetCursorScreenPos();
        const auto available = ImGui::GetContentRegionAvail();
        if (available.x < 1.f || available.y < 1.f)
        {
            _canvasSize = FSize2{};
            return false;
        }
        const FSize2 canvasSize{ available.x, available.y };
        if (_canvasSize.width != canvasSize.width || _canvasSize.height != canvasSize.height)
        {
            _canvasSize = canvasSize;
            onCanvasSizeChanged->trigger(_canvasSize);
        }
        return true;
    }

    void GameViewportEWC::onDraw()
    {
        _canvasDrawList = nullptr;
        if (!IsEditorMode())
        {
            return;
        }

        _sceneTabs->draw(*GetSceneManager());

        if (!updateCanvasArea())
        {
            return;
        }

        const auto& r = GetEditor()->sceneRenderTarget;
        const glm::vec2 renderSize = { static_cast<float>(r.getRenderSize().width),
                                       static_cast<float>(r.getRenderSize().height) };

        const auto p = getCanvasPosition();

        ImGui::Image(r.getTextureId(), glm::vec2(renderSize.x, renderSize.y), glm::vec2(0.0f, 1.0f),
                     glm::vec2(1.0f, 0.0f));

        _canvasDrawList = ImGui::GetWindowDrawList();
        _canvasFrame = ImGui::GetFrameCount();

        if (GetGameScene() && GetGameScene()->getCurrentPlayState() == Scene::PlayState::Play)
        {
            _canvasDrawList->AddRect(p, glm::vec2(p.x + renderSize.x, p.y + renderSize.y),
                                     IM_COL32(255, 255, 0, 255), // Yellow
                                     0.0f,                       // Rounding
                                     0,                          // Flags
                                     2.0f                        // Border thickness
            );
        }
    }
} // namespace NX
