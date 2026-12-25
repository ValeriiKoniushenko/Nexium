// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: MyGame

#pragma once

#include "NxWorld/Framework/GameInstance.h"

class MyGameInstance : public NX::GameInstance
{
public:
    MyGameInstance(int argc, char** argv);

protected:
    void onInitializeReadCache() override;
    void onLoadCoreResources() override;
};
