// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor

#pragma once

#include "BaseWindow.h"
#include "Scenes/SceneTabs/SceneTabs.h"

#include <memory>

struct ImDrawList;

namespace NX
{
    CLASS();
    class GameViewportEWC : public BaseFloatEWC
    {
        ECS_DECL_NO_CNSTR(GameViewportEWC, NX::BaseFloatEWC);

    public:
        explicit GameViewportEWC(const StringAtom& name = ""_atom);
        GameViewportEWC(const GameViewportEWC&) = delete;
        GameViewportEWC(GameViewportEWC&&) = delete;
        GameViewportEWC& operator=(const GameViewportEWC&) = delete;
        GameViewportEWC& operator=(GameViewportEWC&&) = delete;
        ~GameViewportEWC() override;

        [[nodiscard]] const char* getIcon() override;
        [[nodiscard]] glm::vec2 getCanvasPosition() const noexcept { return _canvasPosition; }
        [[nodiscard]] FSize2 getCanvasSize() const noexcept { return _canvasSize; }
        /// The draw list the scene canvas was submitted to in the current ImGui frame.
        /// @return nullptr when the canvas wasn't drawn this frame (closed, hidden, collapsed or
        /// not in the editor mode).
        [[nodiscard]] ImDrawList* getCanvasDrawList() const noexcept;

        Delegate<void(FSize2)>::Ptr onCanvasSizeChanged = Delegate<void(FSize2)>::Create();

    protected:
        void onInitialize() override;
        void onDeinitialize() override;
        void onOpen() override;
        void onClose() override;
        void onUpdate() override;
        void onDraw() override;
        [[nodiscard]] bool updateCanvasArea();

    private:
        glm::vec2 _canvasPosition{};
        FSize2 _canvasSize;
        ImDrawList* _canvasDrawList = nullptr;
        int _canvasFrame = -1;
        std::unique_ptr<SceneTabs> _sceneTabs;
    };
} // namespace NX

#include "GameViewport.generated.h" // added by the code generator. Better don't move it.
