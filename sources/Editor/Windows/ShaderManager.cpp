// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "ShaderManager.h"

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/Label.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/Misc.h"
#include "Editor/GuiComponents/Spacer.h"
#include "Editor/IconsFontAwesome.h"
#include "Editors/TextEditor.h"
#include "Foundation/Configs.h"
#include "NxSubsystems/Graphics/ShaderManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"

using namespace NX::Gui;
using namespace NX;

namespace NX
{
    ECS_IMPL(ShaderManagerEWC);

    ShaderManagerEWC::ShaderManagerEWC(const StringAtom& name)
        : BaseFloatEWC(componentType, name)
    {
        if (name.isEmpty())
        {
            setComponentName("Shader manager"_atom);
        }
    }

    const char* ShaderManagerEWC::getIcon()
    {
        return ICON_FA_COGS;
    }

    void ShaderManagerEWC::createGui()
    {
        constexpr float labelWidth = 140.0f;

        // ================ HEAD LAYOUT ======================
        _totalShaders
            = _headLayout.addChildComponent<LabelRow<IntInput>>("Total shaders", labelWidth)->input;
        _totalShaders->disableWidget(true);
        _totalShaders->setFlex(Flex::FlexWidth);

        _failedShaders
            = _headLayout.addChildComponent<LabelRow<IntInput>>("With errors", labelWidth)->input;
        _failedShaders->disableWidget(true);
        _failedShaders->setFlex(Flex::FlexWidth);

        _validExtensions
            = _headLayout.addChildComponent<LabelRow<TextInput>>("Valid extensions", labelWidth)
                  ->input;
        _validExtensions->setReadOnly(true);
        _validExtensions->setFlex(Flex::FlexWidth);

        auto* rootDir
            = _headLayout.addChildComponent<LabelRow<TextInput>>("Root shader dir", labelWidth)
                  ->input;
        rootDir->setReadOnly(true);
        rootDir->setFlex(Flex::FlexWidth);
        rootDir->setInputtedData(GetShaderManager().getInputDir().generic_string());

        _comboView
            = _headLayout.addChildComponent<LabelRow<ComboView>>("Shader", labelWidth)->input;
        _comboView->setFlex(Flex::FlexWidth);
        _subscriptionPool << _comboView->onSelect->subscribeAndGetID([this](const StringAtom& key)
                                                                     { selectShader(key); });

        // ================ SELECTED SHADER ======================
        _shaderName = _selectedShaderLayout
                          .addChildComponent<LabelRow<TextInput>>("Shader name", labelWidth)
                          ->input;
        _shaderName->setReadOnly(true);
        _shaderName->setFlex(Flex::FlexWidth);

        _vertPath = addPathRow("Path to .vert"_atom, labelWidth);
        _fragPath = addPathRow("Path to .frag"_atom, labelWidth);

        _selectedShaderLayout.addChildComponent<Spacer>();
        {
            auto* recompile = _selectedShaderLayout.addChildComponent<Button>("Recompile");
            recompile->setFlex(Flex::FlexWidth);
            _subscriptionPool << recompile->onClick->subscribeAndGetID(
                [this]() { recompileSelectedShader(); });

            _recompileResult = _selectedShaderLayout.addChildComponent<Label>();
            _recompileResult->setFlex(Flex::FlexWidth);
            _recompileResult->setText("");
        }
    }

    TextInput* ShaderManagerEWC::addPathRow(const StringAtom& label, float labelWidth)
    {
        auto* row = _selectedShaderLayout.addChildComponent<LabelRow<TextInput>>(label, labelWidth);
        auto* path = row->input;
        path->setReadOnly(true);
        path->setFlex(Flex::FlexWidth);

        auto* edit = row->addChildComponent<Button>("Edit");
        _subscriptionPool << edit->onClick->subscribeAndGetID(
            [this, path] { openEditor(path->getInputtedData()); });
        return path;
    }

    void ShaderManagerEWC::onInitialize()
    {
        BaseFloatEWC::onInitialize();
    }

    void ShaderManagerEWC::onOpen()
    {
        BaseFloatEWC::onOpen();

        createGui();
        invalidateShaderCache();
        if (_comboView)
        {
            selectShader(_comboView->getSelectedString());
        }
    }

    void ShaderManagerEWC::onClose()
    {
        BaseFloatEWC::onClose();
        _headLayout.removeAllChildren();
        _selectedShaderLayout.removeAllChildren();
        _totalShaders = nullptr;
        _failedShaders = nullptr;
        _validExtensions = nullptr;
        _comboView = nullptr;
        _shaderName = nullptr;
        _fragPath = nullptr;
        _vertPath = nullptr;
        _recompileResult = nullptr;
        _selectedRawShader = nullptr;
        _selectedShader.clear();
        _currentItem = 0;
    }

    void ShaderManagerEWC::onDraw()
    {
        const float dt = GetWorld()->getTimeDelta();
        _headLayout.tick(dt);

        ImGui::Dummy({ 0, ImGui::GetStyle().ItemSpacing.y * 2.f });
        if (Gui::CollapsingHeader("General", ImGuiTreeNodeFlags_DefaultOpen))
        {
            _selectedShaderLayout.tick(dt);
        }

        if (_selectedRawShader)
        {
            if (Gui::CollapsingHeader("Uniforms", ImGuiTreeNodeFlags_DefaultOpen))
            {
                drawTableWith("Uniforms", _selectedRawShader->getUniforms());
            }
            ImGui::Dummy({});

            if (Gui::CollapsingHeader("UBOs", ImGuiTreeNodeFlags_DefaultOpen))
            {
                drawUBOs(_selectedRawShader->getUBOs());
            }
            ImGui::Dummy({});

            if (Gui::CollapsingHeader("Inputs", ImGuiTreeNodeFlags_DefaultOpen))
            {
                drawTableWith("Inputs", _selectedRawShader->getInputs());
            }
            ImGui::Dummy({});

            if (Gui::CollapsingHeader("Outputs", ImGuiTreeNodeFlags_DefaultOpen))
            {
                drawTableWith("Outputs", _selectedRawShader->getOutputs());
            }
        }
    }

    void ShaderManagerEWC::drawTableWith(
        const char* label,
        const std::unordered_set<ShaderVariable, ShaderVariable::Hasher>& inputData)
    {
        if (ImGui::BeginTable(label, 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            int i = 0;
            ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("Location", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableHeadersRow();

            for (auto&& data : inputData)
            {
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::Text("%d", i++);

                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(data.name.data());

                ImGui::TableSetColumnIndex(2);
                ImGui::Text("0x%X", data.type);

                ImGui::TableSetColumnIndex(3);
                ImGui::Text("%d", data.location);
            }

            ImGui::EndTable();
        }
    }

    void ShaderManagerEWC::drawUBOs(const std::unordered_set<ShaderUBO, ShaderUBO::Hasher>& ubos)
    {
        for (auto&& ubo : ubos)
        {
            ImGui::Text("Name: %s", ubo.name.data());
            ImGui::Text("Binding index: %d", ubo.binding);
            if (ImGui::BeginTable(ubo.name.c_str(), 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
            {
                int i = 0;
                ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("Offset", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableHeadersRow();

                for (auto&& data : ubo.vars)
                {
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%d", i++);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(data.name.data());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("0x%X", data.type);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%d", data.offset);
                }

                ImGui::EndTable();
            }
        }
    }

    void ShaderManagerEWC::invalidateShaderCache()
    {
        if (_comboView)
        {
            std::vector<StringAtom> shaders;
            shaders.reserve(GetShaderManager().getShaderMetas().size());
            for (auto&& shader : GetShaderManager().getShaderMetas())
            {
                shaders.push_back(shader.first.data());
            }
            std::ranges::sort(shaders);
            _comboView->setData(shaders);
        }

        if (_validExtensions)
        {
            std::string extensions;
            for (auto&& extension : GetShaderManager().getSuitableFragFileExtensions())
            {
                extensions += extension;
                extensions.push_back(' ');
            }
            for (auto&& extension : GetShaderManager().getSuitableVertFileExtensions())
            {
                extensions += extension;
                extensions.push_back(' ');
            }

            while (!extensions.empty() && extensions.back() == ' ')
            {
                extensions.pop_back();
            }
            _validExtensions->setInputtedData(extensions);
        }

        if (_totalShaders)
        {
            _totalShaders->setInputtedData(static_cast<int>(GetShaderManager().countOfShaders()));
        }

        if (_failedShaders)
        {
            _failedShaders->setInputtedData(
                static_cast<int>(GetShaderManager().countOfFailedShaders()));
        }
    }

    void ShaderManagerEWC::openEditor(const std::filesystem::path& path)
    {
        openEditor(path.generic_string());
    }

    void ShaderManagerEWC::openEditor(const std::string& path)
    {
        GetEditor()->showWindow<TextEditorEWC>("", path.data());
    }

    void ShaderManagerEWC::recompileSelectedShader()
    {
        if (!_shaderName)
        {
            return;
        }

        const auto name = StringAtom(_shaderName->getInputtedData());
        if (name.isEmpty())
        {
            return;
        }

        auto&& metas = GetShaderManager().getShaderMetas();
        if (Verify(metas.contains(name)))
        {
            bool result = metas[name].safeRecreateFromSources();

            if (_recompileResult)
            {
                if (result)
                {
                    _recompileResult->setTextColor(Foundation::Config::ColorSoftGreen);
                    _recompileResult->setText("Successfully recompiled");
                }
                else
                {
                    _recompileResult->setTextColor(Foundation::Config::ColorRed);
                    _recompileResult->setText("Recompile failed. Check logs for details.");
                }
            }
        }
    }

    void ShaderManagerEWC::selectShader(const StringAtom& name)
    {
        auto&& metas = GetShaderManager().getShaderMetas();
        if (!Verify(metas.contains(name)))
        {
            errorLog("Selected shader: {} - not found."_f << name);
            return;
        }

        auto&& shader = metas[name];
        if (_shaderName)
        {
            _shaderName->setInputtedData(shader.getShaderName().toStdString());
        }

        if (_fragPath)
        {
            _fragPath->setInputtedData(shader.getFragmentShaderPath().generic_string());
        }

        if (_vertPath)
        {
            _vertPath->setInputtedData(shader.getVertexShaderPath().generic_string());
        }

        _selectedRawShader = &shader;
    }
} // namespace NX
