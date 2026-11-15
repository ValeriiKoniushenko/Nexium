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

#include "Foundation/BaseLog.h"
#include "Foundation/Interfaces/DataStream.h"
#include "GameState.h"
#include "JustReflectMe/Adapter.h"
#include "LevelData.h"
#include "PlayerState.h"

namespace NX
{
    CLASS();
    class World : public Foundation::BaseLog, public Foundation::IDataIO
    {
        R_FRIEND(World);

    public:
        FIELD();
        Core::StringAtom worldName = "Default";

        // Scene the game starts with; empty or unknown means the first scene by file name.
        FIELD(R::Meta(Editor = AssetRef, AssetType = Scene));
        Core::StringAtom startScene;

        PlayerState playerState;
        GameState gameState;
        LevelData levelData;

    public:
        [[nodiscard]] std::filesystem::path getCacheDir() const override;
        [[nodiscard]] Core::StringAtom getCacheHash() const override;
        [[nodiscard]] spdlog::logger* getLogger() const override;
        [[nodiscard]] const char* getPrefix() const override { return "World"; }
        [[nodiscard]] float getWorldTime() const noexcept { return _activeTime; }

        [[nodiscard]] float getTimeDelta() const noexcept { return _timeDelta; }
        void internal_UpdateTimeDelta(float delta) noexcept;

    private:
        float _timeDelta = 0.f;

        // How long the application(world) is active in seconds
        float _activeTime = 0.f;
    };

} // namespace NX

#include "World.generated.h" // added by the code generator. Better don't move it.
