// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "GameAssetsDir.h"

// An executable can replace this file's object with its own: see nexium_set_game_assets_dir() in
// cmake/NexiumTargets.cmake. That works only while gameAssetsDir is the only symbol defined here.
namespace Foundation::Config::Path
{
    const char* const gameAssetsDir = NEXIUM_GAME_ASSETS_DIR;
} // namespace Foundation::Config::Path
