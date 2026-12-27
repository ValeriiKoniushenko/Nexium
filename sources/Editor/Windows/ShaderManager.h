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
#include "Editor/GuiComponents/CollapsingSection.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"

namespace NX
{
    class ShaderProgramMeta;

    CLASS();
    class ShaderManagerEWC : public BaseFloatEWC
    {
        ECS_DECL_NO_CNSTR(ShaderManagerEWC, NX::BaseFloatEWC);

    public:
        explicit ShaderManagerEWC(const StringAtom& name = ""_atom);

        [[nodiscard]] const char* getIcon() override;

    protected:
        void createGui();

        /// Adds a row with a read-only path and a button that opens it in the text editor.
        Gui::TextInput* addPathRow(const StringAtom& label, float labelWidth);

        void onInitialize() override;
        void onOpen() override;
        void onClose() override;

        void onDraw() override;

        void drawTableWith(
            const char* label,
            const std::unordered_set<NX::ShaderVariable, NX::ShaderVariable::Hasher>& inputData);

        void drawUBOs(const std::unordered_set<NX::ShaderUBO, NX::ShaderUBO::Hasher>& ubos);
        void invalidateShaderCache();

        void openEditor(const std::filesystem::path& path);

        void openEditor(const std::string& path);

        void recompileSelectedShader();

        void selectShader(const StringAtom& name);

    protected:
        Gui::VerticalLayout _headLayout;
        Gui::CollapsingSection _selectedShaderLayout{ "General"_atom };

        // =========== GUI ===========
        // general
        Gui::IntInput* _totalShaders = nullptr;
        Gui::IntInput* _failedShaders = nullptr;
        Gui::TextInput* _validExtensions = nullptr;
        Gui::ComboView* _comboView = nullptr;
        // selected shader
        Gui::TextInput* _shaderName = nullptr;
        Gui::TextInput* _fragPath = nullptr;
        Gui::TextInput* _vertPath = nullptr;
        Gui::Label* _recompileResult = nullptr;

        NX::ShaderProgramMeta* _selectedRawShader = nullptr;

        StringAtom _selectedShader;
        std::size_t _currentItem = 0;
        float _drawDetailsLabelWidth = 140.f;
    };
} // namespace NX

#include "ShaderManager.generated.h" // added by the code generator. Better don't move it.
