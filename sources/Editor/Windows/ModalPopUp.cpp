// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ModalPopUp.h"

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/Separator.h"
#include "Editor/GuiComponents/Spacer.h"
#include "Editor/IconsFontAwesome.h"
#include "ImGui/imgui.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"

using namespace NX;

namespace NX
{
    ECS_IMPL(ModalPopUp);

    ModalPopUp::ModalPopUp(const StringAtom& name)
        : BaseModalPopUp(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("PopUp"_atom);
        }
    }

    void ModalPopUp::open(StringAtom text, const std::function<void(bool)>& okOrCancelCallback)
    {
        _text = std::move(text);
        _okOrCancelCallback = okOrCancelCallback;
        _caption = ICON_FA_TIMES " Warning!";
        BaseModalPopUp::open(_caption);
    }

    void ModalPopUp::Open(StringAtom text, const std::function<void(bool)>& okOrCancelCallback)
    {
        GetEditor()->tryToOpenWindow<ModalPopUp>("", std::move(text), okOrCancelCallback);
    }

    void ModalPopUp::onInitialize()
    {
        BaseModalPopUp::onInitialize();
    }

    void ModalPopUp::onOpen()
    {
        BaseModalPopUp::onOpen();

        _footer.addChildComponent<Gui::Spacer>();
        _footer.addChildComponent<Gui::Separator>();
        _footer.addChildComponent<Gui::Spacer>();

        auto* buttons = _footer.addChildComponent<Gui::HorizontalLayout>();
        buttons->setHorizontalAlign(Gui::Align::Center);
        _okButton = buttons->addChildComponent<Gui::Button>("OK");
        _cancelButton = buttons->addChildComponent<Gui::Button>("Cancel");

        _okButton->setWidth(120.f);
        _cancelButton->setWidth(120.f);

        _subscriptionPool << _okButton->onClick->subscribeAndGetID([this]() { okButton(); });
        _subscriptionPool << _cancelButton->onClick->subscribeAndGetID([this]()
                                                                       { cancelButton(); });
    }

    void ModalPopUp::onClose()
    {
        BaseModalPopUp::onClose();
        _footer.removeAllChildren();
        _okButton = nullptr;
        _cancelButton = nullptr;
        _okOrCancelCallback = {};
        _text.clear();
    }

    void ModalPopUp::okButton()
    {
        if (Verify(!!_okOrCancelCallback))
        {
            _okOrCancelCallback(true);
        }
        ImGui::CloseCurrentPopup();
        closeWindow();
    }

    void ModalPopUp::cancelButton()
    {
        if (Verify(!!_okOrCancelCallback))
        {
            _okOrCancelCallback(false);
        }
        ImGui::CloseCurrentPopup();
        closeWindow();
    }

    void ModalPopUp::onDraw()
    {
        BaseModalPopUp::onDraw();

        if (!Verify(!_text.isEmpty() && _okOrCancelCallback))
        {
            return;
        }

        ImGui::PushTextWrapPos(350.f);
        ImGui::TextWrapped("%s", _text.c_str());
        ImGui::PopTextWrapPos();

        _footer.tick(GetWorld()->getTimeDelta());

        if (ImGui::IsWindowFocused())
        {
            if (isCancelledByKey())
            {
                cancelButton();
            }
            else if (isConfirmedByKey())
            {
                okButton();
            }
        }
    }

} // namespace NX
