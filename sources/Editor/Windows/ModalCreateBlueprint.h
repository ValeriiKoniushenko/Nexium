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
#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/VerticalLayout.h"

namespace NX
{
    CLASS();
    class ModalCreateBlueprintEWC : public BaseModalPopUp
    {
        ECS_DECL_NO_CNSTR(ModalCreateBlueprintEWC, NX::BaseModalPopUp);

    public:
        explicit ModalCreateBlueprintEWC(const StringAtom& name = ""_atom);

        static void Open(StringAtom text);

    protected:
        void onInitialize() override;
        void onDraw() override;
        void onClose() override;
        void onOpen() override;

        void createGui();
        void resetGUI();
        /// Shows the error and returns false if the file was not written.
        [[nodiscard]] bool performBlueprintCreation(const std::string& type);

        /// The typed name without the spaces around it.
        [[nodiscard]] StringAtom getTypedName() const;
        /// The file that will be created, or replaced.
        [[nodiscard]] std::filesystem::path getTargetFile() const;
        void tryToDetectReplacingOfExistingFile();

        void okButtonClicked();
        void cancelButtonClicked();

    protected:
        Gui::VerticalLayout _layout;
        Gui::ListModelBased* _list = nullptr;
        Gui::LabelRow<Gui::TextInput>* _nameField = nullptr;
        Gui::LabelRow<Gui::TextInput>* _typeField = nullptr;
        Gui::LabelRow<Gui::TextInput>* _pathField = nullptr;
        Gui::Label* _errorOutput = nullptr;
        Gui::Button* _okButton = nullptr;
        Gui::Button* _cancelButton = nullptr;
        bool _hasOpenRequest = false;
    };
} // namespace NX

#include "ModalCreateBlueprint.generated.h" // added by the code generator. Better don't move it.
