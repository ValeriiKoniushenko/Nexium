// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Dino.h"

#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/Input/InputController.h"

using namespace NX;

ECS_IMPL(Dino);

void Dino::onInitialize()
{
    NX::SceneObj::Rectangle::onInitialize();

    // Working with input
    auto* input = getOrAddChildComponent<InputController>("Input"_atom);
    using Key = Platform::Keyboard::Key;
    input->addAction("Jump"_atom, { InputBinding::Key(Key::Space) }, [this]() { doJump(); });

    // Working with this class
    // auto&& t = GetAssetsManager()->getTexture("T-Rex.png"_atom);
    // this->setTexture();
}

void Dino::onTick(float delta)
{
    NX::SceneObj::Rectangle::onTick(delta);
}

void Dino::doJump()
{
    infoLog("Jump");
}