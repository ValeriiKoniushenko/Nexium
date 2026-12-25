// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "MyGameInstance.h"

#include "Dino.h"
#include "Foundation/Configs.h"
#include "NxWorld/Framework/GameInstanceAccess.h"

#include <algorithm>

using namespace NX;
using namespace Foundation;

MyGameInstance::MyGameInstance(int argc, char** argv)
    : GameInstance(argc, argv)
{
}

void MyGameInstance::onInitializeReadCache()
{
    auto* scene = scenes.getCurrentScene();
    if (!scene)
    {
        return;
    }
}

void MyGameInstance::onLoadCoreResources()
{
    GetAssetsManager()->generateTextureAtlas("dino"_atom,
                                             Config::Path::projectAbsPath / "game-data" / "atlas");
}
