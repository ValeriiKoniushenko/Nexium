// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ModalCreateBlueprint.h"

#include "AssetsExplorer/AssetsManagerWindow.h"
#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/List.h"
#include "Editor/GuiComponents/Separator.h"
#include "Foundation/Configs.h"
#include "NxFundamental/ResourceManagement/AtomicFile.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"

#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

using namespace NX;

namespace
{
    [[nodiscard]] bool hasUnsupportedFileNameCharacters(std::string_view name)
    {
        return name.find_first_of(R"(<>:"/\\|?*#$%^&![]{}();',@)") != std::string_view::npos
               || std::ranges::any_of(name, [](unsigned char character) { return character < 32; });
    }
} // namespace

namespace NX
{
    ECS_IMPL(ModalCreateBlueprintEWC);

    ModalCreateBlueprintEWC::ModalCreateBlueprintEWC(const StringAtom& name)
        : BaseModalPopUp(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Create blueprint"_atom);
        }
    }

    void ModalCreateBlueprintEWC::Open(StringAtom text)
    {
        GetEditor()->tryToOpenWindow<ModalCreateBlueprintEWC>("", std::move(text));
    }

    void ModalCreateBlueprintEWC::onInitialize()
    {
        BaseModalPopUp::onInitialize();
    }

    void ModalCreateBlueprintEWC::createGui()
    {
        _layout.setHorizontalAlign(Gui::Align::Center);
        _layout.setFlex(Gui::Flex::FlexWidthAndHeight);

        {
            auto* h = _layout.addChildComponent<Gui::HorizontalLayout>();
            _nameField = h->addChildComponent<Gui::LabelRow<Gui::TextInput>>();
            _nameField->label->setText("Name");
            _nameField->label->setWidth(80.f);
            _nameField->input->setFlex(Gui::Flex::FlexWidth);
            _subscriptionPool << _nameField->input->onInput->subscribeAndGetID(
                [this](const char* data) { tryToDetectReplacingOfExistingFile(); });
        }

        {
            auto* h = _layout.addChildComponent<Gui::HorizontalLayout>();
            _typeField = h->addChildComponent<Gui::LabelRow<Gui::TextInput>>();
            _typeField->label->setText("Base type");
            _typeField->label->setWidth(80.f);
            _typeField->input->setPlaceholder("Regex filter..");
            _typeField->input->setFlex(Gui::Flex::FlexWidth);
            _subscriptionPool << _typeField->input->onInput->subscribeAndGetID(
                [this](const char* data)
                {
                    if (_list && data)
                    {
                        if (*data == '\0')
                        {
                            _list->resetRegexFilter();
                        }
                        else
                        {
                            _list->setRegexFilter("(?i){}"_f << data);
                        }
                    }
                });
        }

        {
            auto* h = _layout.addChildComponent<Gui::HorizontalLayout>();
            _pathField = h->addChildComponent<Gui::LabelRow<Gui::TextInput>>();
            _pathField->label->setText("Path");
            _pathField->label->setWidth(80.f);
            _pathField->input->setFlex(Gui::Flex::FlexWidth);
            _pathField->input->setInputtedData(Foundation::Config::Path::assets.generic_string());
            _subscriptionPool << _pathField->input->onInput->subscribeAndGetID(
                [this](const char* data) { tryToDetectReplacingOfExistingFile(); });
        }

        {
            auto* h = _layout.addChildComponent<Gui::HorizontalLayout>();
            _errorOutput = h->addChildComponent<Gui::Label>();
            _errorOutput->setTextColor(Color4_Red);
            _errorOutput->setText("");
        }

        {
            static std::function<bool(Tag)> sortOuter
                = [](Tag tag) -> bool { return tag & Tag_WorldObject; };

            _list = _layout.addChildComponent<Gui::ListModelBased>();
            _list->setFlex(Gui::Flex::FlexWidthAndHeight);
            _list->setHeight(100.f);
            _list->setDataProvider(
                [](std::size_t index, StringAtom& out) -> const void*
                {
                    out = GetGlobalComponentFactory()
                              .getRegisteredTypesAsVector(true, sortOuter)
                              .at(index);
                    return nullptr;
                });
            _list->setSizeProvider(
                []()
                {
                    return GetGlobalComponentFactory()
                        .getRegisteredTypesAsVector(true, sortOuter)
                        .size();
                });
            _subscriptionPool << _list->onSelect->subscribeAndGetID(
                [this](const void* data, StringAtom type)
                { _typeField->input->setInputtedData(type.toStdString()); });
        }

        _layout.addChildComponent<Gui::Separator>();

        {
            auto* h = _layout.addChildComponent<Gui::HorizontalLayout>();

            _okButton = h->addChildComponent<Gui::Button>("Create");
            _okButton->setFlex(Gui::Flex::FlexWidth);
            _subscriptionPool << _okButton->onClick->subscribeAndGetID([this]()
                                                                       { okButtonClicked(); });

            _cancelButton = h->addChildComponent<Gui::Button>("Cancel");
            _cancelButton->setFlex(Gui::Flex::FlexWidth);
            _subscriptionPool << _cancelButton->onClick->subscribeAndGetID(
                [this]() { cancelButtonClicked(); });
        }
    }

    void ModalCreateBlueprintEWC::onDraw()
    {
        _layout.tick(GetWorld()->getTimeDelta());

        if (isCancelledByKey())
        {
            closeWindow();
        }
        else if (isConfirmedByKey())
        {
            okButtonClicked();
        }
    }

    void ModalCreateBlueprintEWC::onClose()
    {
        BaseModalPopUp::onClose();
        resetGUI();
        _layout.removeAllChildren();
        _list = nullptr;
        _nameField = nullptr;
        _typeField = nullptr;
        _pathField = nullptr;
        _errorOutput = nullptr;
        _okButton = nullptr;
        _cancelButton = nullptr;
    }

    void ModalCreateBlueprintEWC::resetGUI()
    {
        if (_nameField)
        {
            _nameField->input->setInputtedData("");
            _nameField->input->resetBorderColor();
        }

        if (_typeField)
        {
            _typeField->input->setInputtedData("");
            _typeField->input->resetBorderColor();
        }

        if (_errorOutput)
        {
            _errorOutput->setText("");
        }

        if (_pathField)
        {
            _pathField->input->resetBorderColor();
        }

        if (_list)
        {
            _list->resetListNavigation();
        }
    }

    StringAtom ModalCreateBlueprintEWC::getTypedName() const
    {
        StringAtom name(_nameField->input->getInputtedData());
        name.trim();
        return name;
    }

    std::filesystem::path ModalCreateBlueprintEWC::getTargetFile() const
    {
        return std::filesystem::path(_pathField->input->getInputtedData())
               / (getTypedName().toStdString() + ".nx");
    }

    bool ModalCreateBlueprintEWC::performBlueprintCreation(const std::string& type)
    {
        BaseComponent::Ptr tmp = GetGlobalComponentFactory().create(StringAtom::Intern(type));
        if (!tmp) [[unlikely]]
        {
            criticalLog("ECS issue. Can't create component of type: {}"_f << type);
            _errorOutput->setText("Can't create a component of this type");
            return false;
        }

        tmp->setComponentName(getTypedName());

        ECSAsset asset(""_atom);
        ECSAsset::PackObjectToAsset(asset, tmp.get());

        try
        {
            WriteFileAtomically(getTargetFile(), asset.toJson().dump(4));
        }
        catch (const std::filesystem::filesystem_error& e)
        {
            criticalLog("Impossible to create a blueprint: {}"_f << e.what());
            _errorOutput->setText("Can't write the file: {}"_f << e.code().message());
            return false;
        }
        return true;
    }

    void ModalCreateBlueprintEWC::tryToDetectReplacingOfExistingFile()
    {
        std::error_code error;
        if (std::filesystem::exists(getTargetFile(), error))
        {
            _errorOutput->setText("Such file already exists! After creation it will be replaced!");
        }
        else if (hasUnsupportedFileNameCharacters(getTypedName().toStdStringView()))
        {
            _errorOutput->setText("Filename is not valid. Don't use spec. characters");
        }
        else
        {
            // Nothing, unless the file can't even be looked for, e.g. in a folder without access.
            _errorOutput->setText(error ? error.message().c_str() : "");
        }
    }

    void ModalCreateBlueprintEWC::cancelButtonClicked()
    {
        closeWindow();
    }

    void ModalCreateBlueprintEWC::onOpen()
    {
        BaseModalPopUp::onOpen();
        createGui();

        if (_pathField)
        {
            _pathField->input->setInputtedData(
                GetEditor()->getWindow<AssetsManagerWindowEWC>()->getOpenedPath().string());
        }
    }

    void ModalCreateBlueprintEWC::okButtonClicked()
    {
        std::string error;

        _errorOutput->setText("");
        _nameField->input->resetBorderColor();
        _typeField->input->resetBorderColor();
        _pathField->input->resetBorderColor();

        const auto name = getTypedName();
        if (name.isEmpty())
        {
            _nameField->input->setBorderColor(Color4_Red);
            error = "Name is empty";
        }
        else if (hasUnsupportedFileNameCharacters(name.toStdStringView()))
        {
            _nameField->input->setBorderColor(Color4_Red);
            error = "Name contains symbols not supported by Linux or Windows filenames";
        }

        if (_typeField->input->getInputtedData().empty())
        {
            _typeField->input->setBorderColor(Color4_Red);
            error = "Type is empty";
        }
        else if (!GetGlobalComponentFactory().containsSuchType(
                     _typeField->input->getInputtedData().data()))
        {
            _typeField->input->setBorderColor(Color4_Red);
            error = "Type is not recognized in ECS system";
        }

        std::error_code pathError;
        if (!std::filesystem::is_directory(_pathField->input->getInputtedData(), pathError))
        {
            error = "Provided path doesn't exist or incorrect";
            _pathField->input->setBorderColor(Color4_Red);
        }

        if (!error.empty())
        {
            _errorOutput->setText(error.c_str());
            return;
        }

        if (!performBlueprintCreation(_typeField->input->getInputtedData()))
        {
            return;
        }

        closeWindow();
        GetAssetsManager()->refreshFilesSystem();
    }
} // namespace NX
